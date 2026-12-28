using Companion.Launcher.Core;
using static Companion.Launcher.Core.UiText;

/// <summary>Picture page: makes the HD pictures and the new trees and plants from the player's own disc, and removes them again (hd/ does the work).</summary>
public sealed partial class GameAdapter
{
    internal const string HdId = "picture.hd", PlantsId = "picture.plants";
    /// <summary>What the whole game takes, with some to spare.</summary>
    private const long HdRoom = 9L << 30, PlantsRoom = 1L << 30;
    private const string Serial = "SLUS-01324";

    private IEnumerable<LauncherTool> HdTools()
    {
        var page = options.Find(HdId)!.Row.Section;
        yield return new("hd.make", "Make the HD pictures", "Reads your disc and enlarges its pictures on your graphics card. Do this once. It keeps the graphics card busy, for about 20 minutes on a fast one and longer on others, and takes about 8 GB. You can stop it and go on another time.", MakeHd, Section: page) { After = HdId };
        yield return new("hd.remove", "Delete the HD pictures", "Frees the room they take. You can make them again at any time.", context =>
        {
            var pictures = new HdPictures(CurrentFolder(context.Profile));
            if (!pictures.Exists) return Task.FromResult(LauncherToolResult.Failure("There are no HD pictures."));
            RequireWritable(CurrentFolder(context.Profile), "deleting the HD pictures");
            return Task.Run(() => { pictures.Delete(); return LauncherToolResult.Success("The HD pictures are deleted."); });
        }, Section: page) { After = HdId };
        yield return new("plants.make", "Make the new plants", "Reads your disc and paints its trees, bushes, grass and flowers anew. Do this once: it takes a minute or two on a PC, ten minutes or more on a phone, and about half a gigabyte. You can close the Companion and go on another time.", MakePlants, Section: page) { After = PlantsId };
        yield return new("plants.remove", "Delete the new plants", "Frees the room they take. You can make them again at any time.", context =>
        {
            var plants = new HdPlants(CurrentFolder(context.Profile));
            if (!plants.Exists) return Task.FromResult(LauncherToolResult.Failure("There are no new plants."));
            RequireWritable(CurrentFolder(context.Profile), "deleting the new plants");
            return Task.Run(() => { plants.Delete(); return LauncherToolResult.Success("The new plants are deleted."); });
        }, Section: page) { After = PlantsId };
    }

    private async Task<LauncherToolResult> MakeHd(LauncherToolContext context)
    {
        var folder = CurrentFolder(context.Profile);
        if (!HoldsGame(folder)) return LauncherToolResult.Failure("Set the Game folder on the Disc page first.");
        var pictures = new HdPictures(folder);
        if (!pictures.Available) return LauncherToolResult.Failure("The folder \"hd\" is missing from the game folder. Unpack the download again.");
        RequireWritable(folder, "making the HD pictures");
        var disc = this.disc.Look(Text(context.Values, DiscId));
        if (disc.Kind == DiscCheck.Kind.LeftToGame) return LauncherToolResult.Failure("The launcher cannot look inside a .chd. For the HD pictures, choose your disc as .cue with its .bin files on the Disc page.");
        if (disc.Kind != DiscCheck.Kind.Right || DiscImage.Open(disc.Mount!).DataTrack is not { } track) return LauncherToolResult.Failure(disc.Message);
        if (!pictures.Exists && HostPlatform.FreeRoom(folder) < HdRoom) return LauncherToolResult.Failure("There is not enough room on this drive. The HD pictures need about 9 GB while they are made.");
        await Task.Run(() => pictures.Make(track, Serial, context.Progress, context.CancellationToken));
        return LauncherToolResult.Success("The HD pictures are ready. Switch HD pictures on to see them.");
    }

    private async Task<LauncherToolResult> MakePlants(LauncherToolContext context)
    {
        var folder = CurrentFolder(context.Profile);
        if (!HoldsGame(folder)) return LauncherToolResult.Failure("Set the Game folder on the Disc page first.");
        var plants = new HdPlants(folder);
        RequireWritable(folder, "making the new plants");
        var disc = this.disc.Look(Text(context.Values, DiscId));
        if (disc.Kind == DiscCheck.Kind.LeftToGame) return LauncherToolResult.Failure("The launcher cannot look inside a .chd. For the new plants, choose your disc as .cue with its .bin files on the Disc page (on Android: the big .bin).");
        if (disc.Kind != DiscCheck.Kind.Right || DiscImage.Open(disc.Mount!).DataTrack is not { } track) return LauncherToolResult.Failure(disc.Message);
        if (!plants.Exists && HostPlatform.FreeRoom(folder) < PlantsRoom) return LauncherToolResult.Failure("There is not enough room on this drive. The new plants need about 1 GB while they are made.");
        await Task.Run(() => plants.Make(track, context.Progress, context.CancellationToken));
        return LauncherToolResult.Success("The new plants are ready. Switch New trees and plants on to see them.");
    }
}
