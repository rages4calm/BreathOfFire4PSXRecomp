/// <summary>Menus, letters, faces, the title and the drawings: sheets that lie flat on the screen.</summary>
internal static partial class HdSource
{
    private const string Screens = "Screen ", System = "BIN/SYSTEM/", Battle = "BIN/BATTLE/", World = "BIN/WORLD/";

    /// <summary>
    /// A sheet: its file, where the game puts it (in words and rows), its size, and the rows of 16 colours it is drawn with. In a
    /// sheet of 256 colours each is the first row of 16; several of those with <c>Beside</c> belong to parts that lie side by side.
    /// The colours come from the file itself and from the others named.
    /// </summary>
    private sealed record ScreenSheet(string File, int X, int Y, int Wide, int High, bool Few, int[] Colours, bool Beside = false, params string[] Also);

    private static int[] Rows(int from, int count = 16) => Enumerable.Range(from, count).ToArray();
    /// <summary>A colour row by where it lies in picture memory: rows 240 to 255 belong to the place, 496 to 511 to who stands in it.</summary>
    private static int At(int row) => (row >= 496 ? row - 496 + 16 : row - 240) * 16;

    /// <summary>Files whose sheet of windows, icons and faces differs from the others'.</summary>
    private static readonly string[] Windows = { Battle + "BTLEND.EMI", Battle + "AB000_00.EMI", System + "CAMP.EMI", System + "MSHOP.EMI", System + "LOT_SHOP.EMI", System + "SGAMEN.EMI" };

    /// <summary>Menus have no colours of their own: those of the last fight or of the game's start stay.</summary>
    private static string[] ColoursOf(string file) => file.StartsWith(Battle, StringComparison.Ordinal) ? Array.Empty<string>() : new[] { Battle + "BTLEND.EMI", System + "COMMU09B.EMI" };

