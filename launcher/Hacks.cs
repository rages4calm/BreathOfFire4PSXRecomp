using System.IO.Compression;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Companion.Launcher.Core;

/// <summary>
/// The hacks and translations the player added. A copy of each patch is kept with the launcher's own files, so that the
/// download can be deleted; what the game reads is made from it and the player's disc (DiscChanges).
/// </summary>
public sealed class Hacks(string folder)
{
    /// <param name="Id">The name of its package in the game folder.</param>
    /// <param name="Kind">"hack", "translation", or "unknown" when the launcher does not know the file.</param>
    /// <param name="Disc">For an already patched disc: where it is. Otherwise the patch is in the launcher's folder.</param>
    public sealed record Entry(string Id, string Name, string Author, string Kind, string Note, string? Disc = null, string? Own = null)
    {
        /// <summary>The folder for its saves: readable, and never the same for two hacks.</summary>
        public string SaveFolder => string.Concat(Name.Select(c => char.IsAsciiLetterOrDigit(c) || c is '.' or '-' ? char.ToLowerInvariant(c) : '-')).Trim('-', '.') + "-" + Id[^6..];
    }

    /// <param name="Own">The options it brings itself, separated by spaces: they stay as shipped while it is played.</param>
    /// <param name="Hash">How the patch's SHA-256 begins.</param>
    private sealed record Known(string Hash, string Name, string Author, string Kind, string Own, string Note);
    private static readonly Known[] Table = new Known[]
    {
        new("a5a4a02c2ad551da8f1c5c5a", "Better Descriptions 1.0.2", "Naro", "hack", "comfort.descriptions", "The option Descriptions on the Comfort page does the same for the original game."),
        new("051ed2c583c672009300128c", "Cancel Button is Circle", "Naro, with help from Ioev", "hack", "game.buttons", "The option Yes and back buttons on the Game page does the same for the original game."),
        new("9215176101872ec7a05f096f", "German 1.0", "Twisted Phoenix", "translation", "", ""),
        new("275ed5a6064a9a68c48e7b19", "German 1.0", "Twisted Phoenix", "translation", "", ""),
    }.Concat(new (int Level, string Hash)[]
    {
        (3, "eb55524fbc319e53"), (15, "ac60e772e8c15ddc"), (20, "4cfb52d9c61f1695"), (25, "bdc8d04d63d13b4a"), (30, "f32537bb1b89722c"),
        (35, "74c988c96899ceee"), (40, "9b77f3ea7f889806"), (45, "5ec70e95d28d111c"), (50, "49bc0d0fcb6576a3"), (55, "4b5e41051f54d6a5"),
        (60, "8f9bf9bf6ad5eb04"), (65, "372f0c64f0902432"), (70, "830b60c04200c2e6"), (75, "bc20ecd984afbe2e"), (80, "6b09464e786ab59d"),
        (85, "a26cd6039bdf9aed"), (90, "d4e3e71ae8cee673"), (95, "f9221094ff9bc9e1"), (99, "aeb86dcbc9ddab90")
    }.Select(patch => new Known(patch.Hash, $"Identify at level {patch.Level}", "navarchos", "hack", "uncut.identify", "The option Scias can Identify on the Uncut page does the same for the original game."))).ToArray();

    private const int Most = 256 << 20;
    private string ListFile => Path.Combine(folder, "hacks.json");
    private string PatchFileOf(string id) => Path.Combine(folder, id + ".patch");
    private List<Entry>? entries;

