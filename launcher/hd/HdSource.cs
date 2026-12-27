using System.Buffers.Binary;
using System.Text.RegularExpressions;

/// <summary>Finds the pictures in the game's files, and cuts the enlarged ones into the pieces the game loads, under the names the toolkit looks for.</summary>
internal static partial class HdSource
{
    /// <summary>Comes with the game's start and stays: chests, signs and other things every place shares.</summary>
    internal const string Shared = "BIN/SYSTEM/INIT.EMI";

    /// <summary>What there is to do, the party first: a run that is stopped early then has what is seen most.</summary>
    public static IEnumerable<string> Units(HdDisc disc)
    {
        var files = disc.Names.Where(name => Regex.IsMatch(name, @"^BIN/(PLAYER|BPLAYER|WORLD|BWORLD)/[A-Z0-9_]+\.EMI$")).OrderBy(name => name, StringComparer.Ordinal).ToLookup(name => name.Contains("PLAYER/", StringComparison.Ordinal));
        return files[true].OrderBy(name => name.StartsWith("BIN/PLAYER", StringComparison.Ordinal) ? 0 : 1).Concat(ScreenUnits(disc)).Concat(SpellUnits(disc)).Concat(files[false]);
    }

    public static HdPictures.Unit Read(HdDisc disc, string name, HdPictures pack)
    {
        if (name.StartsWith(Screens, StringComparison.Ordinal)) return ReadScreens(disc, name, pack);
        if (name.StartsWith(Spells, StringComparison.Ordinal)) return ReadSpell(disc, name, pack);
        var unit = new HdPictures.Unit(name, new(), new());
        var parts = HdDisc.Parts(disc.Get(name)!);
        if (name.Contains("PLAYER/", StringComparison.Ordinal)) { Party(parts, unit, pack); return unit; }
        var area = new Area(HdDisc.Parts(disc.Get(Shared)!), parts);
        People(area, unit, pack);
        Ground(area, unit, pack);
        Talkers(parts, unit, pack);
        return unit;
    }

    private static ushort U16(byte[] data, int at) => BinaryPrimitives.ReadUInt16LittleEndian(data.AsSpan(at));
    private static int I32(byte[] data, int at) => BinaryPrimitives.ReadInt32LittleEndian(data.AsSpan(at));
    private static byte[] Bytes(ushort[] words) { var bytes = new byte[words.Length * 2]; Buffer.BlockCopy(words, 0, bytes, 0, bytes.Length); return bytes; }
    private static void Colour(ushort c, byte[] to, int at) { for (var k = 0; k < 3; k++) { var v = (c >> (5 * k)) & 31; to[at + k] = (byte)((v << 3) | (v >> 2)); } }

    /// <summary>What a place puts into the console's picture memory, and its colours: 16 rows for the place, then 16 for who stands in it.</summary>
    internal sealed class Area
    {
        public readonly ushort[] Memory = new ushort[1024 * 512], Colours = new ushort[32 * 256];
        public readonly byte[]? Map, Figures, Cast;
        public readonly List<(byte[] Data, int At)> Jointed = new();        // things with parts that move

        public Area(params List<HdDisc.Part>[] files)
        {
            foreach (var (type, address, data) in files.SelectMany(parts => parts))
                if (type == 3)
                {
                    Load(Memory, address, data);
                    if ((address >> 16 & 31) == 0) for (int x = (int)(address >> 24 & 63) * 32, wide = (int)(address >> 8 & 63), end = Math.Min(1024, x + wide * 32); x < end; x++) figures[x] = wide > 4;
                }
                else if (type != 0) continue;
                else if (address is >= 0x80036000 and < 0x8003a000) { var at = (int)(address - 0x80036000); Buffer.BlockCopy(data, 0, Colours, at, Math.Min(data.Length & ~1, Colours.Length * 2 - at)); }
                else if (address == 0x8003e000) Figures = data;
                else if (address == 0x8004e000) Cast = data;
                else
                {
                    if (address == 0x80069800) Map = data;
                    for (var at = 0; at + 0x38 <= data.Length; at += 4) if (IsJointed(data, at)) Jointed.Add((data, at));
                }
        }

        /// <summary>Such a model begins with where its list of 56-byte views is (right behind the head), how many parts it has, and where the parts and the squares are, each list right behind the other.</summary>
        private static bool IsJointed(byte[] data, int at) => I32(data, at) == 0x38 && U16(data, at + 4) is var parts and > 0 and <= 64 && U16(data, at + 6) == 0x38 + 0x38 * parts && U16(data, at + 8) == 0x38 + 0x48 * parts;

        /// <summary>Pictures come in squares of 32 words by 32 rows.</summary>
        private static void Load(ushort[] memory, uint address, byte[] data)
        {
            int left = (int)(address >> 24 & 63) * 32, top = (int)(address >> 16 & 31) * 32, across = Math.Max(1, (int)(address >> 8 & 63));
            for (var i = 0; i < data.Length / 2048; i++)
            {
                int x = left + i % across * 32, y = top + i / across * 32;
                if (x + 32 <= 1024 && y + 32 <= 512) for (var row = 0; row < 32; row++) Buffer.BlockCopy(data, i * 2048 + row * 64, memory, ((y + row) * 1024 + x) * 2, 64);
            }
        }

        private readonly bool[] figures = new bool[1024];
        /// <summary>Whether the sheet of who stands here lies there: it is one of more than 128 words, in the upper half.</summary>
        public bool IsFigures(int x) => figures[x];

