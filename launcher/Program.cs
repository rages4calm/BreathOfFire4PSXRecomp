using Companion.Launcher.Core;
using Companion.Launcher.Windows;

internal static class Program
{
    /// <summary>--game FOLDER opens on another copy of the game; otherwise the folder this launcher sits in (or the saved one).</summary>
    [STAThread]
    private static int Main(string[] args)
    {
        string? game = null;
        var rest = new List<string>();
        for (var i = 0; i < args.Length; i++)
            if (args[i] == "--game" && i + 1 < args.Length) game = args[++i];
            else if (args[i] == "--disc" && i + 1 < args.Length) RecompLauncherHome.Disc = args[++i];     // the one chosen in RecompLauncher
            else rest.Add(args[i]);
        // RecompLauncher's Big Picture mode would skip this window. It is what RecompLauncher is to open, there too.
        if (RecompLauncherEnvironment.IsActive() && !rest.Contains(DirectPlay.Flag)) rest.Add("--launcher");
        FileWindows.Use();
        return CompanionApplication.Run(new GameAdapter(gameFolder: game), rest.ToArray());
    }
}
