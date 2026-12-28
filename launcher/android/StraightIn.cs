using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.VisualTree;
using Companion.Launcher.Avalonia;
using Button = Avalonia.Controls.Button;

/// <summary>The option "Straight into the game": presses Play as soon as it can be pressed, so everything Play checks is still checked.</summary>
internal static class StraightIn
{
    public const string Option = "phone.start";

    /// <summary>true when there is nothing left to do: Play was pressed, or the player does not want it. false: not yet, ask again soon.</summary>
    public static bool Press(CompanionView view)
    {
        if (!view.Controller.Snapshot.Values.TryGetValue(Option, out var wish) || GameOptions.TextOf(wish) != "true") return true;
        if (view.GetVisualDescendants().OfType<Button>().FirstOrDefault(button => button.Name == "play") is not { IsEffectivelyEnabled: true, IsEffectivelyVisible: true } play) return false;
        play.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        return true;
    }
}