        public byte[] Words(int x, int y, int width, int height)
        {
            var bytes = new byte[width * height * 2];
            for (var row = 0; row < height; row++) Buffer.BlockCopy(Memory, ((y + row) * 1024 + x) * 2, bytes, row * width * 2, width * 2);
            return bytes;
        }

        private byte[]? eight, four;
        /// <summary>The whole memory, one byte a dot.</summary>
        public byte[] Dots(bool few)
        {
            if (!few) { if (eight is null) { eight = new byte[2048 * 512]; Buffer.BlockCopy(Memory, 0, eight, 0, eight.Length); } return eight; }
            if (four is not null) return four;
            four = new byte[4096 * 512];
            for (var i = 0; i < Memory.Length; i++) for (var k = 0; k < 4; k++) four[i * 4 + k] = (byte)(Memory[i] >> (4 * k) & 15);
            return four;
        }
    }

    // ---- figures ----

    /// <summary>The flat shadow on the floor: the last of 16 colours, when that is a dark grey.</summary>
    private static bool IsShadow(ushort[] colours, int dot)
    {
        if (dot != 15 || colours.Length != 16) return false;
        int red = colours[dot] & 31, green = colours[dot] >> 5 & 31, blue = colours[dot] >> 10 & 31, most = Math.Max(red, Math.Max(green, blue));
        return most <= 6 && most - Math.Min(red, Math.Min(green, blue)) <= 1;
    }

    /// <summary>All frames that share a picture and its colours. A frame is put together, enlarged as one figure, and taken apart again.</summary>
    private sealed class Group
    {
        public required byte[] Dots;                                        // one byte a dot
        public required int Width, Height, PieceWidth, PieceHeight;
        public required ushort[] Colours;
        public required Func<int, int, byte[]> Source;                      // the words of a piece, as the game loads it
        public readonly List<(byte[] Rgba, int Width, int Height, int[] Body, int[] Edge)> Frames = new();
        public readonly Dictionary<(int, int), string[]> Names = new();
        public byte[]?[] Enlarged = Array.Empty<byte[]?>();
        private readonly Dictionary<(int, int), byte[]> done = new();

        /// <summary>Not enlarged yet, here or in a place before.</summary>
        public bool Lacks(int dot, HdPictures pack)
        {
            var piece = Piece(this, dot);
            if (!done.TryGetValue(piece, out var dots)) done[piece] = dots = pack.Enlarged(NamesOf(piece)[0]);
            return !HdPictures.Has(dots, InPiece(dot));
        }

        public int InPiece(int dot) => dot / Width % PieceHeight * PieceWidth + dot % Width % PieceWidth;

        public string[] NamesOf((int X, int Y) piece)
        {
            if (Names.TryGetValue(piece, out var names)) return names;
            var seen = Colours.Select(c => c > 0 ? (ushort)(c | 0x8000) : c).ToArray();
            string source = Xxh3.Name(Source(piece.X, piece.Y)), own = Xxh3.Name(Bytes(Colours)), see = Xxh3.Name(Bytes(seen));
            var few = Colours.Length == 16;
            var end = $"-{PieceWidth / (few ? 4 : 2)}x{PieceHeight}-0-0-{PieceWidth}x{PieceHeight}-P0-{Colours.Length - 1}.png";
            var kind = few ? 4 : 8;
            // Drawn solid, drawn see-through as a whole, and drawn with only the marked colours see-through.
            return Names[piece] = new[] { $"texupload-P{kind}-{source}-{own}{end}", $"texupload-P{kind}-{source}-{see}{end}", $"texupload-STP{kind}-{source}-{see}{end}", $"texupload-STP{kind}-{source}-{own}{end}" };
        }
    }

    private static void Frame(Group group, byte[] data, int at, int left, int top, int bottom, HdPictures pack)
    {
        const int Size = 420, CentreX = 210, CentreY = 250;
        var picture = new byte[Size * Size];
        int[] body = new int[Size * Size], edge = new int[Size * Size];
        Array.Fill(body, -1); Array.Fill(edge, -1);
        int x0 = Size, y0 = Size, x1 = -1, y1 = -1, count = 0;
        for (int i = 0, cells = data[at++]; i < cells; i++, at += 7)
        {
            int x = CentreX + (sbyte)data[at], y = CentreY + (sbyte)data[at + 1], u = left + data[at + 2], v = top + data[at + 3], w = data[at + 4], h = data[at + 5], z = data[at + 6];
            w = Math.Min(w, group.Width - u); h = Math.Min(h, bottom - v);
            if (w <= 0 || h <= 0) continue;
            bool turned = (z & 1) != 0, upside = (z & 2) != 0;
            int From(int cx, int cy) => (v + (upside ? h - 1 - cy : cy)) * group.Width + u + (turned ? w - 1 - cx : cx);
            bool Solid(int cx, int cy) => cx >= 0 && cy >= 0 && cx < w && cy < h && group.Dots[From(cx, cy)] is var dot && dot > 0 && dot < group.Colours.Length;
            for (var cy = 0; cy < h; cy++)
                for (var cx = 0; cx < w; cx++)
                {
                    int from = From(cx, cy), to = (y + cy) * Size + x + cx, mark = from * 4 + (z & 3);
                    if (group.Dots[from] is var dot && dot > 0 && dot < group.Colours.Length)
                    {
                        if (picture[to] == 0) count++;
                        picture[to] = dot; body[to] = mark;
                        x0 = Math.Min(x0, x + cx); x1 = Math.Max(x1, x + cx); y0 = Math.Min(y0, y + cy); y1 = Math.Max(y1, y + cy);
                    }
                    else if (Solid(cx - 1, cy) || Solid(cx + 1, cy) || Solid(cx, cy - 1) || Solid(cx, cy + 1) || Solid(cx - 1, cy - 1) || Solid(cx + 1, cy - 1) || Solid(cx - 1, cy + 1) || Solid(cx + 1, cy + 1)) edge[to] = mark;
                }
        }
        if (count < 20) return;
        x0 = Math.Max(0, x0 - 2); y0 = Math.Max(0, y0 - 2); x1 = Math.Min(Size - 1, x1 + 2); y1 = Math.Min(Size - 1, y1 + 2);
        int width = x1 - x0 + 1, height = y1 - y0 + 1;
        var rgba = new byte[width * height * 4];
        int[] cutBody = new int[width * height], cutEdge = new int[width * height];
        var needed = false;
        for (var y = 0; y < height; y++)
            for (var x = 0; x < width; x++)
            {
                int from = (y0 + y) * Size + x0 + x, to = y * width + x, dot = picture[from];
                Colour(group.Colours[dot], rgba, to * 4);
                rgba[to * 4 + 3] = (byte)(dot > 0 && !IsShadow(group.Colours, dot) ? 255 : 0);
                cutBody[to] = body[from]; cutEdge[to] = dot > 0 ? -1 : edge[from];
                if (body[from] >= 0 && !needed) needed = group.Lacks(body[from] >> 2, pack);
            }
        if (needed) group.Frames.Add((rgba, width, height, cutBody, cutEdge));
    }

