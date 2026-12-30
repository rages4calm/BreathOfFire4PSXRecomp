/// <summary>The games this port plays: one program each, made from the same source. All use the same folder and settings.</summary>
/// <param name="Id">As in options.json ("not_in") and the names of files and folders: game_japan.toml, saves/japan.</param>
/// <param name="Disc">The name a disc of it goes by.</param>
public sealed record Country(string Id, string Serial, string Disc, string Program)
{
    public static readonly Country America = new("usa", "SLUS-01324", "Breath of Fire IV (USA)", "BreathOfFire4PSXRecomp");
    public static readonly Country Japan = new("japan", "SLPS-02728", "Breath of Fire IV (Japan)", "BreathOfFire4Japan");
    public static readonly IReadOnlyList<Country> All = new[] { America, Japan };

    public bool American => this == America;
    /// <summary>The file with what the toolkit knows of this game.</summary>
    public string Toml => American ? "game.toml" : $"game_{Id}.toml";
    public string ExeName => OperatingSystem.IsWindows() ? Program + ".exe" : Program;
    /// <summary>What the Android app starts in place of a program.</summary>
    public string GameRoute => American ? HostPlatform.GameRoute : HostPlatform.GameRoute + "-" + Id;
    /// <summary>"/japan": where its saves are, below the ordinary folder.</summary>
    public string Saves => American ? "" : "/" + Id;

    public static string[] Tomls() => All.Select(country => GameOptions.Resource(country.Toml)).ToArray();
}