    private static readonly ScreenSheet[] Sheets = new ScreenSheet[]
    {
        new(Shared, 960, 0, 64, 256, true, Rows(At(240)), Also: World + "AREAE024.EMI"),                                                      // the letters
    }
    .Concat(Windows.SelectMany(file => new ScreenSheet[]
    {
        new(file, 832, 0, 64, 192, true, new[] { 0, 8, 9, 15 }.Select(row => At(241) + row).ToArray(), Also: ColoursOf(file)),
        new(file, 832, 0, 64, 160, true, Rows(At(241)), Also: ColoursOf(file)),
        new(file, 832, 128, 64, 96, true, Rows(At(511), 9), Also: ColoursOf(file)),                                                            // faces
        new(file, 832, 128, 64, 32, true, Rows(At(509), 4), Also: World + "AREAE005.EMI"),                                                     // on the way from place to place
        new(file, 832, 224, 64, 32, true, Rows(At(509), 4).Append(At(241) + 10).ToArray(), Also: World + "AREAE005.EMI"),
    }))
    .Concat(new ScreenSheet[]
    {
        new(Battle + "BTLEND2.EMI", 320, 0, 64, 256, false, new[] { At(254) }),                                                               // behind the menus
        new(Battle + "BTLLOSE.EMI", 832, 256, 128, 256, false, new[] { At(505) }),
        new(Battle + "MAGRET.EMI", 832, 256, 64, 256, true, Rows(At(504))),
        new(System + "DEMO.EMI", 640, 256, 192, 96, true, new[] { At(496) }),
        new(System + "DEMO2.EMI", 640, 256, 256, 256, false, new[] { At(496), At(497) }, Beside: true),
        new(System + "DEMO2.EMI", 896, 256, 128, 256, false, new[] { At(498), At(500) }),
        new(System + "DEMO2.EMI", 640, 0, 128, 256, false, new[] { At(499) }),
        new(World + "AREAE005.EMI", 640, 0, 128, 256, false, new[] { At(248) }),
        new(World + "AREAE005.EMI", 512, 0, 64, 256, true, Rows(At(508))),
        new(World + "AREAE005.EMI", 576, 0, 64, 256, true, Rows(At(507), 32)),
        new(World + "AREAE005.EMI", 768, 0, 64, 256, true, Rows(At(508))),
        new(World + "AREAE033.EMI", 704, 0, 128, 256, false, new[] { At(247) }),
        new(World + "AREAD075.EMI", 576, 0, 64, 256, true, Rows(At(504))),
        new(System + "COMMU03.EMI", 640, 0, 64, 256, true, Rows(At(506))),                                                                     // the village of the fairies
        new(System + "COMMU06.EMI", 640, 0, 128, 256, false, new[] { At(504) }),
        new(System + "COMMU06.EMI", 512, 0, 128, 256, false, new[] { At(505) }),
        new(System + "COMMU07.EMI", 640, 0, 128, 192, false, new[] { At(504) }),
        new(System + "COMMU07.EMI", 512, 0, 128, 256, false, new[] { At(505) }),
        new(System + "COMMU08.EMI", 512, 0, 64, 256, true, Rows(At(504))),
        new(System + "COMMU08.EMI", 576, 0, 64, 256, true, Rows(At(505))),
        new(System + "COMMU09A.EMI", 640, 0, 128, 256, false, new[] { At(504) }),
        new(System + "COMMU09A.EMI", 512, 0, 128, 256, false, new[] { At(505) }),
        new(System + "COMMU09B.EMI", 640, 0, 64, 256, true, Rows(At(506))),
        new(System + "COMMU09B.EMI", 704, 0, 64, 256, true, Rows(At(507))),
        new(System + "COMMU09C.EMI", 640, 0, 128, 256, false, new[] { At(504) }),
        new(System + "COMMU09C.EMI", 512, 0, 128, 256, false, new[] { At(505) }),
    })
    .Concat(new[] { (640, 256), (704, 256), (768, 256), (832, 256), (896, 256), (960, 256), (640, 0), (704, 0), (768, 0), (832, 0), (896, 0) }
        .Select(at => new ScreenSheet(World + "AREAD143.EMI", at.Item1, at.Item2, 64, 256, true, Rows(At(497), 3))))                          // who made the game
    .Concat(Enumerable.Range(0, 20).Select(n => new ScreenSheet($"{System}ART{n:X2}.EMI", 640, 0, 128, 192, false, new[] { At(504) })))       // the drawings
    .ToArray();

    private enum Lie { Close, Alone }

    /// <summary>A part of a sheet cut into pieces of one size. Close: enlarged with what lies beside it. Alone: each as if nothing did.</summary>
    private sealed record Zone(int X, int Y, int Wide, int High, int CellWide, int CellHigh, Lie How);

    private static readonly Zone[] Letters =
    {
        new(0, 0, 256, 24, 8, 8, Lie.Alone), new(0, 56, 256, 8, 8, 8, Lie.Alone), new(0, 64, 256, 36, 8, 12, Lie.Alone), new(0, 112, 256, 36, 8, 12, Lie.Alone),
        new(0, 184, 132, 12, 12, 12, Lie.Alone), new(168, 184, 48, 12, 12, 12, Lie.Alone), new(240, 184, 12, 12, 12, 12, Lie.Alone),
        new(0, 208, 168, 12, 8, 12, Lie.Alone), new(0, 224, 126, 8, 6, 8, Lie.Alone), new(0, 232, 252, 24, 12, 12, Lie.Alone),
    };

    private static readonly Zone[] Parts =
    {
        new(0, 0, 16, 48, 8, 8, Lie.Close), new(176, 141, 48, 27, 48, 27, Lie.Close),
        new(8, 144, 40, 48, 40, 48, Lie.Alone), new(8, 192, 240, 48, 40, 48, Lie.Alone), new(128, 144, 48, 24, 24, 24, Lie.Alone), new(128, 168, 120, 24, 24, 24, Lie.Alone),
        new(0, 240, 32, 16, 16, 16, Lie.Alone), new(32, 240, 224, 16, 8, 8, Lie.Alone),
    };