    private static (int, int) Piece(Group group, int dot) => (dot % group.Width / group.PieceWidth, dot / group.Width / group.PieceHeight);

    private static void Hand(Group group, HdPictures.Unit unit, HdPictures pack)
    {
        if (group.Frames.Count == 0) return;
        group.Enlarged = new byte[]?[group.Frames.Count];
        for (var i = 0; i < group.Frames.Count; i++) { var at = i; var frame = group.Frames[i]; unit.Jobs.Add(new(frame.Rgba, frame.Width, frame.Height, big => group.Enlarged[at] = big)); }
        unit.Finish.Add(() => TakeApart(group, pack));
    }

    private static void TakeApart(Group group, HdPictures pack)
    {
        // A dot of the game's picture: its 4x4 new ones, from the frame where most of the dots around it are those of the picture
        // too. In the others something lies over it, or it is where two pieces meet.
        var dots = new Dictionary<int, (int Fit, byte[] Block)>();
        for (var i = 0; i < group.Frames.Count; i++)
        {
            var (rgba, w, h, bodyMarks, edgeMarks) = group.Frames[i];
            var big = group.Enlarged[i]!;
            bool[] figure = new bool[w * h], shadow = new bool[w * h], all = new bool[w * h];
            for (var p = 0; p < w * h; p++)
            {
                figure[p] = rgba[p * 4 + 3] > 0;
                shadow[p] = bodyMarks[p] >= 0 && !figure[p];
                all[p] = bodyMarks[p] >= 0;
            }
            var near = Wider(shadow, w, h); var beside = Wider(near, w, h);
            bool[] inside = HdArt.Outline(figure, w, h), whole = HdArt.Outline(all, w, h);
            var dark = new byte[3];
            for (var p = 0; p < w * h; p++) if (shadow[p]) { Colour(group.Colours[group.Dots[bodyMarks[p] >> 2]], dark, 0); break; }
            foreach (var marks in new[] { bodyMarks, edgeMarks })
                for (var p = 0; p < w * h; p++)
                {
                    if (marks[p] < 0) continue;
                    bool turned = (marks[p] & 1) != 0, upside = (marks[p] & 2) != 0;
                    int own = marks[p] >> 2, fit = 0;
                    var known = dots.TryGetValue(own, out var best);
                    if (known && best.Fit == 8) continue;
                    for (var y = -1; y <= 1; y++)
                        for (var x = -1; x <= 1; x++)
                        {
                            int column = p % w + x, line = p / w + y, wanted = own + (upside ? -y : y) * group.Width + (turned ? -x : x);
                            if (x == 0 && y == 0 || column < 0 || line < 0 || column >= w || line >= h || wanted < 0 || wanted >= group.Dots.Length) continue;
                            var there = bodyMarks[line * w + column];
                            if (there >= 0 ? there >> 2 == wanted : group.Dots[wanted] == 0) fit++;
                        }
                    if (known && best.Fit >= fit) continue;
                    var block = new byte[64];
                    for (var y = 0; y < 4; y++)
                        for (var x = 0; x < 4; x++)
                        {
                            int from = (p / w * 4 + y) * w * 4 + p % w * 4 + x, to = ((upside ? 3 - y : y) * 4 + (turned ? 3 - x : x)) * 4;
                            var solid = inside[from];
                            if (!solid && beside[p]) dark.CopyTo(block, to); else Array.Copy(big, from * 3, block, to, 3);
                            block[to + 3] = (byte)(solid || (near[p] && whole[from]) ? 255 : 0);
                        }
                    dots[own] = (fit, block);
                }
            group.Enlarged[i] = null;
        }
        foreach (var piece in dots.GroupBy(each => Piece(group, each.Key)))
        {
            var names = group.NamesOf(piece.Key);
            var done = pack.Enlarged(names[0]);
            if (piece.All(each => HdPictures.Has(done, group.InPiece(each.Key)))) continue;
            var own = new byte[group.PieceWidth * group.PieceHeight / 8];
            foreach (var each in piece) own[group.InPiece(each.Key) >> 3] |= (byte)(1 << (group.InPiece(each.Key) & 7));
            int w = group.PieceWidth * 4, left = piece.Key.Item1 * group.PieceWidth, top = piece.Key.Item2 * group.PieceHeight;
            var picture = Plain(group.PieceWidth, group.PieceHeight, (x, y) => group.Dots[(top + y) * group.Width + left + x], group.Colours);
            foreach (var (dot, (_, block)) in piece)
                for (var y = 0; y < 4; y++) block.AsSpan(y * 16, 16).CopyTo(picture.AsSpan((((dot / group.Width - top) * 4 + y) * w + (dot % group.Width - left) * 4) * 4));
            if (names[3] != names[2] && group.Colours.Any(c => c >= 0x8000))
            {
                var some = (byte[])picture.Clone();
                SeeThrough(some, group.PieceWidth, group.PieceHeight, (x, y) => group.Dots[(top + y) * group.Width + left + x], group.Colours);
                pack.Save(names[3], some, w, group.PieceHeight * 4, own);
            }
            var through = (byte[])picture.Clone();
            for (var p = 3; p < through.Length; p += 4) through[p] = (byte)(through[p] >= 128 ? 240 : 0);
            pack.Save(names[2], through, w, group.PieceHeight * 4, own);
            pack.Save(names[0], picture, w, group.PieceHeight * 4, own, twin: names[1]);         // last: a run that is stopped looks at this one
        }
        group.Frames.Clear();
    }

