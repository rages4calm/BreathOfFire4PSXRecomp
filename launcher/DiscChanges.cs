using System.Buffers.Binary;
using System.Globalization;
using System.Security.Cryptography;
using System.Text;

/// <summary>
/// Compares the player's disc with a changed one and writes the difference as a package the game lays over the disc while it
/// reads it. Only the changed sectors are kept. A hack made with a disc builder often moves every file by a sector or two;
/// the files are then compared by name and put back where the player's disc has them, and the list of places in the
/// program that only follows the move is left as it was. A file that no longer fits in its old place, as a translation with
/// longer texts makes them, goes whole into a file of its own: the game puts it behind the end of the disc (src/bof4_files.cpp).
/// Where the changed disc has a file is what the list in its program says, for that is where the game reads it. The disc's own
/// folders can say something else; nobody notices that on a PlayStation. The movie read from a place meant for another disc is a
/// white screen with sound (issue 9): the French translation leaves the movie out of the folders and puts its team's logo before it.
/// </summary>
public static class DiscChanges
{
    private const int Raw = 2352, Data = 2048, Head = 0x800, Stream = 0x66;       // Stream: the marks of sound and moving pictures
    private const int MostLonger = 150_000;                                     // sectors: a disc ends at 99:59
    public const string Program = "SLUS_013.24";

    /// <summary>Where the files are. A file inside a folder is "BIN/WORLD00/AREA000.EMI".</summary>
    private static SortedDictionary<string, (int Sector, int Size)> Files(IDiscBytes disc)
    {
        var files = new SortedDictionary<string, (int, int)>(StringComparer.Ordinal);
        var first = Sector(disc, 16);
        if (first[0] != 1 || !first.AsSpan(1, 5).SequenceEqual("CD001"u8)) throw new InvalidDataException("There is no PlayStation disc behind this patch.");
        void Folder(string path, int sector, int size, int depth)
        {
            if (depth > 6 || size is < 0 or > 1 << 20) throw new InvalidDataException("The list of files on the changed disc is damaged.");
            for (var part = 0; part < (size + Data - 1) / Data; part++)
            {
                var list = Sector(disc, sector + part);
                for (var at = 0; at + 33 < Data && list[at] >= 34; at += list[at])
                {
                    var length = list[at + 32];
                    if (at + 33 + length > Data) break;
                    if (length == 1 && list[at + 33] < 2) continue;                  // the folder itself and the one above
                    var name = path + Encoding.Latin1.GetString(list, at + 33, length).Split(';')[0];
                    int start = BinaryPrimitives.ReadInt32LittleEndian(list.AsSpan(at + 2)), bytes = BinaryPrimitives.ReadInt32LittleEndian(list.AsSpan(at + 10));
                    if ((list[at + 25] & 2) != 0) Folder(name + "/", start, bytes, depth + 1);
                    else files[name] = (start, bytes);
                }
            }
        }
        Folder("", BinaryPrimitives.ReadInt32LittleEndian(first.AsSpan(158)), BinaryPrimitives.ReadInt32LittleEndian(first.AsSpan(166)), 0);
        return files;
    }

    private static byte[] Sector(IDiscBytes disc, int number) { var data = new byte[Data]; disc.Read((long)number * Raw + 24, data); return data; }
    private static int Sectors(int bytes) => (int)(((long)bytes + Data - 1) / Data);

    private static byte[] ReadFile(IDiscBytes disc, (int Sector, int Size) file)
    {
        if (file.Size is < Head or > 8 << 20) throw new InvalidDataException("The program on the changed disc is damaged.");
        var data = new byte[Sectors(file.Size) * Data];
        for (var i = 0; i < data.Length / Data; i++) disc.Read((long)(file.Sector + i) * Raw + 24, data.AsSpan(i * Data, Data));
        return data[..file.Size];
    }

    /// <summary>The same content: without the sector's address, and without the check sums a patch may leave wrong. Of plain data
    /// only the content counts, for a disc builder may write the marks before it in its own way.</summary>
    private static bool Same(ReadOnlySpan<byte> a, ReadOnlySpan<byte> b)
    {
        if (((a[18] | b[18]) & Stream) == 0) return a[24..2072].SequenceEqual(b[24..2072]);
        var end = (b[18] & 0x20) != 0 ? 2348 : 2072;
        return a[16..end].SequenceEqual(b[16..end]);
    }