    /// <summary>Behind the menus: a quarter of a picture in pieces that lie elsewhere on the screen.</summary>
    private static readonly Zone[] Behind = { new(64, 0, 64, 224, 64, 224, Lie.Close), new(0, 0, 48, 16, 48, 16, Lie.Close), new(0, 0, 128, 256, 16, 16, Lie.Close) };

    /// <summary>Letters and the parts of windows lie on a sheet without a gap. The first zone that fits counts; elsewhere there are single pictures with room around them.</summary>
    private static Zone[] Grid(ScreenSheet sheet) => sheet switch
    {
        { X: 960, File: Shared } => Letters,
        { X: 832, Y: < 256 } when Windows.Contains(sheet.File) => Parts.Where(zone => zone.Y >= sheet.Y && zone.Y + zone.High <= sheet.Y + sheet.High).Select(zone => zone with { Y = zone.Y - sheet.Y }).ToArray(),
        { X: 320 } => Behind,
        _ => Array.Empty<Zone>(),
    };

    /// <summary>Dots around a piece that is enlarged alone, the same as those at its rim: what is straight stays straight.</summary>
    private const int Room = 4;

    /// <summary>The zone with its pieces moved apart.</summary>
    private static HdJob Apart(Zone zone, byte[] rgba, int width, Action<byte[]> done)
    {
        int w = zone.CellWide + 2 * Room, h = zone.CellHigh + 2 * Room, wide = zone.Wide / zone.CellWide * w, high = zone.High / zone.CellHigh * h;
        static int From(int at, int size) => Math.Clamp(at - Room, 0, size - 1);
        var many = new byte[wide * high * 4];
        for (var y = 0; y < high; y++)
            for (var x = 0; x < wide; x++)
                Array.Copy(rgba, ((zone.Y + y / h * zone.CellHigh + From(y % h, zone.CellHigh)) * width + zone.X + x / w * zone.CellWide + From(x % w, zone.CellWide)) * 4, many, (y * wide + x) * 4, 4);
        return new(many, wide, high, done);
    }

    /// <summary>Puts each piece back in its place, with an outline of its own. Those enlarged beside others get only colours at their rim that are there inside them.</summary>
    private static void ByPiece(Zone[] grid, byte[][] apart, byte[] big, byte[] rgba, bool[] solid, bool[] inside, int width, int high)
    {
        var done = new bool[width * high];
        for (var n = 0; n < grid.Length; n++)
        {
            var zone = grid[n];
            int w = zone.CellWide, h = zone.CellHigh, wide = zone.Wide / w * (w + 2 * Room) * 4;
            for (var row = 0; row < zone.High / h; row++)
                for (var column = 0; column < zone.Wide / w; column++)
                {
                    int cx = zone.X + column * w, cy = zone.Y + row * h;
                    if (done[cy * width + cx]) continue;
                    var shape = new bool[(w + 4) * (h + 4)];
                    for (var y = 0; y < h + 4; y++) for (var x = 0; x < w + 4; x++) shape[y * (w + 4) + x] = solid[(cy + Math.Clamp(y - 2, 0, h - 1)) * width + cx + Math.Clamp(x - 2, 0, w - 1)];
                    var outline = HdArt.Outline(shape, w + 4, h + 4);
                    for (var y = 0; y < h; y++)
                        for (var x = 0; x < w; x++)
                        {
                            if (done[(cy + y) * width + cx + x]) continue;
                            done[(cy + y) * width + cx + x] = true;
                            var rim = zone.How == Lie.Close && (x == 0 || y == 0 || x == w - 1 || y == h - 1);
                            for (var k = 0; k < 3; k++)
                            {
                                int least = 255, most = 0;
                                if (rim) for (var j = Math.Max(0, y - 1); j <= Math.Min(h - 1, y + 1); j++) for (var i = Math.Max(0, x - 1); i <= Math.Min(w - 1, x + 1); i++) if ((cy + j) * width + cx + i is var at && solid[at]) { int c = rgba[at * 4 + k]; least = Math.Min(least, c); most = Math.Max(most, c); }
                                for (var j = 0; j < 4; j++)
                                    for (var i = 0; i < 4; i++)
                                    {
                                        var to = ((cy + y) * 4 + j) * width * 4 + (cx + x) * 4 + i;
                                        if (k == 0) inside[to] = outline[((y + 2) * 4 + j) * (w + 4) * 4 + (x + 2) * 4 + i];
                                        if (zone.How != Lie.Close) big[to * 3 + k] = apart[n][(((row * (h + 2 * Room) + Room + y) * 4 + j) * wide + (column * (w + 2 * Room) + Room + x) * 4 + i) * 3 + k];
                                        else if (least <= most) big[to * 3 + k] = (byte)Math.Clamp((int)big[to * 3 + k], least, most);
                                    }
                            }
                        }
                }
        }
    }

