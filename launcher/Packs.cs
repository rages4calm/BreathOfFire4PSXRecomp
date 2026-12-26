using System.IO.Compression;
using Companion.Launcher.Core;

/// <summary>
/// Music packs: folders inside "music" in the game folder. This finds the ones that are there and unpacks a downloaded one
/// into the right place. Only sound files and texts are taken out of an archive.
/// </summary>
public static class Packs
{
    public const string Music = "music";
    private static readonly string[] SoundFiles = { ".flac", ".mp3", ".ogg", ".wav", ".pcm" }, Texts = { ".txt", ".md", ".json", ".ini" };
    private const long Most = 8L << 30, MostFor7z = 1L << 30;

    public static IReadOnlyList<string> In(string folder, string kind)
    {
        var parent = Path.Combine(folder, kind);
        if (!Path.IsPathFullyQualified(parent) || !Directory.Exists(parent)) return Array.Empty<string>();
        try { return new DirectoryInfo(parent).EnumerateDirectories().Select(item => item.Name).Where(name => name[0] != '.').Order(StringComparer.Ordinal).ToArray(); }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return Array.Empty<string>(); }
    }

    private sealed record Item(string Name, long Size, Func<Stream> Open);

    /// <summary>Unpacks a pack and returns the name of its folder.</summary>
    public static string Add(string folder, string path)
    {
        if (!File.Exists(path)) throw new InvalidDataException("This file is not there any more.");
        using var file = File.OpenRead(path);
        var start = new byte[8];
        _ = file.ReadAtLeast(start, start.Length, throwOnEndOfStream: false);
        file.Position = 0;
        if (start.AsSpan().StartsWith("PK\x3\x4"u8))
        {
            using var zip = new ZipArchive(file);
            return Unpack(folder, path, zip.Entries.Where(entry => entry.Length > 0).Select(entry => new Item(entry.FullName, entry.Length, entry.Open)).ToArray());
        }
        if (SevenZip.Is(start))
        {
            if (file.Length > MostFor7z) throw new InvalidDataException("This .7z is too large for the launcher. Unpack it yourself, and put the folder into \"music\" in the game folder.");
            var data = new byte[file.Length];
            file.ReadExactly(data);
            return Unpack(folder, path, SevenZip.Read(data).Select(entry => new Item(entry.Name, entry.Data.LongLength, () => new MemoryStream(entry.Data, writable: false))).ToArray());
        }
        if (start.AsSpan().StartsWith("Rar!"u8)) throw new InvalidDataException("The launcher cannot open a .rar. Unpack it yourself, and put the folder into \"music\" in the game folder.");
        throw new InvalidDataException("This is not a pack the launcher knows. It takes a .zip or .7z with music inside.");
    }

    private static string Unpack(string folder, string archive, IReadOnlyList<Item> items)
    {
        static string Ending(string name) => Path.GetExtension(name).ToLowerInvariant();
        var all = items.Select(item => (Item: item, Parts: item.Name.Replace('\\', '/').Split('/', StringSplitOptions.RemoveEmptyEntries)))
            .Where(item => item.Parts.Length > 0 && item.Parts[0] != "__MACOSX" && !item.Parts[^1].StartsWith("._", StringComparison.Ordinal)).ToArray();
        var sounds = all.Where(item => SoundFiles.Contains(Ending(item.Parts[^1]))).ToArray();
        if (sounds.Length == 0) throw new InvalidDataException("There is no music in this file.");
        if (sounds.Sum(item => item.Item.Size) > Most) throw new InvalidDataException("This pack is too large.");

        // The folders that hold everything are left away; the last of them names the pack.
        var shared = sounds[0].Parts[..^1];
        foreach (var item in sounds) shared = shared.Zip(item.Parts[..^1]).TakeWhile(pair => pair.First == pair.Second).Select(pair => pair.First).ToArray();
        var name = Clean(shared.LastOrDefault() ?? Path.GetFileNameWithoutExtension(archive));
        var parent = Directory.CreateDirectory(Path.Combine(folder, Music)).FullName;
        var target = Path.Combine(parent, name);
        for (var n = 2; Directory.Exists(target); n++) target = Path.Combine(parent, $"{name} ({n})");

        var fresh = Path.Combine(parent, ".new-" + Guid.NewGuid().ToString("N"));
        try
        {
            foreach (var (item, parts) in sounds.Concat(all.Where(item => Texts.Contains(Ending(item.Parts[^1])))))
            {
                if (parts.Length <= shared.Length || !parts[..shared.Length].SequenceEqual(shared)) continue;
                var inside = parts[shared.Length..];
                if (inside.Any(part => part is "." or ".." || part.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 || part.Contains(':'))) throw new InvalidDataException("This file holds names the launcher does not trust.");
                var to = Path.Combine(inside.Prepend(fresh).ToArray());
                Directory.CreateDirectory(Path.GetDirectoryName(to)!);
                using var from = item.Open();
                using var stream = File.Create(to);
                Copy(from, stream, item.Size);
            }
            Hacks.MoveFolder(fresh, target);
        }
        catch { if (Directory.Exists(fresh)) Directory.Delete(fresh, recursive: true); throw; }
        return Path.GetFileName(target);
    }

    /// <summary>No more than the archive said: a small file that unpacks without end is stopped.</summary>
    private static void Copy(Stream from, Stream to, long size)
    {
        var part = new byte[81920];
        for (long done = 0; ;)
        {
            var n = from.Read(part);
            if (n == 0) return;
            if ((done += n) > size) throw new InvalidDataException("This file is damaged.");
            to.Write(part, 0, n);
        }
    }

    private static string Clean(string name)
    {
        name = string.Concat(name.Select(c => Path.GetInvalidFileNameChars().Contains(c) || "<>:\"/\\|?*;#=".Contains(c) ? ' ' : c)).Trim(' ', '.');
        name = name.Length > 60 ? name[..60].Trim(' ', '.') : name;
        return name.Length == 0 || name == "off" ? "Pack" : name;
    }
}
