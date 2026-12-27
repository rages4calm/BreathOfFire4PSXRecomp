using System.Collections.Concurrent;
using System.Globalization;
using System.Runtime.InteropServices;
using Companion.Launcher.Core;
using static Companion.Launcher.Core.UiText;

/// <summary>
/// New trees and plants: finds the plants in the player's own disc (plants/plants.txt says where) and paints them anew with leaves and
/// bark made for this port (HdPlantPainter). They lie over the game's pictures, or over the HD pictures, while the option is on
/// (src/bof4_pictures.cpp). Nothing of the game is in the launcher, and the disc is only read. A run that was stopped goes on where it was.
/// </summary>
public sealed class HdPlants
{
    /// <summary>In the game folder; the game looks there.</summary>
    public const string FolderName = "plants";
    /// <summary>Raised when the plants would come out differently: older ones are then made again.</summary>
    private const string Made = "1";
    private const int Zoom = HdPlantPainter.Zoom, Pad = HdPlantPainter.Pad, Size = 256;

    private readonly string folder, replacements;
    private readonly ConcurrentDictionary<string, bool> written = new();

    public HdPlants(string gameFolder) { folder = Path.Combine(gameFolder, FolderName); replacements = Path.Combine(folder, "replacements"); }

    public bool Exists => Directory.Exists(replacements);
    public void Delete() { if (Directory.Exists(folder)) Directory.Delete(folder, recursive: true); }

    /// <summary>A page of the game's picture memory with plants on it. Sets: the game moves these colours itself, and these are the sets of 32 it goes through.</summary>
    private sealed record Page(string File, int X, int Y, bool Few, int Colours, string Check, int[] Sets, (string Kind, Piece[] Pieces)[] Plants);
    private readonly record struct Piece(int X, int Y, int Wide, int High);

    internal static byte[] Shipped(string name)
    {
        using var from = typeof(HdPlants).Assembly.GetManifestResourceStream("plants/" + name) ?? throw new FileNotFoundException(name);
        var bytes = new byte[from.Length];
        from.ReadExactly(bytes);
        return bytes;
    }

    private static Page[] Pages() => System.Text.Encoding.UTF8.GetString(Shipped("plants.txt")).Split('\n').Where(line => line.Length > 0 && line[0] != '#').Select(line =>
    {
        var words = line.Split(' ');
        int Number(string word) => int.Parse(word, CultureInfo.InvariantCulture);
        var sets = Array.Empty<int>();
        var plants = words.Skip(6).Select(word =>
        {
            var (kind, list) = (word[..word.IndexOf(':')], word[(word.IndexOf(':') + 1)..]);
            if (kind.IndexOf('@') is var at and > 0) { sets = kind[(at + 1)..].Split('.').Select(Number).ToArray(); kind = kind[..at]; }
            return (kind, list.Split(',').Select(piece => piece.Split('.').Select(Number).ToArray()).Select(n => new Piece(n[0], n[1], n[2], n[3])).ToArray());
        }).ToArray();
        return new Page($"BIN/{words[0]}.EMI", Number(words[1]), Number(words[2]), words[3] == "4", Number(words[4]), words[5], sets, plants);
    }).ToArray();