    private static bool[] Wider(bool[] shape, int w, int h)
    {
        var wide = new bool[w * h];
        for (var y = 0; y < h; y++)
            for (var x = 0; x < w; x++)
                if (shape[y * w + x]) for (var j = Math.Max(0, y - 1); j <= Math.Min(h - 1, y + 1); j++) for (var i = Math.Max(0, x - 1); i <= Math.Min(w - 1, x + 1); i++) wide[j * w + i] = true;
        return wide;
    }

    /// <summary>For the drawing where only the marked colours are see-through.</summary>
    private static void SeeThrough(byte[] picture, int width, int height, Func<int, int, int> dot, ushort[] colours)
    {
        bool Marked(int x, int y) => colours[Math.Min(dot(x, y), colours.Length - 1)] >= 0x8000;
        for (var y = 0; y < height; y++)
            for (var x = 0; x < width; x++)
            {
                var see = Marked(x, y);
                if (colours[Math.Min(dot(x, y), colours.Length - 1)] == 0)          // the new rim belongs to the dot beside it
                    for (var j = Math.Max(0, y - 1); j <= Math.Min(height - 1, y + 1); j++) for (var i = Math.Max(0, x - 1); i <= Math.Min(width - 1, x + 1); i++) see |= Marked(i, j);
                if (!see) continue;
                for (var j = 0; j < 4; j++) for (var i = 0; i < 4; i++) { var at = ((y * 4 + j) * width * 4 + x * 4 + i) * 4 + 3; if (picture[at] >= 128) picture[at] = 240; }
            }
    }

    /// <summary>The game's own dots, only larger: for what no figure uses.</summary>
    private static byte[] Plain(int width, int height, Func<int, int, int> dot, ushort[] colours)
    {
        var picture = new byte[width * height * 64];
        var one = new byte[4];
        for (var y = 0; y < height; y++)
            for (var x = 0; x < width; x++)
            {
                var c = colours[Math.Min(dot(x, y), colours.Length - 1)];
                Colour(c, one, 0); one[3] = (byte)(c == 0 ? 0 : 255);
                for (var j = 0; j < 4; j++) for (var i = 0; i < 4; i++) one.CopyTo(picture, ((y * 4 + j) * width * 4 + x * 4 + i) * 4);
            }
        return picture;
    }

    /// <summary>Everybody who stands in a place, and the monsters met there.</summary>
    private static void People(Area area, HdPictures.Unit unit, HdPictures pack)
    {
        if (area.Figures is not { } data || area.Cast is not { } cast) return;
        var groups = new Dictionary<string, Group>();
        for (var i = 0; i < I32(cast, 0) && 12 + 8 * i <= cast.Length; i++)
        {
            int at = 4 + 8 * i, colours = cast[at + 2] + 16, page = cast[at + 4], down = cast[at + 5];
            var few = cast[at + 3] == 0;
            int first = (16 + (colours >> 4)) * 256 + (colours & 15) * 16, size = few ? 16 : 256, wide = few ? 4 : 2;
            if (first + size > area.Colours.Length) continue;
            var palette = area.Colours.AsSpan(first, size).ToArray();
            if (palette.All(c => c == 0)) continue;
            var key = Xxh3.Name(Bytes(palette));
            if (!groups.TryGetValue(key, out var group))
                groups[key] = group = new() { Dots = area.Dots(few), Width = 1024 * wide, Height = 512, PieceWidth = 32 * wide, PieceHeight = 32, Colours = palette, Source = (x, y) => area.Words(x * 32, y * 32, 32, 32) };
            try
            {
                int start = I32(data, 4 * i), left = (page & 15) * 64 * wide, top = (page >> 4 & 1) * 256;
                var seen = new HashSet<int>();
                for (int move = 0, moves = I32(data, start) / 4; move < moves; move++) Frames(group, data, start + I32(data, start + 4 * move), left, top + down, top + 256, seen, pack);
            }
            catch (Exception error) when (error is IndexOutOfRangeException or ArgumentOutOfRangeException) { }     // a list that is no list: those figures stay as they are
        }
        foreach (var group in groups.Values) Hand(group, unit, pack);
    }