    public sealed record Result(int Sectors, int ProgramPieces, int LongerFiles);

    /// <summary>Writes the package into <paramref name="folder"/>, which must be new. Throws when nothing differs or when it cannot be done.</summary>
    /// <param name="discSha256">The SHA-256 of the player's data track: the game refuses the package on any other disc.</param>
    public static Result Write(IDiscBytes own, IDiscBytes changed, string folder, string id, string name, string author, string kind, string discSha256, IProgress<double>? progress, CancellationToken cancel)
    {
        SortedDictionary<string, (int Sector, int Size)> before = Files(own), after = Files(changed);
        if (!after.ContainsKey(Program)) throw new InvalidDataException("The changed disc is not the American version, which this game is made from.");
        InvalidDataException NoPlace(string file) => new($"This hack rebuilds the disc in a way the game cannot follow yet. The first file without a place: {file}");
        var places = before.Values.Select(file => file.Sector).Order().ToArray();
        byte[] mine = ReadFile(own, before[Program]), theirs = ReadFile(changed, after[Program]);
        if (theirs.Length != mine.Length) throw new InvalidDataException("This hack changes the size of the game's program, which the game cannot follow yet.");
        var list = List(mine, places);
        var folders = after.ToDictionary(file => file.Key, file => file.Value.Sector, StringComparer.Ordinal);
        var elsewhere = new List<string>();
        var streams = new List<string>();
        if (list >= 0)
            foreach (var (path, (sector, size)) in before.ToArray())
            {
                if (path == Program) continue;
                var listed = BinaryPrimitives.ReadInt32LittleEndian(theirs.AsSpan(list + 4 * Array.IndexOf(places, sector)));
                var there = after.TryGetValue(path, out var told);
                var place = listed;
                var length = Length(own, sector, changed, listed);
                if (length is null && there) length = Length(own, sector, changed, place = told.Sector);
                if (length < 0) continue;                                            // nothing to tell it by, and the game has no use for it
                if (there && told.Sector != listed || !there) elsewhere.Add($"{path} folder {(there ? told.Sector : 0)} list {listed} taken {(length is null ? 0 : place)}");
                if (length == 0) { after[path] = (place, 0); streams.Add(path); }
                else if (length is { } known) after[path] = (place, there && told.Sector == place && Sectors(told.Size) <= Sectors(size) ? Math.Max(known, told.Size) : known);
                else if (there && told.Sector != sector) throw NoPlace(path);
            }
        // Sounds and movies go on until something else begins: a translation can put a picture show of its own in front of the movie,
        // and not every disc builder counts the length alike.
        var starts = after.Values.Select(file => (long)file.Sector).Append(changed.Length / Raw).Order().ToArray();
        foreach (var path in streams) after[path] = (after[path].Sector, StreamSectors(changed, after[path].Sector, starts.First(start => start > after[path].Sector)) * Data);
        foreach (var path in before.Keys.Where(path => !after.ContainsKey(path)).ToArray()) before.Remove(path);         // left out there, kept here
        var added = after.Keys.Where(path => !before.ContainsKey(path)).ToArray();
        var longer = before.Keys.Where(path => Sectors(after[path].Size) > Sectors(before[path].Size)).ToList();
        // A file grew or was added, and nothing else had to move: the changed disc is used as it lies.
        var byFile = added.Length == 0 && longer.Count == 0 || before[Program].Sector != after[Program].Sector || changed.Length < own.Length
            || after.Values.Any(file => file.Sector + (long)Sectors(file.Size) > own.Length / Raw);
        if (!byFile) longer.Clear();

        var sectors = new SortedDictionary<int, byte[]>();
        byte[] a = new byte[Raw], b = new byte[Raw];
        void Compare(int here, int there)
        {
            cancel.ThrowIfCancellationRequested();
            own.Read((long)here * Raw, a);
            changed.Read((long)there * Raw, b);
            if (Same(a, b)) return;
            var kept = b.ToArray();
            a.AsSpan(0, 16).CopyTo(kept);
            sectors[here] = kept;
        }
        var program = before[Program];
        Dictionary<uint, uint> moved = new(), other = new();                       // from the own disc's sector to where the list and the folders have it now
        if (byFile)
        {
            long all = before.Values.Sum(file => (long)Sectors(file.Size)), done = 0;
            foreach (var (path, (sector, size)) in before)
            {
                var there = after[path];
                if (sector != there.Sector) moved[(uint)sector] = (uint)there.Sector;
                if (folders.TryGetValue(path, out var old)) other[(uint)sector] = (uint)old;
                if (path == Program) continue;
                var count = Sectors(there.Size);
                if (count > Sectors(size)) continue;                                 // a longer file: below
                for (var i = 0; i < count; i++)
                {
                    Compare(sector + i, there.Sector + i);
                    if ((++done & 1023) == 0) progress?.Report((double)done / all);
                }
            }
        }
        else
        {
            var all = (int)(own.Length / Raw);
            for (var i = 16; i < all; i++)
            {
                if (i < program.Sector || i >= program.Sector + Sectors(program.Size)) Compare(i, i);
                if ((i & 1023) == 0) progress?.Report((double)i / all);
            }
        }

        var load = BinaryPrimitives.ReadUInt32LittleEndian(mine.AsSpan(0x18));
        var pieces = new List<(int At, int Length)>();
        for (var i = Head; i + 4 <= mine.Length; i += 4)
        {
            uint x = BinaryPrimitives.ReadUInt32LittleEndian(mine.AsSpan(i)), y = BinaryPrimitives.ReadUInt32LittleEndian(theirs.AsSpan(i));
            // The list, and behind it where the music track begins: that is about the changed disc, and the game reads the player's own.
            if (byFile && list >= 0 && i >= list && i < list + 4 * places.Length + 4) continue;
            if (x == y || moved.TryGetValue(x, out var place) && (place == y || other.TryGetValue(x, out var old) && old == y)) continue;
            if (pieces.Count > 0 && pieces[^1].At + pieces[^1].Length == i && pieces[^1].Length < 4096) pieces[^1] = (pieces[^1].At, pieces[^1].Length + 4);
            else pieces.Add((i, 4));
        }
        // A file that was added has no number the game could ask for it by. If the changed program names its place, it is needed.
        if (byFile && added.FirstOrDefault(path => pieces.Any(piece => Enumerable.Range(0, piece.Length / 4).Any(i => BinaryPrimitives.ReadInt32LittleEndian(theirs.AsSpan(piece.At + 4 * i)) == after[path].Sector))) is { } needed) throw NoPlace(needed);
        if (sectors.Count == 0 && pieces.Count == 0 && longer.Count == 0) throw new InvalidDataException("This changes nothing on your disc.");

        Directory.CreateDirectory(folder);
        var text = new StringBuilder();
        void Line(FormattableString line) => text.Append(line.ToString(CultureInfo.InvariantCulture)).Append('\n');
        Line($"# Made by the launcher from the player's own patch and disc. It holds only what the patch changes.");
        // For the problem report: names and numbers only.
        Line($"{About}{sectors.Count} sectors, {pieces.Count} pieces of the program, {longer.Count} longer files, {(byFile ? moved.Count : 0)} moved, {elsewhere.Count} not where the folders say, {added.Length} added");
        foreach (var said in elsewhere.OrderBy(said => !said.Contains(".STR ")).Take(12)) Line($"{About}{said}");
        foreach (var path in before.Keys.Where(path => path.EndsWith(".STR", StringComparison.Ordinal))) Line($"{About}{path} {before[path].Sector} {before[path].Size}, there {after[path].Sector} {after[path].Size}, folder {folders.GetValueOrDefault(path)}, {sectors.Keys.Count(at => at >= before[path].Sector && at < before[path].Sector + Sectors(before[path].Size))} sectors differ");
        Line($"{About}changed: {string.Join(", ", before.Where(file => file.Key.Contains("SYSTEM/")).Select(file => (file.Key, Count: sectors.Keys.Count(at => at >= file.Value.Sector && at < file.Value.Sector + Sectors(file.Value.Size)))).Where(file => file.Count > 0 || longer.Contains(file.Key)).Select(file => file.Key[(file.Key.LastIndexOf('/') + 1)..] + (longer.Contains(file.Key) ? " longer" : $" {file.Count}")).Take(60))}");
        Line($"{About}program: {string.Join(" ", pieces.Take(80).Select(piece => $"{load + (uint)(piece.At - Head):X8}+{piece.Length}"))}");
        Line($"format_version = 11\nid = \"{id}\"\nversion = \"{PackageVersion}\"\nname = {Quote(name)}\nauthor = {Quote(author)}\ndescription = \"{kind}\"\nlicense = \"See the hack's own notes\"\nresolver = \"declarative\"\n");
        Line($"[[target]]\ngame_id = \"SLUS-01324\"\ndisc_sha256 = \"{discSha256}\"\n");
        Line($"[[feature]]\nid = \"{Feature}\"\nname = {Quote(name)}\ndescription = \"{kind}\"\ndefault_enabled = false");
        foreach (var (at, length) in pieces)
            Line($"\n[[patch]]\nfeature = \"{Feature}\"\ntarget = \"main_exe\"\naddress = 0x{load + (uint)(at - Head):X8}\nexpected = \"{Hex(mine, at, length)}\"\nreplace = \"{Hex(theirs, at, length)}\"");
        if (longer.Count > 0)
        {
            var (size, hash) = WriteLonger(Path.Combine(folder, "longer.bin"), path =>
            {
                var place = list < 0 ? -1 : list + 4 * Array.IndexOf(places, before[path].Sector);
                if (place < 0) throw NoPlace(path);
                return load + (uint)(place - Head);
            });
            Line($"\n[[resource]]\nfeature = \"{Feature}\"\nid = \"longer\"\nlabel = \"Longer files\"\nformat = \"file\"\nhidden = true\nrequired = true\ndefault = \"longer.bin\"\nsize = {size}\nsha256 = \"{hash}\"");
            Line($"\n[[plugin]]\nfeature = \"{Feature}\"\nid = \"bof4.longer\"");
        }
        var numbers = sectors.Keys.ToArray();
        for (int i = 0, run = 0; i < numbers.Length; run++)
        {
            var start = i;
            // Runs are limited so that no piece is large; each has a file of its own, as the format wants.
            using var piece = new MemoryStream();
            do piece.Write(sectors[numbers[i++]]); while (i < numbers.Length && numbers[i] == numbers[i - 1] + 1 && i - start < 2048);
            var bytes = piece.ToArray();
            var name4 = run.ToString("D4", CultureInfo.InvariantCulture) + ".bin";
            File.WriteAllBytes(Path.Combine(folder, name4), bytes);
            Line($"\n[[overlay]]\nfeature = \"{Feature}\"\ntarget = \"disc_raw\"\noffset = {(long)numbers[start] * Raw}\nfile = \"{name4}\"\nsha256 = \"{Convert.ToHexString(SHA256.HashData(bytes)).ToLowerInvariant()}\"");
        }
        File.WriteAllText(Path.Combine(folder, "manifest.toml"), text.ToString(), new UTF8Encoding(false));
        return new(sectors.Count, pieces.Count, longer.Count);

        // "BOF4LONG", how many files and how many sectors, for each file where the program keeps its place and which of the sectors is
        // its first; then the sectors, without the 16 bytes that say where they were.
        (long Size, string Hash) WriteLonger(string to, Func<string, uint> place)
        {
            var entries = new List<(uint Place, int First)>();
            var count = 0;
            foreach (var path in longer)
            {
                var entry = place(path);
                entries.Add((entry, count));
                // Behind the list the program keeps the places of the two sound files a second time.
                for (var i = list + 4 * places.Length + 4; i < list + 4 * places.Length + 12 && i + 4 <= mine.Length; i += 4)
                    if (BinaryPrimitives.ReadInt32LittleEndian(mine.AsSpan(i)) == before[path].Sector) entries.Add((load + (uint)(i - Head), count));
                if ((count += Sectors(after[path].Size)) > MostLonger) throw NoPlace(path);
            }
            var head = new byte[16 + 8 * entries.Count];
            "BOF4LONG"u8.CopyTo(head);
            for (var i = 0; i < entries.Count; i++)
            {
                BinaryPrimitives.WriteUInt32LittleEndian(head.AsSpan(16 + 8 * i), entries[i].Place);
                BinaryPrimitives.WriteInt32LittleEndian(head.AsSpan(20 + 8 * i), entries[i].First);
            }
            BinaryPrimitives.WriteInt32LittleEndian(head.AsSpan(8), entries.Count);
            BinaryPrimitives.WriteInt32LittleEndian(head.AsSpan(12), count);
            using var file = File.Create(to);
            using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
            void Put(ReadOnlySpan<byte> bytes) { file.Write(bytes); hash.AppendData(bytes); }
            Put(head);
            foreach (var path in longer)
                for (var i = 0; i < Sectors(after[path].Size); i++)
                {
                    cancel.ThrowIfCancellationRequested();
                    changed.Read((long)(after[path].Sector + i) * Raw, b);
                    b.AsSpan(16, 4).CopyTo(b.AsSpan(20));                            // these marks stand there twice
                    Put(b.AsSpan(16));
                }
            return (head.Length + (long)count * (Raw - 16), Convert.ToHexString(hash.GetHashAndReset()).ToLowerInvariant());
        }
    }

