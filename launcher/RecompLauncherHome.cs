using Companion.Launcher.Core;

/// <summary>
/// A copy that RecompLauncher installed (recomplauncher.json: it opens this Companion). An update there replaces the program files,
/// so what belongs to the player (settings.toml, bof4.ini, saves, packs, hacks ...) is in the folder it names in RECOMPLAUNCHER_DATA,
/// where the game has kept it with --data-dir since 0.1.0. The "game folder" of this Companion is that folder then, and only what a
/// release ships (the game, game.toml, hd, archipelago, SDL) is read beside the Companion. In every other copy both are one folder
/// and nothing here does anything. No file is moved, copied or deleted here.
/// </summary>
public static class RecompLauncherHome
{
    /// <summary>The disc the player chose in RecompLauncher (--disc). Used while none is chosen here, and not saved.</summary>
    public static string? Disc { get; set; }
    /// <summary>The folder with the program files; the tests set it.</summary>
    internal static string Install { get; set; } = AppContext.BaseDirectory;
    /// <summary>Where the AppImage of 0.2.4 and older put a whole game with its saves, inside RecompLauncher's folder, when it was started without arguments.</summary>
    private const string OldImage = "breath-of-fire-4-recomp";

    private static (string Data, string Install, string? Folder)? found;

    /// <summary>The player's folder in a copy from RecompLauncher; null in every other one. Decided once: it must not change under a game that runs.</summary>
    public static string? Folder
    {
        get
        {
            if (HostPlatform.Mobile || RecompLauncherEnvironment.DataDirectory() is not { } data) return null;
            if (found is not { } known || known.Data != data || known.Install != Install) found = known = (data, Install, Choose(data, Install));
            return known.Folder;
        }
    }

    /// <summary>
    /// RecompLauncher's data folder, unless only another place has saves: the program's own folder (null: there this Companion had
    /// them already when a player chose it as the program to start), or the old AppImage's.
    /// </summary>
    internal static string? Choose(string data, string install)
    {
        if (HasSaves(data)) return data;
        if (HasSaves(install)) return null;
        return Path.Combine(data, OldImage) is var old && HasSaves(old) ? old : data;
    }

    /// <summary>A memory card with something on it, or a save state. The game makes empty cards and two small files when it first starts. What cannot be read counts, so that nobody is shown an empty game instead.</summary>
    internal static bool HasSaves(string folder)
    {
        try
        {
            var saves = Path.Combine(folder, "saves");
            return Directory.Exists(saves) && Directory.EnumerateFiles(saves, "*", SearchOption.AllDirectories).Any(file =>
                file.EndsWith(".pst", StringComparison.OrdinalIgnoreCase) || file.EndsWith(".mcd", StringComparison.OrdinalIgnoreCase) && PlayStationMemoryCard.ReadFile(file).Saves.Count > 0);
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidDataException) { return true; }
    }

    /// <summary>Where the files a release ships are, for the game folder <paramref name="folder"/>.</summary>
    public static string Shipped(string folder) => Folder is { } own && GameAdapter.SamePath(folder, own) ? Install : folder;
}