    public void Make(DiscTrack disc, IProgress<OperationProgress>? progress, CancellationToken stop, Func<string, bool>? only = null)
    {
        Directory.CreateDirectory(replacements);
        var list = Path.Combine(folder, "made.txt");
        var before = File.Exists(list) ? File.ReadAllLines(list) : Array.Empty<string>();
        if (before.Length > 0 && before[0] != Made) { Directory.Delete(replacements, recursive: true); Directory.CreateDirectory(replacements); before = Array.Empty<string>(); }
        if (before.Length == 0) File.WriteAllText(list, Made + "\n");
        foreach (var file in Directory.EnumerateFiles(replacements, "*.png")) written[Path.GetFileName(file)] = true;
        var art = new HdPlantPainter.Art(Shipped("leaves.png"), Shipped("bark.png"));
        using var files = new HdDisc(disc);
        var pages = Pages().Where(page => only?.Invoke(page.File) ?? true).ToArray();
        var left = pages.GroupBy(page => page.File).Where(group => !before.Contains(group.Key)).OrderByDescending(group => group.Sum(page => page.Plants.Sum(plant => plant.Pieces.Sum(piece => piece.Wide * piece.High)) * Math.Max(1, page.Sets.Length))).ToArray();
        int all = pages.Length, done = all - left.Sum(group => group.Count());
        var turn = new object();
        void Say() => progress?.Report(new(TrF($"{done} of {all} pages of plants. You can stop and go on later."), (double)done / all));
        Say();
        try
        {
            Parallel.ForEach(Partitioner.Create(left, EnumerablePartitionerOptions.NoBuffering), new ParallelOptions { MaxDegreeOfParallelism = HdPictures.Threads, CancellationToken = stop }, group =>
            {
                HdSource.Area area;
                lock (files) area = files.Get(group.Key) is { } data ? new HdSource.Area(HdDisc.Parts(files.Get(HdSource.Shared)!), HdDisc.Parts(data)) : new HdSource.Area();
                foreach (var page in group)
                {
                    stop.ThrowIfCancellationRequested();
                    // Another country's disc or a changed one may have something else there.
                    if (Xxh3.Name(area.Words(page.X, page.Y, page.Few ? 64 : 128, Size)).StartsWith(page.Check, StringComparison.Ordinal)) Paint(art, area, page, stop);
                    lock (turn) { done++; Say(); }
                }
                lock (turn) File.AppendAllText(list, group.Key + "\n");
            });
        }
        catch (AggregateException error) { System.Runtime.ExceptionServices.ExceptionDispatchInfo.Capture(error.Flatten().InnerExceptions[0]).Throw(); }
    }

    private void Paint(HdPlantPainter.Art art, HdSource.Area area, Page page, CancellationToken stop)
    {
        var dots = area.Dots(page.Few);
        int stride = page.Few ? 4096 : 2048, first = page.X * (page.Few ? 4 : 2);
        int Dot(int x, int y) => dots[(page.Y + y) * stride + first + x];
        byte[] Draw(ushort[] colours)
        {
            var picture = new byte[Size * Size * 4];
            for (var y = 0; y < Size; y++)
                for (var x = 0; x < Size; x++)
                {
                    var c = colours[Dot(x, y)];
                    if (c == 0) continue;
                    var to = (y * Size + x) * 4;
                    for (var k = 0; k < 3; k++) { var v = c >> (5 * k) & 31; picture[to + k] = (byte)(v << 3 | v >> 2); }
                    picture[to + 3] = 255;
                }
            return picture;
        }
        ushort[] Palette(int start, int count) { var all = new ushort[256]; Array.Copy(area.Colours, page.Colours + start, all, 0, Math.Min(count, area.Colours.Length - page.Colours - start)); return all; }

        if (page.Sets.Length == 0)
        {
            var colours = Palette(0, page.Few ? 16 : 256);
            Cut(page, area, colours, page.Few ? 16 : 256, Whole(art, Draw(colours), page, null, stop), stop);
            return;
        }
        var sets = page.Sets.Select(start => Palette(start, 32)).ToArray();
        var pictures = sets.Select(Draw).ToArray();
        // The leaves lie the same in every set: only their colours move.
        var guide = Enumerable.Range(0, 3).Select(k => Enumerable.Range(0, Size * Size).Select(i => (float)pictures.Average(picture => picture[i * 4 + k])).ToArray()).ToArray();
        for (var i = 0; i < sets.Length; i++) Cut(page, area, sets[i], 32, Whole(art, pictures[i], page, guide, stop), stop);
    }

