using System.Text.Json;
using Companion.Launcher.Core;
using static Companion.Launcher.Core.UiText;

/// <summary>The "Hacks &amp; languages" page: which version of the game to play, and adding one.</summary>
public sealed partial class GameAdapter
{
    public const string PlayId = "hack.play", AddId = "hack.file", Unchanged = "original";
    private const string HackPage = "Hacks & languages";

    private readonly Hacks hacks;
    private readonly Dictionary<string, string> hackProblems = new(StringComparer.Ordinal);
    private GameOptions.LiveChoices PlayChoices => (GameOptions.LiveChoices)Definition.Options.First(option => option.Id == PlayId).Choices!;

    private static IEnumerable<OptionDefinition> HackRows(Hacks hacks)
    {
        var choices = new GameOptions.LiveChoices(new[] { new ChoiceItem(Unchanged, "The original game") });
        foreach (var entry in hacks.All) choices.Add(entry.Id, entry.Name);
        yield return new(PlayId, HackPage, "Play", OptionKind.Choice, OptionValue.From(Unchanged), "Each one has its own saves. Your disc is never changed.", Choices: choices);
        yield return OptionDefinition.FilePath(AddId, HackPage, "Add a hack or translation", "",
            PathPicker.File("Patches and patched discs", "xdelta", "ppf", "zip", "7z", "xdelta3", "vcdiff", "cue", "bin"),
            "Your download: .xdelta, .ppf, .zip or .7z, or a disc you patched.");
    }

    private Hacks.Entry? Playing(IReadOnlyDictionary<string, JsonElement> values) => Text(values, PlayId) is { } id && id != Unchanged && CountryOf(values).American ? hacks.Find(id) : null;