    private static void Screen(HdDisc disc, ScreenSheet sheet, HdPictures.Unit unit, HdPictures pack)
    {
        // The colours of the game's start stay in place while the others are loaded.
        if (disc.Get(Shared) is not { } first || disc.Get(sheet.File) is not { } own) return;
        List<HdDisc.Part> common = HdDisc.Parts(first), mine = HdDisc.Parts(own);
        var area = new Area(common, mine);
        var colours = new List<ushort[]> { area.Colours };
        foreach (var file in sheet.Also) if (disc.Get(file) is { } other) colours.Add(new Area(common, HdDisc.Parts(other).Where(part => part.Type == 0).ToList()).Colours);
        var size = sheet.Few ? 16 : 256;
        Flat(area, sheet, colours.SelectMany(from => (sheet.Beside ? new[] { sheet.Colours } : sheet.Colours.Select(row => new[] { row })).Select(rows => (rows.Select(row => from.AsSpan(row * 16, size).ToArray()).ToArray(), Array.Empty<ushort[]>()))), unit, pack);
    }

    /// <param name="looks">The colours it is drawn with: usually one set, or several for parts side by side. Then the same colours again, which only differ in what is marked as see-through.</param>
    private static void Flat(Area area, ScreenSheet sheet, IEnumerable<(ushort[][] Beside, ushort[][] Forms)> looks, HdPictures.Unit unit, HdPictures pack)
    {
        int each = sheet.Few ? 4 : 2, width = sheet.Wide * each, high = sheet.High, size = sheet.Few ? 16 : 256;
        var dots = new byte[width * high];
        for (var y = 0; y < high; y++) for (var x = 0; x < width; x++) dots[y * width + x] = (byte)(area.Memory[(sheet.Y + y) * 1024 + sheet.X + x / each] >> (16 / each * (x % each)) & (size - 1));
        var seen = new HashSet<string>();
        foreach (var (palettes, forms) in looks)
        {
            var part = width / palettes.Length;
            if (palettes.All(palette => palette.Distinct().Count() < 3) || !seen.Add(string.Concat(palettes.Select(palette => Xxh3.Name(Bytes(palette)))))) continue;
            ushort Of(int x, int y) => palettes[x / part][dots[y * width + x]];
            var pieces = new List<(int X, int Y, (string Name, ushort[] Colours)[] Pictures)>();
            for (var y = 0; y < high; y += 32)
                for (var x = 0; x < width; x += 32 * each)
                {
                    var some = false;
                    for (var j = 0; j < 32 && !some; j++) for (var i = 0; i < 32 * each && !some; i++) some = Of(x + i, y + j) != 0;
                    if (!some) continue;
                    var source = Xxh3.Name(area.Words(sheet.X + x / each, sheet.Y + y, 32, 32));
                    var pictures = forms.Prepend(palettes[x / part]).Select(colours => (Name: $"P{(sheet.Few ? 4 : 8)}-{source}-{Xxh3.Name(Bytes(colours))}-32x32-0-0-{32 * each}x32-P0-{size - 1}.png", Colours: colours))
                        .Where(picture => pack.Enlarged("texupload-" + picture.Name).Length == 0).ToArray();
                    if (pictures.Length > 0) pieces.Add((x, y, pictures));
                }
            if (pieces.Count == 0) continue;
            var rgba = new byte[width * high * 4];
            var solid = new bool[width * high];
            for (var y = 0; y < high; y++) for (var x = 0; x < width; x++) { var at = y * width + x; Colour(Of(x, y), rgba, at * 4); solid[at] = Of(x, y) != 0; rgba[at * 4 + 3] = (byte)(solid[at] ? 255 : 0); }
            byte[] big = Array.Empty<byte>();
            unit.Jobs.Add(new(rgba, width, high, done => big = done));
            var grid = Grid(sheet);
            var apart = new byte[grid.Length][];
            for (var n = 0; n < grid.Length; n++) if (grid[n].How != Lie.Close) { var at = n; unit.Jobs.Add(Apart(grid[n], rgba, width, done => apart[at] = done)); }
            unit.Finish.Add(() =>
            {
                var inside = HdArt.Outline(solid, width, high);
                ByPiece(grid, apart, big, rgba, solid, inside, width, high);
                var wide = 32 * each * 4;
                foreach (var (px, py, pictures) in pieces)
                {
                    var picture = new byte[wide * 128 * 4];
                    for (var y = 0; y < 128; y++)
                        for (var x = 0; x < wide; x++)
                        {
                            int at = (py * 4 + y) * width * 4 + px * 4 + x, to = (y * wide + x) * 4;
                            Array.Copy(big, at * 3, picture, to, 3);
                            picture[to + 3] = (byte)(inside[at] ? 255 : 0);
                        }
                    var saved = new Dictionary<string, string>();           // the same picture under several names is one file
                    void Keep(string name, string look, byte[] what) { if (saved.TryAdd(look, name)) pack.Save(name, what, wide, 128); else pack.Save(saved[look], what, wide, 128, twin: name); }
                    foreach (var (name, palette) in pictures)
                    {
                        var (whole, look) = (picture, "");
                        if (palette[0] == 0x8000)                           // what was empty is black now
                        {
                            (whole, look) = ((byte[])picture.Clone(), "black ");
                            for (var i = 0; i < whole.Length; i += 4) if (whole[i + 3] == 0) (whole[i], whole[i + 1], whole[i + 2], whole[i + 3]) = (0, 0, 0, 255);
                        }
                        var marks = palette.Any(colour => colour >= 0x8000) ? string.Concat(palette.Select(colour => colour >= 0x8000 || colour == 0 ? '1' : '0')) : "";
                        if (marks == "") Keep("texupload-ST" + name, look, whole);
                        else
                        {
                            var some = (byte[])whole.Clone();
                            SeeThrough(some, 32 * each, 32, (x, y) => dots[(py + y) * width + px + x], palette);
                            Keep("texupload-ST" + name, look + marks, some);
                        }
                        Keep("texupload-" + name, look, whole);
                    }
                }
                big = Array.Empty<byte>();
                Array.Clear(apart);
            });
        }
    }

