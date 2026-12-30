using System.Text.Json;
using Companion.Launcher.Core;
using Companion.Launcher.RetroAchievements;
using static Companion.Launcher.Core.UiText;

/// <summary>The RetroAchievements page: signing in, and what is unlocked. The game reads the token this leaves beside it.</summary>
public sealed partial class GameAdapter : IRetroAchievementsGame
{
    /// <summary>Breath of Fire IV on RetroAchievements, and the disc as the site knows it (src/bof4_achievements.cpp has the same).</summary>
    private const int SetId = 11292;
    private const string SetHash = "118dc6b29c2fc5644f0bcee40c39a382", TokenFile = "retroachievements.token", AchievementsId = "retroachievements.enabled";

    public string RaClientName => "BreathOfFire4Companion";

    public IRaCredentialStore CredentialStore(ProfileDescriptor profile)
    {
        var folder = CurrentFolder(profile);
        return new TokenFileStore(Path.Combine(Usable(folder) ? folder : AppContext.BaseDirectory, TokenFile));
    }

    public RaGameReference? GameFor(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values) =>
        CountryOf(values).American && Playing(values) is null && !Shuffled(values) && !InRoom(values) ? new("Breath of Fire IV", SetId, SetHash) : null;

    public string? BlockedReason(ProfileDescriptor profile, IReadOnlyDictionary<string, JsonElement> values) =>
        !CountryOf(values).American ? "Achievements are only for the American game." : Playing(values) is { } entry ? TrF($"Achievements are only for the original English game. You are playing {entry.Name}.")
            : Shuffled(values) ? "Achievements are off with the randomizer. Turn it off on its page to earn them."
            : InRoom(values) ? "Achievements are off in an Archipelago room. Turn Archipelago off on its page to earn them." : null;

    private static bool Shuffled(IReadOnlyDictionary<string, JsonElement> values) =>
        values.TryGetValue("randomizer.enabled", out var on) && GameOptions.TextOf(on) == "true";

    /// <summary>Nothing unlocks while one of these is on, as in src/bof4_achievements.cpp. The sign-in stays usable: they can be changed in the game.</summary>
    private static bool Cheating(IReadOnlyDictionary<string, JsonElement> values) =>
        new[] { ("cheats.health", "original"), ("cheats.ap", "original"), ("cheats.enemies", "original"), ("cheats.points", "original"), ("cheats.stats", "false"), ("cheats.give", "false") }
            .Any(row => values.TryGetValue(row.Item1, out var value) && GameOptions.TextOf(value) != row.Item2)
        || values.TryGetValue("game.minigames", out var games) && GameOptions.TextOf(games) == "auto";
}