    /// <summary>Takes in the file on the Add row, and returns the values with it chosen and the row empty again.</summary>
    private IReadOnlyDictionary<string, JsonElement> TakeIn(IReadOnlyDictionary<string, JsonElement> values)
    {
        if (Text(values, AddId) is not { Length: > 0 } path) return values;
        IReadOnlyList<Hacks.Entry> added;
        try { added = hacks.Add(path); }
        catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException) { throw new SettingsValidationException(new[] { error.Message }); }
        foreach (var entry in added) { PlayChoices.Add(entry.Id, entry.Name); hackProblems.Remove(entry.Id); }
        return new Dictionary<string, JsonElement>(values, StringComparer.Ordinal) { [AddId] = OptionValue.From(""), [PlayId] = OptionValue.From(added[0].Id) };
    }

    /// <summary>mods/state.toml with this hack switched on, or none; null when it already says so.</summary>
    private static FileEdit? SelectionEdit(string folder, string? id)
    {
        var path = Path.Combine(folder, "mods", "state.toml");
        var (bytes, revision) = new NativeFileStore(path).Read();
        if (id is null && (bytes is null || bytes.AsSpan().IndexOf("\"hack."u8) < 0)) return null;
        var updated = Hacks.Selected(bytes, id);
        if (bytes is not null && bytes.AsSpan().SequenceEqual(updated)) return null;
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        return new(path, bytes, revision, updated);
    }

    private string? PendingHack(IReadOnlyDictionary<string, JsonElement> values, DiscCheck.Verdict verdict) =>
        Playing(values) is { } entry && verdict.Kind == DiscCheck.Kind.Right && Text(values, FolderId) is { } folder && HoldsGame(folder) && (!Hacks.Made(folder, entry.Id, disc.Whole(verdict.Mount!)) || hacks.Outdated(folder, entry))
            ? $"hack|{entry.Id}|{folder}|{verdict.Mount}" : null;

    private void MakeHack(IReadOnlyDictionary<string, JsonElement> values, DiscCheck.Verdict verdict, IProgress<OperationProgress>? progress, CancellationToken cancel)
    {
        if (PendingHack(values, verdict) is null) return;
        var entry = Playing(values)!;
        try
        {
            hacks.Make(entry, DiscImage.Open(verdict.Mount!), Text(values, FolderId)!, disc.Sha256, disc.Whole(verdict.Mount!), progress is null ? null : new Forward(progress, TrF($"Preparing {entry.Name}…")), cancel);
            hackProblems.Remove(entry.Id);
        }
        catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException) { hackProblems[entry.Id] = error.Message; throw; }
    }

    /// <summary>Why the chosen hack cannot be played yet, or null.</summary>
    private string? HackNotReady(IReadOnlyDictionary<string, JsonElement> values, DiscCheck.Verdict verdict)
    {
        if (Playing(values) is not { } entry || Hacks.Made(Text(values, FolderId)!, entry.Id, verdict.Playable ? disc.Whole(verdict.Mount!) : null) && !hacks.Outdated(Text(values, FolderId)!, entry)) return null;
        if (verdict.Kind == DiscCheck.Kind.LeftToGame) return TrF($"{entry.Name} needs your disc as a .cue with its .bin files. The launcher cannot look inside a CHD.");
        return hackProblems.TryGetValue(entry.Id, out var problem) ? TrF($"{entry.Name} cannot be used. {GameText(problem)}") : TrF($"{entry.Name} is being prepared from your disc. This is only needed once.");
    }

    private async Task<LauncherToolResult> CopyDisc(LauncherToolContext context)
    {
        var verdict = disc.Look(Text(context.Values, DiscId));
        if (verdict.Kind != DiscCheck.Kind.Right) return LauncherToolResult.Failure(verdict.Kind == DiscCheck.Kind.LeftToGame ? "This needs your disc as a .cue with its .bin files. The launcher cannot look inside a CHD." : "Choose your disc on the page Disc first.");
        var files = DiscImage.Open(verdict.Mount!).Tracks.Select(track => track.FilePath).Distinct().ToArray();
        var size = files.Sum(file => new FileInfo(file).Length);
        if (await FileQuestions.Save(context.Owner, "Save a copy of your disc", "Discs in one file", "bin", "Breath of Fire IV copy.bin") is not { } target) return LauncherToolResult.Success("Nothing was saved.");
        if (files.Any(file => SamePath(file, target))) return LauncherToolResult.Failure("That is your own disc. Choose another name.");
        if (HostPlatform.FreeRoom(Path.GetDirectoryName(Path.GetFullPath(target))!) < size) return LauncherToolResult.Failure(TrF($"There is not enough room there: the copy takes {size / 1000000} MB."));
        await using (var copy = File.Create(target))
            foreach (var file in files)
            {
                await using var part = File.OpenRead(file);
                await part.CopyToAsync(copy, 1 << 20, context.CancellationToken);
            }
        return LauncherToolResult.Success(TrF($"Saved: {target}. Your own disc is as it was."));
    }

    /// <summary>What does not go with the hack being played is greyed out where it stands, and listed under Play.</summary>
    private void CheckHackOptions(OptionAvailability answer, IReadOnlyDictionary<string, JsonElement> values)
    {
        if (Playing(values) is not { } entry) return;
        var own = (entry.Own ?? "").Split(' ', StringSplitOptions.RemoveEmptyEntries);
        var off = new List<string>();
        var rows = new HashSet<string>(StringComparer.Ordinal);
        foreach (var option in options.All)
        {
            var reason = own.Contains(option.Id) ? TrF($"{entry.Name} brings this itself.")
                : option.Clash == "any" || (option.Clash == "translation" && entry.Kind != "hack") || (option.Clash == "hack" && entry.Kind == "hack") ? TrF($"Only for the original English game. You are playing {entry.Name}.") : null;
            if (reason is null) continue;
            answer.Disable(option.Id, reason);
            // The randomizer's own choices go with it: one word for all of them.
            if (rows.Add(option.Id) && !option.When.Keys.Any(rows.Contains)) off.Add(GameText(option.Row.Label));
        }
        answer.Note(PlayId, string.Join(' ', new[] { entry.Author.Length > 0 ? TrF($"By {entry.Author}.") : "", GameText(entry.Note), off.Count == 0 ? Tr("Goes with every option.") : TrF($"Off while you play it: {string.Join(", ", off)}."), GameText(hackProblems.GetValueOrDefault(entry.Id, "")) }.Where(part => part.Length > 0)));
    }

    private IEnumerable<LauncherTool> HackTools()
    {
        yield return new("disc.copy", "Copy your disc for a patch program", "Some translations, the Spanish one among them, come with a program of their own that changes a disc in one file. This makes such a copy. Use the program on it, then add the copy on the page Hacks & languages.",
            context => CopyDisc(context));
        if (hacks.All.Count == 0) yield break;
        yield return new("hack.remove", "Remove the hack or translation you chose", "Takes it out of the list and deletes what the launcher made for it. Its saves stay.", context =>
        {
            var values = ReadSettings(context.Profile);
            if (Playing(values.Values) is not { } entry) return Task.FromResult(LauncherToolResult.Failure("Choose it under Play on the Hacks & languages page first."));
            var folder = CurrentFolder(context.Profile);
            RequireWritable(folder, "removing it");
            var next = new Dictionary<string, JsonElement>(values.Values, StringComparer.Ordinal) { [PlayId] = OptionValue.From(Unchanged) };
            ApplySettings(context.Profile, next, values.Revision);
            if (Path.GetDirectoryName(Hacks.PackageFolder(folder, entry.Id)) is { } package && Directory.Exists(package)) Directory.Delete(package, recursive: true);
            hacks.Remove(entry.Id);
            PlayChoices.Remove(entry.Id);
            return Task.FromResult(LauncherToolResult.Success(TrF($"{entry.Name} is removed. The original game is chosen again.")));
        });
    }
}