    public IReadOnlyList<Entry> All
    {
        get
        {
            if (entries is not null) return entries;
            try { entries = JsonSerializer.Deserialize<List<Entry>>(File.ReadAllBytes(ListFile))?.Where(entry => entry is { Id.Length: > 0, Name.Length: > 0 }).ToList(); }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException) { }
            return entries ??= new();
        }
    }
    public Entry? Find(string? id) => All.FirstOrDefault(entry => entry.Id == id);

    /// <summary>Takes in a file the player chose. Returns what it holds; the first is the one to play.</summary>
    /// <exception cref="InvalidDataException">It is nothing the launcher can use, in words for the player.</exception>
    public IReadOnlyList<Entry> Add(string path)
    {
        var found = Path.GetExtension(path).ToLowerInvariant() is ".cue" or ".bin" or ".img" ? new List<(Entry, byte[]?)> { (Patched(path), null) }
            : Patches(path).Select(patch => (Entry: Describe(patch.Name, patch.Data), (byte[]?)patch.Data))
                // One download can hold the same translation twice, for a disc in one file and for one in two: either works here.
                .DistinctBy(patch => patch.Entry.Kind == "unknown" ? patch.Entry.Id : patch.Entry.Name).ToList();
        Directory.CreateDirectory(folder);
        var list = All.ToList();
        foreach (var (entry, data) in found)
        {
            if (data is not null && !File.Exists(PatchFileOf(entry.Id)))
            {
                File.WriteAllBytes(PatchFileOf(entry.Id) + ".new", data);
                File.Move(PatchFileOf(entry.Id) + ".new", PatchFileOf(entry.Id));
            }
            list.RemoveAll(old => old.Id == entry.Id);
            list.Add(entry);
        }
        Save(list);
        return found.Select(item => item.Item1).ToArray();
    }

    public void Remove(string id)
    {
        Save(All.Where(entry => entry.Id != id).ToList());
        File.Delete(PatchFileOf(id));
    }

    private void Save(List<Entry> list)
    {
        File.WriteAllBytes(ListFile + ".new", JsonSerializer.SerializeToUtf8Bytes(list, new JsonSerializerOptions { WriteIndented = true }));
        File.Move(ListFile + ".new", ListFile, overwrite: true);
        entries = list;
    }

    private static string Id(ReadOnlySpan<byte> hash) => "hack." + Convert.ToHexString(hash[..8]).ToLowerInvariant();

    private static Entry Describe(string name, byte[] patch)
    {
        var hash = SHA256.HashData(patch);
        var text = Convert.ToHexString(hash).ToLowerInvariant();
        return Table.FirstOrDefault(known => text.StartsWith(known.Hash, StringComparison.Ordinal)) is { } known ? new(Id(hash), known.Name, known.Author, known.Kind, known.Note, Own: known.Own)
            : new(Id(hash), Title(name), "", "unknown", "");
    }

    /// <summary>"BoF3_PT-BR_v1.0.xdelta" becomes "BoF3 PT-BR v1.0".</summary>
    private static string Title(string name)
    {
        name = Path.GetFileName(name.Replace('\\', '/'));
        var dot = name.LastIndexOf('.');
        name = (dot > 0 ? name[..dot] : name).Replace('_', ' ').Trim();
        return name.Length == 0 ? "Patch" : name.Length > 60 ? name[..60] : name;
    }

    private static Entry Patched(string path)
    {
        DiscTrack? track;
        PlayStationDisc? game;
        try { (track, game) = DiscImage.Open(path).DataTrack is { } found ? (found, PlayStationDisc.Read(found)) : (null, null); }
        catch (DiscImageException error) { throw new InvalidDataException(error.Message, error); }
        if (track is null || game is null) throw new InvalidDataException("This is not a PlayStation disc.");
        if (game.Serial != "SLUS-01324") throw new InvalidDataException("This is not a changed copy of the American disc. The game is made from that version, so only changes to it can work.");
        var file = new FileInfo(track.FilePath);
        return new(Id(SHA256.HashData(Encoding.UTF8.GetBytes($"{file.FullName}|{file.Length}|{file.LastWriteTimeUtc.Ticks}"))), Title(Path.GetFileName(path)), "", "unknown", "", track.FilePath);
    }

    private static List<(string Name, byte[] Data)> Patches(string path)
    {
        if (new FileInfo(path) is { Exists: true, Length: > Most }) throw new InvalidDataException("This file is too large to be a patch.");
        var file = File.ReadAllBytes(path);
        if (PatchFile.IsPatch(file)) return new() { (Path.GetFileName(path), file) };
        IEnumerable<(string Name, byte[] Data)> inside;
        if (file.AsSpan().StartsWith("PK\x3\x4"u8))
        {
            var list = new List<(string, byte[])>();
            using var zip = new ZipArchive(new MemoryStream(file));
            foreach (var entry in zip.Entries.Where(entry => entry.Length is > 0 and <= Most))
            {
                using var stream = entry.Open();
                var start = new byte[Math.Min(entry.Length, 64)];
                stream.ReadExactly(start);
                if (!PatchFile.IsPatch(start) && !SevenZip.Is(start)) continue;
                var data = new byte[entry.Length];
                start.CopyTo(data, 0);
                stream.ReadExactly(data.AsSpan(start.Length));
                list.Add((entry.FullName, data));
            }
            inside = list;
        }
        else if (SevenZip.Is(file)) inside = SevenZip.Read(file);
        else if (file.AsSpan().StartsWith("Rar!"u8)) throw new InvalidDataException("The launcher cannot open a .rar. Unpack it and add the patch file that is inside.");
        else throw new InvalidDataException("This is not a patch the launcher knows. It takes .xdelta and .ppf files, a .zip or .7z with one inside, or a disc that is already patched.");
        var patches = inside.Where(item => PatchFile.IsPatch(item.Data)).OrderBy(item => item.Name, StringComparer.OrdinalIgnoreCase).ToList();
        // Patches for single files of the disc, which only their author's program can put in place.
        if (patches.Count > 0 && patches.All(item => Path.GetFileNameWithoutExtension(item.Name) is var name && (name.Contains(".EMI", StringComparison.OrdinalIgnoreCase) || name.StartsWith("SLUS_", StringComparison.OrdinalIgnoreCase) || name.StartsWith("AREA", StringComparison.OrdinalIgnoreCase))))
            throw new InvalidDataException("This download is a program that changes single files of the disc. Look at the Uncut page first: the cut scenes, the Dengeki Store and Identify are there, each with its own switch. Or use the program on a copy of your disc and add the changed copy here.");
        if (patches.Count == 0) throw new InvalidDataException("There is no .xdelta or .ppf patch in this file. If it holds a program that patches the disc, use that on a copy of your disc and add the changed copy here. The Tools page makes such a copy.");
        return patches;
    }

    // ---------------------------------------------------------------- what the game reads

    public static string PackageFolder(string game, string id) => Path.Combine(game, "mods", "installed", id, DiscChanges.PackageVersion);
    private static string Manifest(string game, string id) => Path.Combine(PackageFolder(game, id), "manifest.toml");

    /// <summary>The package is there and names this disc. The game takes a disc's check sum over the whole file, so a disc that is one file for
    /// data and music has another one than the data track alone: <paramref name="whole"/> is that file.</summary>
    public static bool Made(string game, string id, string? whole = null)
    {
        var path = Manifest(game, id);
        if (!File.Exists(path)) return false;
        return whole is null || Top(path).Contains(Mark(whole));
    }

    /// <summary>What is in it and the discs it is for stand at the top.</summary>
    private static string Top(string manifest)
    {
        using var file = File.OpenRead(manifest);
        var top = new byte[16384];
        return Encoding.UTF8.GetString(top, 0, file.ReadAtLeast(top, top.Length, throwOnEndOfStream: false));
    }

    /// <summary>Up to 0.2.3 a package could hold places of the changed disc. It is made again, as long as what it is made from is there.</summary>
    public bool Outdated(string game, Entry entry) =>
        Manifest(game, entry.Id) is var path && File.Exists(path) && File.Exists(entry.Disc ?? PatchFileOf(entry.Id)) && !Top(path).Contains(DiscChanges.About);

    /// <summary>What the packages hold, in names of the disc's files and in numbers, for the problem report.</summary>
    public static IEnumerable<string> About(string game)
    {
        var folder = Path.Combine(game, "mods", "installed");
        if (!Directory.Exists(folder)) yield break;
        foreach (var path in Directory.EnumerateDirectories(folder, "hack.*").Select(at => Manifest(game, Path.GetFileName(at))).Where(File.Exists).OrderByDescending(File.GetLastWriteTimeUtc).Take(3))
        {
            yield return Path.GetFileName(Path.GetDirectoryName(Path.GetDirectoryName(path)))!;
            foreach (var line in Top(path).Split('\n').Where(line => line.StartsWith(DiscChanges.About, StringComparison.Ordinal))) yield return "  " + line[DiscChanges.About.Length..].TrimEnd();
        }
    }

    private static string Mark(string whole) { var file = new FileInfo(whole); return $"# one file: {file.Length} {file.LastWriteTimeUtc.Ticks}\n"; }

    /// <summary>Writes the check sum of a disc in one file into a package that is there. What it changes is the same for every copy of the disc.</summary>
    private static void NameDisc(string path, string whole, CancellationToken cancel)
    {
        var mark = Mark(whole);
        using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        using (var disc = new FileStream(whole, FileMode.Open, FileAccess.Read, FileShare.Read, 1, FileOptions.SequentialScan))
        {
            var block = new byte[1 << 20];
            for (int n; (n = disc.Read(block)) > 0; hash.AppendData(block, 0, n)) cancel.ThrowIfCancellationRequested();
        }
        var text = File.ReadAllText(path);
        var at = text.IndexOf("[[target]]", StringComparison.Ordinal);
        if (at < 0) throw new InvalidDataException("The list of files on the changed disc is damaged.");
        File.WriteAllText(path + ".new", text.Insert(at, $"{mark}[[target]]\ngame_id = \"SLUS-01324\"\ndisc_sha256 = \"{Convert.ToHexString(hash.GetHashAndReset()).ToLowerInvariant()}\"\n\n"), new UTF8Encoding(false));
        File.Move(path + ".new", path, overwrite: true);
    }

    /// <summary>Makes the package from the player's disc. Reads both whole, so it takes a moment.</summary>
    /// <param name="whole">As for <see cref="Made"/>.</param>
    public void Make(Entry entry, DiscImage disc, string game, string discSha256, string? whole, IProgress<double>? progress, CancellationToken cancel)
    {
        if (!Made(game, entry.Id) || Outdated(game, entry)) Make(entry, disc, game, discSha256, progress, cancel);
        if (!Made(game, entry.Id, whole)) NameDisc(Manifest(game, entry.Id), whole!, cancel);
    }

    private void Make(Entry entry, DiscImage disc, string game, string discSha256, IProgress<double>? progress, CancellationToken cancel)
    {
        var work = Path.Combine(game, "mods", "making");
        if (Directory.Exists(work)) Directory.Delete(work, recursive: true);
        Directory.CreateDirectory(work);
        try
        {
            var track = disc.DataTrack ?? throw new InvalidDataException("Your disc has no data track.");
            using var own = new DiscFiles(track.FilePath);
            using var changed = Changed(entry, disc, own, Path.Combine(work, "disc.tmp"), Part(progress, 0, 0.6), cancel);
            var package = Path.Combine(work, "package");
            DiscChanges.Write(own, changed, package, entry.Id, entry.Name, entry.Author, $"{entry.Kind} {entry.Own}".TrimEnd(), discSha256, Part(progress, 0.6, 1), cancel);
            var place = PackageFolder(game, entry.Id);
            Directory.CreateDirectory(Path.GetDirectoryName(place)!);
            if (Directory.Exists(place)) Directory.Delete(place, recursive: true);
            MoveFolder(package, place);
        }
        finally { try { Directory.Delete(work, recursive: true); } catch (Exception error) when (error is IOException or UnauthorizedAccessException) { } }
    }

    /// <summary>Windows does not move a folder while a virus scanner looks through its new files.</summary>
    internal static void MoveFolder(string from, string to)
    {
        for (var left = 30; ; left--)
            try { Directory.Move(from, to); return; }
            catch (Exception error) when (left > 0 && error is IOException or UnauthorizedAccessException) { Thread.Sleep(200); }
    }

    private IDiscBytes Changed(Entry entry, DiscImage disc, IDiscBytes own, string temporary, IProgress<double>? progress, CancellationToken cancel)
    {
        if (entry.Disc is { } patched) return File.Exists(patched) ? new DiscFiles(patched) : throw new InvalidDataException($"The changed disc is no longer there: {patched}");
        var patch = File.ReadAllBytes(PatchFileOf(entry.Id));
        try { return PatchFile.Apply(patch, own, temporary, progress, cancel); }
        catch (InvalidDataException) when (disc.Tracks.Select(track => track.FilePath).Distinct().ToArray() is { Length: > 1 } files)
        {
            // Some patches are made for a copy with all tracks in one file.
            var all = new DiscFiles(files);
            try { return new Both(PatchFile.Apply(patch, all, temporary, progress, cancel), all); }
            catch { all.Dispose(); throw; }
        }
    }

    private sealed class Both(IDiscBytes top, IDiscBytes under) : IDiscBytes
    {
        public long Length => top.Length;
        public void Read(long at, Span<byte> into) => top.Read(at, into);
        public void Dispose() { top.Dispose(); under.Dispose(); }
    }

    private static IProgress<double>? Part(IProgress<double>? to, double from, double end) => to is null ? null : new Scaled(to, from, end);
    private sealed class Scaled(IProgress<double> to, double from, double end) : IProgress<double> { public void Report(double part) => to.Report(from + (end - from) * part); }

    /// <summary>mods/state.toml with exactly this hack on, or none. Everything about other packages stays as it is.</summary>
    public static byte[] Selected(byte[]? state, string? id)
    {
        var lines = (state is null ? "" : new UTF8Encoding(false).GetString(state).TrimStart('\uFEFF')).Replace("\r\n", "\n").Split('\n').ToList();
        var output = new List<string>();
        for (var i = 0; i < lines.Count;)
        {
            var end = i + 1;
            var main = lines[i].Trim().StartsWith("[[", StringComparison.Ordinal);
            // A [feature.values] table belongs to the [[feature]] above it.
            while (end < lines.Count && !(main ? lines[end].Trim().StartsWith("[[", StringComparison.Ordinal) || lines[end].Trim() is ['[', .. var rest] && !rest.StartsWith("feature.", StringComparison.Ordinal) && !rest.StartsWith("package.", StringComparison.Ordinal) : lines[end].TrimStart().StartsWith('['))) end++;
            if (!main || !lines.Skip(i).Take(end - i).Any(line => line.Replace(" ", "") is var bare && (bare.StartsWith("package_id=\"hack.", StringComparison.Ordinal) || bare.StartsWith("id=\"hack.", StringComparison.Ordinal))))
                output.AddRange(lines.Skip(i).Take(end - i));
            i = end;
        }
        var text = string.Join('\n', output).TrimEnd();
        if (text.Length == 0) text = "format_version = 2";
        if (id is not null) text += $"\n\n[[package]]\nid = \"{id}\"\nversion = \"{DiscChanges.PackageVersion}\"\n\n[[feature]]\npackage_id = \"{id}\"\nid = \"{DiscChanges.Feature}\"\nenabled = true";
        return new UTF8Encoding(false).GetBytes(text + "\n");
    }
}
