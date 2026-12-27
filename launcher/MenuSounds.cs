using System.Security.Cryptography;
using Companion.Launcher.Core;

/// <summary>
/// The launcher's cursor, confirm, back, page and "not now" sounds: the ones of the game's menu, read from the player's disc and written as WAV
/// files in the launcher's data folder. Nothing of the game's sound ships with the launcher; without a disc that can be
/// read (or with a .chd) the launcher library's own sounds play.
/// </summary>
internal static class MenuSounds
{
    /// <summary>Where the pieces are on the disc, in bytes of its data, and how many blocks of 28 samples each has.</summary>
    private static readonly (long At, int Blocks)[] Pieces = { (74992, 150), (89360, 385), (59392, 180), (77408, 208), (62288, 275) };
    private const string PiecesHash = "416fe4ebaadd78fdc8f5ad8536bb7687dcad0568a51cf2956db9eb5d181114f3";

    /// <summary>As the menu plays them: the speed (0x1000 is as recorded) and how loud. The last two are the step to the other column and the buzz for what cannot be chosen.</summary>
    private static readonly (string Name, int Speed, int Volume)[] Sounds =
        { ("move.wav", 0x1000, 0x6BE), ("accept.wav", 0x0800, 0x13D6), ("back.wav", 0x1000, 0x6BE), ("page.wav", 0x1000, 0x6BE), ("error.wav", 0x1000, 0xA50) };

    public static UiSoundFiles? Ensure(string dataRoot, string? disc)
    {
        var folder = Path.Combine(dataRoot, GameAdapter.GameId, "sfx");
        string At(int i) => Path.Combine(folder, Sounds[i].Name);
        var files = new UiSoundFiles { Move = At(0), Accept = At(1), Back = At(2), Page = At(3), Error = At(4) };
        try
        {
            if (Enumerable.Range(0, Sounds.Length).All(i => File.Exists(At(i)))) return files;
            if (string.IsNullOrEmpty(disc) || !Path.IsPathFullyQualified(disc) || !File.Exists(disc)) return null;
            if (DiscImage.Open(disc) is not { Chd: null, DataTrack: { } track }) return null;
            if (Read(track) is not { } pieces) return null;
            Directory.CreateDirectory(folder);
            for (var i = 0; i < Sounds.Length; i++) File.WriteAllBytes(At(i), Wave(Play(pieces[i], Sounds[i].Speed, Sounds[i].Volume)));
            return files;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidDataException or ArgumentException) { return null; }
    }

    private static short[][]? Read(DiscTrack track)
    {
        using var file = File.OpenRead(track.FilePath);
        using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        var all = new List<short[]>();
        foreach (var (at, blocks) in Pieces)
        {
            if (track.Length < (at / 2048 + 8) * 2352) return null;
            var data = new byte[blocks * 16];
            for (var done = 0; done < data.Length;)
            {
                var from = at + done;
                var take = (int)Math.Min(data.Length - done, 2048 - from % 2048);
                file.Position = track.Offset + from / 2048 * 2352 + 24 + from % 2048;
                file.ReadExactly(data, done, take);
                done += take;
            }
            hash.AppendData(data);
            all.Add(Decode(data));
        }
        return Convert.ToHexString(hash.GetHashAndReset()).Equals(PiecesHash, StringComparison.OrdinalIgnoreCase) ? all.ToArray() : null;
    }

    /// <summary>The PlayStation's sound format: 28 samples in 16 bytes, each a small step from what the two before it predict.</summary>
    internal static short[] Decode(byte[] data)
    {
        int[] first = { 0, 60, 115, 98, 122 }, second = { 0, 0, -52, -55, -60 };
        var samples = new short[data.Length / 16 * 28];
        int one = 0, two = 0, n = 0;
        for (var block = 0; block + 16 <= data.Length; block += 16)
        {
            int shift = data[block] & 15, filter = Math.Min(data[block] >> 4, 4);
            for (var i = 0; i < 28; i++)
            {
                var nibble = data[block + 2 + i / 2] >> (i & 1) * 4 & 15;
                var value = ((short)(nibble << 12) >> shift) + (one * first[filter] + two * second[filter] + 32 >> 6);
                (two, one) = (one, Math.Clamp(value, short.MinValue, short.MaxValue));
                samples[n++] = (short)one;
            }
        }
        return samples;
    }

    private static short[] Play(short[] piece, int speed, int volume)
    {
        var played = new short[(int)((long)piece.Length * 0x1000 / speed)];
        for (var i = 0; i < played.Length; i++)
        {
            var at = i * (double)speed / 0x1000;
            var (n, part) = ((int)at, at - Math.Floor(at));
            var sample = n + 1 < piece.Length ? piece[n] * (1 - part) + piece[n + 1] * part : piece[n];
            played[i] = (short)(sample * volume / 0x1600);          // the loudest of them just stays below full
        }
        return played;
    }

    private static byte[] Wave(short[] samples)
    {
        using var stream = new MemoryStream();
        using var writer = new BinaryWriter(stream);
        writer.Write("RIFF"u8); writer.Write(36 + samples.Length * 2); writer.Write("WAVEfmt "u8); writer.Write(16);
        writer.Write((short)1); writer.Write((short)1); writer.Write(44100); writer.Write(88200); writer.Write((short)2); writer.Write((short)16);
        writer.Write("data"u8); writer.Write(samples.Length * 2);
        foreach (var sample in samples) writer.Write(sample);
        writer.Flush();
        return stream.ToArray();
    }
}
