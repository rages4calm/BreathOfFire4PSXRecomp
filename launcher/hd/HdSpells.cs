using System.Text.RegularExpressions;

/// <summary>Spells, breaths and skills: what they show of water, fire and rock, and the skins of what they call up.</summary>
internal static partial class HdSource
{
    private const string Spells = "Effects of ", Magic = "BIN/BMAGIC/";

    private static IEnumerable<string> SpellUnits(HdDisc disc) => disc.Names.Where(name => Regex.IsMatch(name, "^" + Magic + @"[A-Z0-9_]+\.EMI$")).OrderBy(name => name, StringComparer.Ordinal).Select(name => Spells + name);

    /// <summary>
    /// Which of a spell's colours its pictures of 16 colours are drawn in, seen by casting them: the file, then for each such picture (counted
    /// among all of the file) its colours, 16 to a row, 32 rows. Without this, most of what is made would never be shown.
    /// </summary>
    private const string Seen =
        "MAG061_0 0:336; MAG067_0 1:48 2:48; MAG068_0 0:344,345; MAG070_0 2:352; MAG070_1 1:416; MAG071_0 3:80; MAG072_0 2:68 3:64 4:80,83; MAG073_0 1:416; MAGIC017 0:400 1:401; MAGIC018 0:400 2:402 3:402; " +
        "MAGIC019 0:402 1:401 2:402 3:403; MAGIC026 0:400,401,402,403,404,405 1:416; MAGIC027 0:400; MAGIC028 0:400 2:402; MAGIC057 0:400,401,402,403,404,405,406,407; MAGIC061 0:368; MAGIC064 0:336; " +
        "MAGIC067 0:400,401,402 1:416 2:419; MAGIC068 0:400,401,402; MAGIC069 0:400,401,402,403,404 1:417 2:424,425; MAGIC070 0:400,401,402; MAGIC071 0:400,401,402,403,404,405,406 1:336; " +
        "MAGIC072 0:400,401,402,403,404,405,406 1:416; MAGIC073 0:400,401,402,403,404; MAGIC078 0:400; MAGIC079 1:417; MAGIC087 0:400 1:401; MAGIC088 0:401,404; MAGIC089 0:400; MAGIC092 0:401; MAGIC111 0:400; " +
        "MAGIC114 0:400; MAGIC129 0:402; MAGIC141 0:400; MAGIC144 1:416; MAGIC146 0:417 1:400; MAGIC149 0:400 1:401; MAGIC151 0:400 1:401; MAGIC197 0:400 2:400; MAGIC202 0:400,401,402,403,404,405; " +
        "MAGIC206 0:400; MAGIC226 0:416; MAGIC233 0:403; MAGIC234 0:400,401,402; MAGIC235 0:400; MDEMO060 0:400,401,402,403,404,405,406 1:416,418 2:416; MDEMO061 0:400,401,402,403,404,405,406; " +
        "MDEMO062 0:400,401,402,403,404,405,406; MDEMO063 0:400,401,402,403,404,405,406; MDEMO064 0:400,401,402; MDEMO065 0:400,401,402,403,404,405,406; MDEMO066 0:400,401,402,403,404; " +
        "MDEMO075 0:400,401,402,403; ";

    private static readonly Dictionary<(string File, int Picture), int[]> SeenColours = Seen.Split("; ", StringSplitOptions.RemoveEmptyEntries).Select(row => row.Split(' '))
        .SelectMany(row => row.Skip(1).Select(each => each.Split(':')).Select(each => (Key: ($"{Magic}{row[0]}.EMI", int.Parse(each[0])), Colours: each[1].Split(',').Select(int.Parse).ToArray()))).ToDictionary(each => each.Key, each => each.Colours);

    /// <summary>The colours as they are, and as some spells change them first: marked as see-through, with or without the empty one.</summary>
    private static (ushort[][] Beside, ushort[][] Forms) Forms(ushort[] own)
    {
        ushort[] all = own.Select(c => (ushort)(c | 0x8000)).ToArray(), marked = own.Select(c => (ushort)(c > 0 ? c | 0x8000 : 0)).ToArray(), rest = (ushort[])marked.Clone();
        rest[0] = own[0];
        return (new[] { own }, new[] { marked, rest, all }.DistinctBy(colours => Xxh3.Name(Bytes(colours))).Where(colours => !colours.AsSpan().SequenceEqual(own)).ToArray());
    }

    /// <summary>
    /// A spell brings whole pictures and their colours. A picture 64 words wide has 16 colours, any other 256; two are the exception.
    /// Its colours are among those that stand right before or behind it in the file, pictures of the same row left out.
    /// </summary>
    private static HdPictures.Unit ReadSpell(HdDisc disc, string name, HdPictures pack)
    {
        var unit = new HdPictures.Unit(name, new(), new());
        var file = name[Spells.Length..];
        static bool IsColour(HdDisc.Part part) => part.Type == 0 && part.Address is >= 0x80036000 and < 0x8003e000;
        var parts = HdDisc.Parts(disc.Get(file)!).Where(part => part.Type == 3 || IsColour(part)).ToArray();
        for (int i = 0, number = -1; i < parts.Length; i++)
        {
            if (parts[i].Type != 3) continue;
            number++;
            int across = Math.Max(1, (int)(parts[i].Address >> 8 & 63)), count = parts[i].Data.Length / 2048, left = (int)(parts[i].Address >> 24 & 63) * 32, top = (int)(parts[i].Address >> 16 & 31) * 32;
            int wide = Math.Min(across * 32, 1024 - left), high = Math.Min((count + across - 1) / across * 32, 512 - top);
            if (count == 0 || wide <= 0 || high <= 0) continue;
            var few = across == 2 && !Regex.IsMatch(file, "MAGIC02[01]");
            var near = across == 1 ? parts.Where(IsColour)                  // small ones: with a picture that lies elsewhere
                : parts.Take(i).Reverse().SkipWhile(part => part.Type == 3).TakeWhile(IsColour).Concat(parts.Skip(i).SkipWhile(part => part.Type == 3).TakeWhile(IsColour));
            var known = few && SeenColours.TryGetValue((file, number), out var seen) ? seen : null;
            var colours = new List<ushort[]>();
            foreach (var part in known is null ? near : parts.Where(IsColour))
                for (int at = 0, size = few ? 32 : 512; at < part.Data.Length; at += size)
                {
                    if (known is not null && !known.Contains((int)((part.Address - 0x80036000) % 0x4000 + at) / 32)) continue;
                    var some = new ushort[size / 2];
                    Buffer.BlockCopy(part.Data, at, some, 0, Math.Min(size, part.Data.Length - at & ~1));
                    colours.Add(some);
                }
            Flat(new Area(new List<HdDisc.Part> { parts[i] }), new(file, left, top, wide, high, few, Array.Empty<int>()), colours.Select(Forms), unit, pack);
        }
        return unit;
    }
}