    /// <summary>One movement: how long each step stays and which frame it shows, then where the frames are.</summary>
    private static void Frames(Group group, byte[] data, int list, int left, int top, int bottom, HashSet<int> seen, HdPictures pack)
    {
        int count = data[list + 1], frames = list + 2 + 2 * count, known = U16(data, frames) / 2;
        for (var j = 0; j < count; j++)
        {
            if (data[list + 2 + 2 * j] >= 0x80 || data[list + 3 + 2 * j] >= known) continue;
            var at = frames + U16(data, frames + 2 * data[list + 3 + 2 * j]);
            if (seen.Add(at)) Frame(group, data, at, left, top, bottom, pack);
        }
    }

    /// <summary>The party on the map and in fights, and the dragons: several figures in a file, each with sheets of its own.</summary>
    private static void Party(List<HdDisc.Part> parts, HdPictures.Unit unit, HdPictures pack)
    {
        foreach (var part in parts)
        {
            var data = part.Data;
            if (part.Type == 1) { try { data = HdDisc.Unpack(data); } catch (Exception error) when (error is IndexOutOfRangeException or ArgumentOutOfRangeException) { continue; } }
            else if (part.Type != 4 && (part.Type != 0 || part.Address != 0x80083818)) continue;
            // A file with one figure starts with the figure itself: its first number is the length of its own head.
            var starts = part.Type != 1 ? new[] { 0 } : Enumerable.Range(0, Math.Clamp(I32(data, 0) / 4, 0, 16)).Select(i => I32(data, 4 * i)).ToArray();
            foreach (var start in starts)
            {
                var end = starts.Where(each => each > start).DefaultIfEmpty(data.Length).Min();
                if (start < 0 || end - start < 64 || end > data.Length) continue;
                var own = data[start..end];
                if (pack.First(Xxh3.Name(own))) Figure(own, unit, pack);     // the same people come in up to twenty files
            }
        }
    }

    private static void Figure(byte[] data, HdPictures.Unit unit, HdPictures pack)
    {
        try
        {
            int sheets = I32(data, 0), colours = I32(data, 4), moves = I32(data, 8), which = I32(data, 12);
            var before = new HashSet<string>();
            for (int set = 0, sets = I32(data, colours) / 4; set < sets; set++)
            {
                var palette = new ushort[16];
                Buffer.BlockCopy(data, colours + I32(data, colours + 4 * set), palette, 0, 32);
                if (palette.All(c => c == 0) || !before.Add(Xxh3.Name(Bytes(palette)))) continue;
                var groups = new Dictionary<int, (Group? Group, HashSet<int> Seen)>();
                for (int move = 0, count = U16(data, moves) / 2; move < count; move++)
                {
                    if (which + move / 2 >= data.Length) break;
                    int sheet = data[which + move / 2];                      // seen from the front and from behind: one sheet for both
                    try
                    {
                        if (!groups.TryGetValue(sheet, out var one)) groups[sheet] = one = (sheet < I32(data, sheets) / 4 ? Sheet(data, sheets + I32(data, sheets + 4 * sheet), palette) : null, new());
                        if (one.Group is { } group) Frames(group, data, moves + U16(data, moves + 2 * move), 0, 0, group.Height, one.Seen, pack);
                    }
                    catch (Exception error) when (error is IndexOutOfRangeException or ArgumentException) { groups.TryAdd(sheet, (null, new())); }
                }
                foreach (var (group, _) in groups.Values) if (group is not null) Hand(group, unit, pack);
            }
        }
        catch (Exception error) when (error is IndexOutOfRangeException or ArgumentException) { }
    }

    private static Group? Sheet(byte[] data, int at, ushort[] palette)
    {
        int words = U16(data, at), height = U16(data, at + 2), type = I32(data, at + 4), size = words * height * 2, n = 0;
        at += 8;
        if (words != 64 || height is <= 0 or > 256) return null;
        var source = new byte[size];
        if (type == 2)
        {
            at += 4;
            var ring = new byte[512];
            int r = 494, flags = 0;
            while (n < size)
            {
                flags >>= 1;
                if ((flags & 0x100) == 0) flags = data[at++] | 0xff00;
                if ((flags & 1) != 0) { ring[r] = source[n++] = data[at++]; r = (r + 1) & 511; continue; }
                int from = data[at] | (data[at + 1] & 0xf0) << 4, length = (data[at + 1] & 15) + 3;
                at += 2;
                for (var k = 0; k < length && n < size; k++) { ring[r] = source[n++] = ring[(from + k) & 511]; r = (r + 1) & 511; }
            }
        }
        else if (type == 0) Array.Copy(data, at, source, 0, size);
        else return null;
        var dots = new byte[size * 2];
        for (var i = 0; i < size; i++) { dots[2 * i] = (byte)(source[i] & 15); dots[2 * i + 1] = (byte)(source[i] >> 4); }
        return new() { Dots = dots, Width = 256, Height = height, PieceWidth = 256, PieceHeight = height, Colours = palette, Source = (_, _) => source };
    }

    // ---- places ----

    /// <summary>A page of picture memory in certain colours, as the map names it: 32 of them, for floors, walls and things.</summary>
    private readonly record struct Bank(int X, int Y, bool Few, int Colours);