    // ---- faces of those who talk ----

    private const int FaceWide = 40, FaceHigh = 48;

    /// <summary>
    /// The faces a place brings along, six to a row from (962, 256) on. Each has 16 colours of its own, and which ones only the texts know:
    /// 17, the face, its colours.
    /// </summary>
    private static void Talkers(List<HdDisc.Part> parts, HdPictures.Unit unit, HdPictures pack)
    {
        var faces = new SortedSet<(int Face, int Colours)>();
        foreach (var (type, address, data) in parts)
            if (type == 0 && address == 0x80010000)
                for (var i = 0; i + 2 < data.Length; i++) if (data[i] == 0x17 && data[i + 1] < 30 && data[i + 2] < 16) faces.Add((data[i + 1], data[i + 2]));
        if (faces.Count == 0 || !parts.Any(part => part.Type == 3 && (part.Address >> 16) == 0x1e08)) return;
        var area = new Area(parts);
        foreach (var (face, colours) in faces)
        {
            var palette = area.Colours.AsSpan(At(254) * 16 + colours * 16, 16).ToArray();
            if (palette.Distinct().Count() < 3) continue;
            int u = 8 + face % 6 * FaceWide, v = face / 6 * FaceHigh;
            var own = Xxh3.Name(Bytes(palette));
            var rgba = new byte[FaceWide * FaceHigh * 4];
            var solid = new bool[FaceWide * FaceHigh];
            for (var y = 0; y < FaceHigh; y++)
                for (var x = 0; x < FaceWide; x++)
                {
                    var (at, colour) = (y * FaceWide + x, palette[area.Memory[(256 + v + y) * 1024 + 960 + (u + x) / 4] >> (4 * ((u + x) & 3)) & 15]);
                    Colour(colour, rgba, at * 4);
                    solid[at] = colour != 0;
                    rgba[at * 4 + 3] = (byte)(solid[at] ? 255 : 0);
                }
            if (!solid.Any(dot => dot)) continue;
            // The face lies across several of the squares the game loads. Each gets its part, and only that: the face beside it has other colours.
            var pieces = new List<(string Name, int X, int Y, int Wide, int High)>();
            for (var r = v / 32; r <= (v + FaceHigh - 1) / 32; r++)
                for (var c = u / 128; c <= (u + FaceWide - 1) / 128; c++)
                {
                    int x0 = Math.Max(u, c * 128), x1 = Math.Min(u + FaceWide, c * 128 + 128), y0 = Math.Max(v, r * 32), y1 = Math.Min(v + FaceHigh, r * 32 + 32);
                    var name = $"texupload-P4-{Xxh3.Name(area.Words(960 + c * 32, 256 + r * 32, 32, 32))}-{own}-32x32-{x0 - c * 128}-{y0 - r * 32}-{x1 - x0}x{y1 - y0}-P0-15.png";
                    if (pack.Enlarged(name).Length == 0) pieces.Add((name, x0 - u, y0 - v, x1 - x0, y1 - y0));
                }
            if (pieces.Count == 0) continue;
            byte[] big = Array.Empty<byte>();
            unit.Jobs.Add(new(rgba, FaceWide, FaceHigh, done => big = done));
            unit.Finish.Add(() =>
            {
                var inside = HdArt.Outline(solid, FaceWide, FaceHigh);
                foreach (var (name, left, top, wide, high) in pieces)
                {
                    var picture = new byte[wide * high * 64];
                    for (var y = 0; y < high * 4; y++)
                        for (var x = 0; x < wide * 4; x++)
                        {
                            int from = (top * 4 + y) * FaceWide * 4 + left * 4 + x, to = (y * wide * 4 + x) * 4;
                            Array.Copy(big, from * 3, picture, to, 3);
                            picture[to + 3] = (byte)(inside[from] ? 255 : 0);
                        }
                    pack.Save(name, picture, wide * 4, high * 4);
                }
                big = Array.Empty<byte>();
            });
        }
    }

    /// <summary>One piece of work for each file with such sheets.</summary>
    private static IEnumerable<string> ScreenUnits(HdDisc disc) => Sheets.Select(sheet => sheet.File).Distinct().Where(file => disc.Names.Contains(file)).Select(file => Screens + file);

    private static HdPictures.Unit ReadScreens(HdDisc disc, string name, HdPictures pack)
    {
        var unit = new HdPictures.Unit(name, new(), new());
        foreach (var sheet in Sheets.Where(sheet => name == Screens + sheet.File)) Screen(disc, sheet, unit, pack);
        return unit;
    }
}