    /// <summary>Whether the file that the player's disc has at <paramref name="mine"/> can begin at <paramref name="there"/> on the changed disc:
    /// null if not. How long it is stands in the game's own files, and the game goes by that. 0: sounds or a movie, which do not say it; -1: nothing to tell it by.</summary>
    private static int? Length(IDiscBytes own, int mine, IDiscBytes changed, int there)
    {
        byte[] a = new byte[Raw], b = new byte[Raw];
        own.Read((long)mine * Raw, a);
        if ((a[18] & Stream) == 0 && !a.AsSpan(32, 8).SequenceEqual("MATH_TBL"u8)) return -1;
        if (there < 16 || (there + 1L) * Raw > changed.Length) return null;
        changed.Read((long)there * Raw, b);
        if ((a[18] & Stream) != 0)
        {
            // A movie begins with its first picture, sounds with their first channel.
            if ((b[18] & Stream) == 0 || b[17] != a[17]) return null;
            if (a.AsSpan(24, 4).SequenceEqual(Picture) && !(b.AsSpan(24, 4).SequenceEqual(Picture) && b.AsSpan(28, 2).SequenceEqual(a.AsSpan(28, 2)) && b.AsSpan(32, 4).SequenceEqual(a.AsSpan(32, 4)))) return null;
            return 0;
        }
        var parts = BinaryPrimitives.ReadUInt32LittleEndian(b.AsSpan(24));
        if (!b.AsSpan(32, 8).SequenceEqual("MATH_TBL"u8) || parts is 0 or > 127) return null;
        long length = Data;
        for (var i = 0; i < parts; i++) length += (BinaryPrimitives.ReadUInt32LittleEndian(b.AsSpan(40 + 16 * i)) + Data - 1L) / Data * Data;
        return (there + length / Data) * Raw <= changed.Length && length < 1 << 26 ? (int)length : null;
    }
    private static int StreamSectors(IDiscBytes disc, int first, long end)
    {
        var b = new byte[Raw];
        for (end = Math.Min(end, first + MostLonger + 1L); end > first + 1L; end--)
        {
            disc.Read((end - 1) * Raw, b);
            if ((b[18] & Stream) != 0) break;                                       // what the disc builder filled up with does not count
        }
        return (int)(end - first);
    }
    private static ReadOnlySpan<byte> Picture => new byte[] { 0x60, 1, 1, 0x80 };

    /// <summary>Lines of a package that say what is in it, for the problem report.</summary>
    public const string About = "# about: ";

    /// <summary>Where the program keeps the places of all files, one after the other in the order of the disc; -1 if it has no such list.</summary>
    private static int List(byte[] program, int[] places)
    {
        for (var i = Head; i + 4 * places.Length <= program.Length; i += 4)
        {
            var n = 0;
            while (n < places.Length && BinaryPrimitives.ReadInt32LittleEndian(program.AsSpan(i + 4 * n)) == places[n]) n++;
            if (n == places.Length) return i;
        }
        return -1;
    }

    public const string Feature = "hack", PackageVersion = "1.0.0";
    private static string Hex(byte[] data, int at, int length) => string.Join(' ', data.AsSpan(at, length).ToArray().Select(value => value.ToString("x2", CultureInfo.InvariantCulture)));
    private static string Quote(string text) => "\"" + string.Concat(text.Where(c => c >= ' ')).Replace("\\", "\\\\").Replace("\"", "\\\"") + "\"";
}