    private static Bank BankOf(byte[] m, int i) => BankOf(m[0xe4 + i], m[0x104 + i], i);
    private static Bank BankOf(int page, int colours, int i)
    {
        var row = (colours & 15) + (i >= 16 && (page & 0x40) != 0 ? 16 : 0);
        return new((page & 15) * 64, (page >> 4 & 1) * 256, (page & 0x80) == 0, row * 256 + (colours >> 4) * 16);
    }

    private static readonly (int Wide, int High)[] TileSizes = { (31, 31), (15, 15), (47, 31), (63, 31) };

    /// <summary>Which parts of the pages a map uses.</summary>
    private static Dictionary<Bank, Page> Used(byte[]? map, List<(byte[] Data, int At)> jointed)
    {
        var used = new Dictionary<Bank, Page>();
        void Use(int bank, params (int U, int V)[] q) { if (bank is >= 0 and <= 31) UseOf(BankOf(map!, bank), q); }
        void UseOf(Bank key, params (int U, int V)[] q)
        {
            if (!used.TryGetValue(key, out var page)) used[key] = page = new(new bool[65536], new byte[65536]);
            int left = Math.Max(0, q.Min(p => p.U)), right = Math.Min(255, q.Max(p => p.U)), top = Math.Max(0, q.Min(p => p.V)), bottom = Math.Min(255, q.Max(p => p.V));
            for (var v = top; v <= bottom; v++)
                for (var u = left; u <= right; u++)
                {
                    page.Used[v * 256 + u] = true;
                    page.Rims[v * 256 + u] |= (byte)((u == left ? 1 : 0) | (u == right ? 2 : 0) | (v == top ? 4 : 0) | (v == bottom ? 8 : 0));
                }
        }
        // Things with parts: each square names its four corners, then its page (the second 16 may be the model's own), then the four places in the picture.
        foreach (var (data, head) in jointed)
        {
            var own = data.AsSpan(head + 0x18, 32).IndexOfAnyExcept((byte)0) >= 0;
            int parts = head + U16(data, head + 6), squares = head + U16(data, head + 8);
            for (var p = parts; p < squares && p + 16 <= data.Length; p += 16)
                for (int i = 0, at = squares + 20 * U16(data, p + 6); i < data[p + 2] && at + 20 <= data.Length; i++, at += 20)
                {
                    int bank = data[at + 4] & 31;
                    if (map is null && !(own && bank >= 16)) continue;
                    UseOf(own && bank >= 16 ? BankOf(data[head + 0x18 + bank - 16], data[head + 0x28 + bank - 16], bank) : BankOf(map!, bank),
                        (data[at + 8], data[at + 9]), (data[at + 10], data[at + 11]), (data[at + 12], data[at + 13]), (data[at + 14], data[at + 15]));
                }
        }
        if (map is not { } m) return used;
        // Walls and models: four corners in space, the first one with the page's number, then four in the picture.
        void Face(int at, int size) { if (at + size <= m.Length) Use(m[at + 3], (m[at + 16], m[at + 17]), (m[at + 18], m[at + 19]), (m[at + 20], m[at + 21]), (m[at + 22], m[at + 23])); }
        for (var g = 0; g < m[0]; g++)
        {
            var grid = I32(m, 4 + 4 * g);
            if (grid <= 0 || grid + 20 > m.Length) continue;
            int rows = grid + I32(m, grid + 4), tiles = grid + I32(m, grid + 8), lists = grid + I32(m, grid + 12), faces = grid + I32(m, grid + 16);
            for (int z = 0, high = U16(m, grid + 2); z < high && rows + 4 * z + 4 <= m.Length; z++)
                for (int i = 0, count = m[rows + 4 * z + 1], first = U16(m, rows + 4 * z + 2); i < count; i++)
                {
                    var t = tiles + 16 * (first + i);
                    if (t + 16 > m.Length) break;
                    int walls = 0, wall = 0;
                    if ((m[t] & 1) != 0)
                    {
                        var (wide, tall) = TileSizes[m[t + 2] >> 4 & 3];
                        int u = (m[t + 3] & 15) * 16, v = m[t + 3] & 0xf0, list = m[t + 1] | (m[t + 2] & 0xc0) << 2;
                        Use(m[t + 2] & 15, (u, v), (u + wide, v + tall));
                        if (list != 0x3ff && lists + 4 * list + 4 <= m.Length) (walls, wall) = (U16(m, lists + 4 * list), U16(m, lists + 4 * list + 2));
                    }
                    else (walls, wall) = (U16(m, t) >> 1, U16(m, t + 2));
                    for (var j = 0; j < walls; j++) Face(faces + 32 * (wall + j), 32);
                }
        }
        for (var k = 0; k < m[1]; k++)
        {
            var model = I32(m, 0x24 + 4 * k);
            if (model <= 0 || model + 8 > m.Length) continue;
            if (jointed.Contains((m, model))) continue;
            for (int j = 0, count = U16(m, model); j < count; j++) Face(model + 8 + 24 * j, 24);
        }
        return used;
    }

    private static byte[] Bits(int wide, Func<int, int, bool> dot)
    {
        var bits = new byte[wide * 32 / 8];
        for (var y = 0; y < 32; y++) for (var x = 0; x < wide; x++) if (dot(x, y)) bits[(y * wide + x) >> 3] |= (byte)(1 << (x & 7));
        return bits;
    }