    /// <summary>The page with its plants painted, Zoom times as large. What is no plant stays as it is.</summary>
    private static byte[] Whole(HdPlantPainter.Art art, byte[] picture, Page page, float[][]? guide, CancellationToken stop)
    {
        const int Wide = Size * Zoom;
        var canvas = new byte[Wide * Wide * 4];
        var large = MemoryMarshal.Cast<byte, uint>(canvas.AsSpan());
        var small = MemoryMarshal.Cast<byte, uint>(picture.AsSpan());
        for (var y = 0; y < Wide; y++) for (var x = 0; x < Wide; x++) large[y * Wide + x] = small[y / Zoom * Size + x / Zoom];
        var own = new bool[Size * Size];

        void Put(byte[] painted, Piece at, Func<int, int, bool> mine)
        {
            var to = MemoryMarshal.Cast<byte, uint>(canvas.AsSpan());
            var from = MemoryMarshal.Cast<byte, uint>(painted.AsSpan());
            for (var y = 0; y < at.High; y++)
                for (var x = 0; x < at.Wide; x++)
                {
                    if (own[(at.Y + y) * Size + at.X + x] || !mine(at.X + x, at.Y + y)) continue;
                    for (var row = 0; row < Zoom; row++) from.Slice((y * Zoom + row) * at.Wide * Zoom + x * Zoom, Zoom).CopyTo(to[(((at.Y + y) * Zoom + row) * Wide + (at.X + x) * Zoom)..]);
                    own[(at.Y + y) * Size + at.X + x] = true;
                }
        }

        // These are cut into several pieces but are one thing: painted in one go.
        foreach (var (kind, pieces) in page.Plants.Where(plant => plant.Kind is "cross" or "root" or "frond"))
        {
            var shape = new bool[Size * Size];
            foreach (var piece in pieces) for (var y = piece.Y; y < piece.Y + piece.High; y++) for (var x = piece.X; x < piece.X + piece.Wide; x++) shape[y * Size + x] = true;
            foreach (var part in HdPlantPainter.Parts(shape, Size, Size, corners: false))
            {
                stop.ThrowIfCancellationRequested();
                int l = part.Min(i => i % Size), t = part.Min(i => i / Size);
                var at = new Piece(l, t, part.Max(i => i % Size) + 1 - l, part.Max(i => i / Size) + 1 - t);
                var tile = new byte[at.Wide * at.High * 4];
                var mine = new HashSet<int>(part);
                foreach (var i in part) picture.AsSpan(i * 4, 4).CopyTo(tile.AsSpan(((i / Size - t) * at.Wide + i % Size - l) * 4));
                Put(kind switch { "cross" => HdPlantPainter.Cross(art, tile, at.Wide, at.High), "root" => HdPlantPainter.Roots(art, tile, at.Wide, at.High), _ => HdPlantPainter.Frond(tile, at.Wide, at.High) }, at, (x, y) => mine.Contains(y * Size + x));
            }
        }
        // The largest first: smaller pieces are mostly parts of them.
        foreach (var (kind, piece) in page.Plants.Where(plant => plant.Kind is not ("cross" or "root" or "frond")).SelectMany(plant => plant.Pieces.Select(piece => (plant.Kind, piece))).OrderByDescending(one => one.piece.Wide * one.piece.High))
        {
            stop.ThrowIfCancellationRequested();
            var covered = true;
            for (var y = piece.Y; y < piece.Y + piece.High && covered; y++) for (var x = piece.X; x < piece.X + piece.Wide && covered; x++) covered = own[y * Size + x];
            if (covered) continue;
            if (kind == "bark")
            {
                var tile = new byte[piece.Wide * piece.High * 4];
                for (var y = 0; y < piece.High; y++) picture.AsSpan(((piece.Y + y) * Size + piece.X) * 4, piece.Wide * 4).CopyTo(tile.AsSpan(y * piece.Wide * 4));
                Put(HdPlantPainter.Trunk(art, tile, piece.Wide, piece.High, piece.X, piece.Y), piece, (_, _) => true);
                continue;
            }
            var where = Around(picture, piece, beside: guide is null);
            var around = new byte[where.Length * 4];
            for (var i = 0; i < where.Length; i++) picture.AsSpan(where[i] * 4, 4).CopyTo(around.AsSpan(i * 4));
            Put(HdPlantPainter.Foliage(art, around, piece.Wide, piece.High, kind, piece.X, piece.Y, guide?.Select(one => Array.ConvertAll(where, i => one[i])).ToArray()), piece, (_, _) => true);
        }
        return canvas;
    }

