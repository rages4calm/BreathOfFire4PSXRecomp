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
        var moved = new Dictionary<uint, uint>();
        if (byFile)
        {
            long all = before.Values.Sum(file => (long)Sectors(file.Size)), done = 0;
            var starts = after.Values.Select(file => file.Sector).Append((int)(changed.Length / Raw)).Order().ToArray();
            foreach (var (path, (sector, size)) in before)
            {
                var other = after[path];
                if (sector != other.Sector) moved[(uint)sector] = (uint)other.Sector;
                if (path == Program) continue;
                var count = Sectors(other.Size);
                if (count > Sectors(size))
                {
                    own.Read((long)sector * Raw, a);
                    if ((a[18] & Stream) == 0) continue;                             // a longer file of plain data: below
                    // Sound and movies hold more in a sector, and some disc builders count that in.
                    if (other.Size != (long)Sectors(size) * 2336 || starts.First(start => start > other.Sector) - other.Sector < Sectors(size)) throw NoPlace(path);
                    longer.Remove(path);
                    count = Sectors(size);
                }
                for (var i = 0; i < count; i++)
                {
                    Compare(sector + i, other.Sector + i);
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

        byte[] mine = ReadFile(own, program), theirs = ReadFile(changed, after[Program]);
        if (theirs.Length != mine.Length) throw new InvalidDataException("This hack changes the size of the game's program, which the game cannot follow yet.");
        var load = BinaryPrimitives.ReadUInt32LittleEndian(mine.AsSpan(0x18));
        var pieces = new List<(int At, int Length)>();
        for (var i = Head; i + 4 <= mine.Length; i += 4)
        {
            uint x = BinaryPrimitives.ReadUInt32LittleEndian(mine.AsSpan(i)), y = BinaryPrimitives.ReadUInt32LittleEndian(theirs.AsSpan(i));
            if (x == y || moved.TryGetValue(x, out var place) && place == y) continue;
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
        Line($"format_version = 11\nid = \"{id}\"\nversion = \"{PackageVersion}\"\nname = {Quote(name)}\nauthor = {Quote(author)}\ndescription = \"{kind}\"\nlicense = \"See the hack's own notes\"\nresolver = \"declarative\"\n");
        Line($"[[target]]\ngame_id = \"SLUS-01324\"\ndisc_sha256 = \"{discSha256}\"\n");
        Line($"[[feature]]\nid = \"{Feature}\"\nname = {Quote(name)}\ndescription = \"{kind}\"\ndefault_enabled = false");
        foreach (var (at, length) in pieces)
            Line($"\n[[patch]]\nfeature = \"{Feature}\"\ntarget = \"main_exe\"\naddress = 0x{load + (uint)(at - Head):X8}\nexpected = \"{Hex(mine, at, length)}\"\nreplace = \"{Hex(theirs, at, length)}\"");
        if (longer.Count > 0)
        {
            var list = List(mine, places);
            var (size, hash) = WriteLonger(Path.Combine(folder, "longer.bin"), path =>
            {
                var place = list < 0 ? -1 : list + 4 * Array.IndexOf(places, before[path].Sector);
                if (place < 0 || BinaryPrimitives.ReadInt32LittleEndian(theirs.AsSpan(place)) != after[path].Sector) throw NoPlace(path);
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
            var head = new byte[16 + 8 * longer.Count];
            "BOF4LONG"u8.CopyTo(head);
            var count = 0;
            for (var i = 0; i < longer.Count; i++)
            {
                BinaryPrimitives.WriteUInt32LittleEndian(head.AsSpan(16 + 8 * i), place(longer[i]));
                BinaryPrimitives.WriteInt32LittleEndian(head.AsSpan(20 + 8 * i), count);
                if ((count += Sectors(after[longer[i]].Size)) > MostLonger) throw NoPlace(longer[i]);
            }
            BinaryPrimitives.WriteInt32LittleEndian(head.AsSpan(8), longer.Count);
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