    /// <summary>A tile's straight side stays straight, whatever lies beside it on the page: a rounded corner would be a hole in the floor.</summary>
    private static void StraightRims(bool[] inside, bool[] solid, bool[] use, byte[] rims)
    {
        for (var y = 0; y < 256; y++)
            for (var x = 0; x < 256; x++)
            {
                var at = y * 256 + x;
                var rim = rims[at];
                if (!use[at] || rim == 0) continue;
                int left = (rim & 1) != 0 ? x : Math.Max(0, x - 1), right = (rim & 2) != 0 ? x : Math.Min(255, x + 1), top = (rim & 4) != 0 ? y : Math.Max(0, y - 1), bottom = (rim & 8) != 0 ? y : Math.Min(255, y + 1);
                var same = true;
                for (var j = top; j <= bottom; j++) for (var i = left; i <= right; i++) same &= solid[j * 256 + i] == solid[at];
                if (same) for (var j = 0; j < 4; j++) for (var i = 0; i < 4; i++) inside[(y * 4 + j) * 1024 + x * 4 + i] = solid[at];
            }
    }

    /// <summary>What a map uses of one page of pictures, and the rims of the tiles in it: 1 left, 2 right, 4 top, 8 bottom.</summary>
    private sealed record Page(bool[] Used, byte[] Rims);

    /// <summary>
    /// Tiles that lie side by side on the page lie elsewhere on the map. The upscaler draws the edge between them, which would be a
    /// dark line across a floor. So near a rim only colours count that are there inside the same tile.
    /// </summary>
    private static byte[] InsideRims(byte[] big, byte[] rgba, bool[] solid, byte[] rims)
    {
        for (var y = 0; y < 256; y++)
            for (var x = 0; x < 256; x++)
            {
                var at = y * 256 + x;
                var rim = rims[at];
                if (!solid[at] || rim == 0 && (x == 0 || (rims[at - 1] & 1) == 0) && (x == 255 || (rims[at + 1] & 2) == 0) && (y == 0 || (rims[at - 256] & 4) == 0) && (y == 255 || (rims[at + 256] & 8) == 0)) continue;
                int left = (rim & 1) != 0 ? x : Math.Max(0, x - 1), right = (rim & 2) != 0 ? x : Math.Min(255, x + 1), top = (rim & 4) != 0 ? y : Math.Max(0, y - 1), bottom = (rim & 8) != 0 ? y : Math.Min(255, y + 1);
                for (var k = 0; k < 3; k++)
                {
                    int least = 255, most = 0;
                    for (var j = top; j <= bottom; j++) for (var i = left; i <= right; i++) if (solid[j * 256 + i]) { int c = rgba[(j * 256 + i) * 4 + k]; least = Math.Min(least, c); most = Math.Max(most, c); }
                    for (var j = 0; j < 4; j++) for (var i = 0; i < 4; i++) { ref var c = ref big[((y * 4 + j) * 1024 + x * 4 + i) * 3 + k]; c = (byte)Math.Clamp((int)c, least, most); }
                }
            }
        return big;
    }

    /// <summary>Cuts an enlarged part of a page into the pieces the game loads.</summary>
    private static void Tiles(HdPictures pack, Page page, byte[] dots, ushort[] palette, byte[] enlarged, int left, int top, int width, int height, int wide, List<(int X, int Y, string Name, byte[] Dots)> pieces)
    {
        var (use, rims) = page;
        var rgba = new byte[65536 * 4];
        var solid = new bool[65536];
        for (var i = 0; i < 65536; i++) { Colour(palette[dots[i]], rgba, i * 4); solid[i] = palette[dots[i]] != 0 && use[i]; }
        var big = new byte[1024 * 1024 * 3];
        for (var y = 0; y < height * 4; y++) enlarged.AsSpan(y * width * 12, width * 12).CopyTo(big.AsSpan(((top * 4 + y) * 1024 + left * 4) * 3));
        InsideRims(big, rgba, solid, rims);
        var inside = HdArt.Outline(solid, 256, 256);
        StraightRims(inside, solid, use, rims);
        foreach (var (px, py, name, dotsHere) in pieces)
        {
            var picture = Plain(wide, 32, (x, y) => dots[(py * 32 + y) * 256 + px * wide + x], palette);
            for (var y = 0; y < 128; y++)
                for (var x = 0; x < wide * 4; x++)
                {
                    int from = (py * 128 + y) * 1024 + px * wide * 4 + x, to = (y * wide * 4 + x) * 4;
                    if (!use[(py * 32 + y / 4) * 256 + px * wide + x / 4]) continue;
                    Array.Copy(big, from * 3, picture, to, 3);
                    picture[to + 3] = (byte)(inside[from] ? 255 : 0);
                }
            if (palette.Any(c => c >= 0x8000))
            {
                var some = (byte[])picture.Clone();
                SeeThrough(some, wide, 32, (x, y) => dots[(py * 32 + y) * 256 + px * wide + x], palette);
                pack.Save("texupload-ST" + name, some, wide * 4, 128, dotsHere);
            }
            pack.Save("texupload-" + name, picture, wide * 4, 128, dotsHere);
        }
    }

