/// <summary>Asks the player for a file. Each host sets its own system's window; null is no answer.</summary>
internal static class FileQuestions
{
    /// <summary>Owner, title, kind of file, extensions.</summary>
    public static Func<object?, string, string, IReadOnlyList<string>, Task<string?>> Open = (_, _, _, _) => Task.FromResult<string?>(null);
    /// <summary>Owner, title, kind of file, extension, suggested name.</summary>
    public static Func<object?, string, string, string, string, Task<string?>> Save = (_, _, _, _, _) => Task.FromResult<string?>(null);
    /// <summary>Owner, title.</summary>
    public static Func<object?, string, Task<string?>> Folder = (_, _) => Task.FromResult<string?>(null);
    /// <summary>Starts the Companion in this folder and closes this one.</summary>
    public static Action<string> StartAgain = _ => { };
}