    /// <summary>A piece with 8 dots more on each side, as places on the page: what lies beside it where the picture goes on there without a break, else its own rim again.</summary>
    private static int[] Around(byte[] picture, Piece at, bool beside)
    {
        bool Solid(int i) => picture[i * 4 + 3] > 0;
        float Off(int a, int b) => (Math.Abs(picture[a * 4] - picture[b * 4]) + Math.Abs(picture[a * 4 + 1] - picture[b * 4 + 1]) + Math.Abs(picture[a * 4 + 2] - picture[b * 4 + 2])) / 3f;
        bool GoesOn(int start, int step, int count, int away)
        {
            int unlike = 0, both = 0, within = 0;
            float over = 0, inside = 0;
            for (var n = 0; n < count; n++)
            {
                int rim = start + n * step, next = rim + away, back = rim - away;
                if (Solid(rim) != Solid(next)) unlike++;
                if (Solid(rim) && Solid(next)) { both++; over += Off(rim, next); }
                if (Solid(rim) && Solid(back)) { within++; inside += Off(rim, back); }
            }
            if (unlike > .22f * count) return false;
            return both < 3 || over / both < (within > 2 ? inside / within : 12) * 1.7f + 5;
        }
        int start = at.Y * Size + at.X;
        bool up = beside && at.Y >= Pad && at.High > 1 && GoesOn(start, 1, at.Wide, -Size), down = beside && at.Y + at.High + Pad <= Size && at.High > 1 && GoesOn(start + (at.High - 1) * Size, 1, at.Wide, Size);
        bool left = beside && at.X >= Pad && at.Wide > 1 && GoesOn(start, Size, at.High, -1), right = beside && at.X + at.Wide + Pad <= Size && at.Wide > 1 && GoesOn(start + at.Wide - 1, Size, at.High, 1);
        var result = new int[(at.Wide + 2 * Pad) * (at.High + 2 * Pad)];
        for (int y = -Pad, i = 0; y < at.High + Pad; y++)
            for (var x = -Pad; x < at.Wide + Pad; x++, i++)
            {
                int px = x < 0 && !left || x >= at.Wide && !right ? Math.Clamp(x, 0, at.Wide - 1) : x, py = y < 0 && !up || y >= at.High && !down ? Math.Clamp(y, 0, at.High - 1) : y;
                result[i] = (at.Y + py) * Size + at.X + px;
            }
        return result;
    }

    /// <summary>Cuts the page into the pieces the game draws, under the names the toolkit looks for: squares of 32 by 32 words, and the piece in it.</summary>
    private void Cut(Page page, HdSource.Area area, ushort[] colours, int count, byte[] canvas, CancellationToken stop)
    {
        int word = page.Few ? 4 : 2, across = 32 * word;
        var palette = new byte[count * 2];
        Buffer.BlockCopy(colours, 0, palette, 0, palette.Length);
        var paletteName = Xxh3.Name(palette);
        var seeThrough = colours.Take(count).Any(colour => colour >= 0x8000);
        var own = new bool[Size * Size];
        foreach (var piece in page.Plants.SelectMany(plant => plant.Pieces).OrderByDescending(piece => piece.Wide * piece.High))
        {
            stop.ThrowIfCancellationRequested();
            var covered = true;                                             // by larger ones: the toolkit puts a picture together from what is there
            for (var y = piece.Y; y < piece.Y + piece.High; y++) for (var x = piece.X; x < piece.X + piece.Wide; x++) { covered &= own[y * Size + x]; own[y * Size + x] = true; }
            if (covered) continue;
            int l = piece.X / word * word, r = (piece.X + piece.Wide + word - 1) / word * word;      // a name can only start and end at a whole word
            for (var sy = piece.Y / 32; sy * 32 < piece.Y + piece.High; sy++)
                for (var sx = l / across; sx * across < r; sx++)
                {
                    int x0 = Math.Max(l, sx * across), y0 = Math.Max(piece.Y, sy * 32), x1 = Math.Min(r, (sx + 1) * across), y1 = Math.Min(piece.Y + piece.High, sy * 32 + 32), w = (x1 - x0) * Zoom, h = (y1 - y0) * Zoom;
                    var name = $"P{(page.Few ? 4 : 8)}-{Xxh3.Name(area.Words(page.X + sx * 32, page.Y + sy * 32, 32, 32))}-{paletteName}-32x32-{x0 - sx * across}-{y0 - sy * 32}-{x1 - x0}x{y1 - y0}-P0-{count - 1}.png";
                    if (name.Contains(HdPictures.Blank, StringComparison.Ordinal) || !written.TryAdd("texupload-" + name, true)) continue;
                    var cut = new byte[w * h * 4];
                    for (var y = 0; y < h; y++) canvas.AsSpan(((y0 * Zoom + y) * Size * Zoom + x0 * Zoom) * 4, w * 4).CopyTo(cut.AsSpan(y * w * 4));
                    // In a see-through picture the toolkit leaves out only what has no colour either.
                    if (seeThrough) for (var i = 0; i < cut.Length; i += 4) if (cut[i + 3] == 0) cut[i] = cut[i + 1] = cut[i + 2] = 0;
                    string path = Path.Combine(replacements, "texupload-" + name), twin = Path.Combine(replacements, "texupload-ST" + name);
                    File.WriteAllBytes(path + ".part", Png.Write(cut, w, h, 4));
                    File.Move(path + ".part", path, overwrite: true);
                    if (seeThrough && !File.Exists(twin)) HdPictures.Twin(path, twin);
                }
        }
    }
}