    /// <summary>
    /// The pages a map names, whether something on it shows them or not. And those it does not name, in the colours it does not name
    /// either: only the place's program knows about them, and there are never many.
    /// </summary>
    private static IEnumerable<Bank> Backdrops(Area area, byte[] map)
    {
        var named = Enumerable.Range(0, 32).Where(i => map[0xe4 + i] != 0 || map[0x104 + i] != 0).Select(i => BankOf(map, i)).Distinct().ToArray();
        foreach (var bank in named) yield return bank;
        var rows = Enumerable.Range(0, 16).Where(row => named.All(bank => bank.Colours / 256 != row) && area.Colours.AsSpan(row * 256, 256).ToArray() is var all && all.Distinct().Count() >= 100).ToArray();
        if (rows.Length == 0) yield break;
        bool Free(int x, int y) => !named.Any(bank => bank.Y == y && x < bank.X + (bank.Few ? 64 : 128) && x + 64 > bank.X) && area.Words(x, y, 64, 256).Distinct().Count() > 2;
        foreach (var top in new[] { 256, 0 })
            for (var x = top == 0 ? 512 : 320; x <= 832; x += 64)
                if (Free(x, top) && Free(x + 64, top) && !(top == 0 && area.IsFigures(x)))
                {
                    foreach (var row in rows) yield return new(x, top, false, row * 256);
                    x += 64;
                }
    }

    /// <summary>Small moving things that only a place's program knows: their file, where they lie, their first colours and how many follow.</summary>
    private static readonly (string File, int X, int Y, int Colours, int Count)[] Moving =
    {
        ("AREAD033.EMI", 640, 0, At(251), 8), ("AREAD121.EMI", 832, 256, At(250), 1), ("AREAD140.EMI", 704, 0, At(253), 1), ("AREAE029.EMI", 768, 0, At(505), 8),
    };

    private static void Ground(Area area, HdPictures.Unit unit, HdPictures pack)
    {
        Dictionary<Bank, Page> all;
        try { all = Used(area.Map, area.Jointed); } catch (Exception error) when (error is IndexOutOfRangeException or ArgumentException) { return; }
        var planned = new Dictionary<string, byte[]>();
        foreach (var (bank, page) in all) Plan(bank, page, false);
        // Then what no floor and no wall shows: skies, clouds, what lies behind it all.
        if (area.Map is { } map) foreach (var bank in Backdrops(area, map).Concat(Moving.Where(each => unit.Name.EndsWith(each.File, StringComparison.Ordinal)).SelectMany(each => Rows(each.Colours, each.Count).Select(row => new Bank(each.X, each.Y, true, row * 16))))) Plan(bank, new(Enumerable.Repeat(true, 65536).ToArray(), new byte[65536]), true);

        void Plan(Bank bank, Page page, bool rest)
        {
            var size = bank.Few ? 16 : 256;
            if (bank.Colours + size > area.Colours.Length) return;
            var palette = area.Colours.AsSpan(bank.Colours, size).ToArray();
            if (palette.Distinct().Count() < (rest ? 3 : 2) && palette.All(c => c == 0 || rest)) return;
            var own = Xxh3.Name(Bytes(palette));
            int each = bank.Few ? 4 : 2, wide = 32 * each;
            var pieces = new List<(int X, int Y, string Name, byte[] Dots)>();
            for (var y = 0; y < 8; y++)
                for (var x = 0; x < 256 / wide && bank.X + x * 32 < 1024; x++)
                {
                    var mine = Bits(wide, (i, j) => page.Used[(y * 32 + j) * 256 + x * wide + i]);
                    if (mine.All(bits => bits == 0)) continue;
                    var name = $"P{(bank.Few ? 4 : 8)}-{Xxh3.Name(area.Words(bank.X + x * 32, bank.Y + y * 32, 32, 32))}-{own}-32x32-0-0-{wide}x32-P0-{size - 1}.png";
                    if (!planned.TryGetValue(name, out var done)) done = pack.Enlarged("texupload-" + name);
                    if (rest && (done.Length > 0 || area.Words(bank.X + x * 32, bank.Y + y * 32, 32, 32).Distinct().Count() < 3)) continue;
                    if (!mine.Where((bits, at) => (bits & ~(at < done.Length ? done[at] : 0)) != 0).Any()) continue;
                    planned[name] = mine.Select((bits, at) => (byte)(bits | (at < done.Length ? done[at] : 0))).ToArray();
                    pieces.Add((x, y, name, mine));
                }
            if (pieces.Count == 0) return;
            var dots = new byte[65536];
            for (var y = 0; y < 256; y++)
                for (var x = 0; x < 256 && bank.X + x / each < 1024; x++) { var word = area.Memory[(bank.Y + y) * 1024 + bank.X + x / each]; dots[y * 256 + x] = (byte)(bank.Few ? word >> (4 * (x & 3)) & 15 : word >> (8 * (x & 1)) & 255); }
            // Only the part with something new goes to the upscaler, and a little around it.
            int x0 = Math.Max(0, pieces.Min(piece => piece.X) * wide - 8), x1 = Math.Min(256, (pieces.Max(piece => piece.X) + 1) * wide + 8), y0 = Math.Max(0, pieces.Min(piece => piece.Y) * 32 - 8), y1 = Math.Min(256, (pieces.Max(piece => piece.Y) + 1) * 32 + 8);
            var cut = new byte[(x1 - x0) * (y1 - y0) * 4];
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                {
                    int from = y * 256 + x, to = ((y - y0) * (x1 - x0) + x - x0) * 4;
                    Colour(palette[dots[from]], cut, to);
                    cut[to + 3] = (byte)(palette[dots[from]] != 0 && page.Used[from] ? 255 : 0);
                }
            byte[] enlarged = Array.Empty<byte>();
            unit.Jobs.Add(new(cut, x1 - x0, y1 - y0, done => enlarged = done));
            unit.Finish.Add(() => { Tiles(pack, page, dots, palette, enlarged, x0, y0, x1 - x0, y1 - y0, wide, pieces); enlarged = Array.Empty<byte>(); });
        }
    }
}
