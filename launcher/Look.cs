using Companion.Launcher.Core;

/// <summary>
/// The launcher's own look, after the letters of the game's title: dark lacquer, vermilion for what can be pressed and for the page
/// that is open, old gold for the headings. Nothing here comes from the game's disc.
/// </summary>
public static class Look
{
    public static readonly LauncherTheme Colours = new("#1B1110", "#2B1C19", "#EE6A4C", "#F4ECDD", "#BCAA98")
    {
        Kicker = "PlayStation · Recompiled",
        TitleColor = "#E8BC5A",
        RuleColor = "#D8412A",
    };

    public static LauncherTheme Theme => Colours with { DisplayFont = DisplayFont() };

    /// <summary>Palatino Bold, which comes with Windows; without it headings use the normal typeface.</summary>
    private static string? DisplayFont()
    {
        var path = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Fonts), "palab.ttf");
        return File.Exists(path) ? path : null;
    }
}
