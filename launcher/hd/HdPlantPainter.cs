using System.Runtime.CompilerServices;

/// <summary>
/// Paints a plant of the game anew: the game's own dots say where leaves are, which way they lie and what colour they have; the leaves
/// and the bark are ours (plants/leaves.png, bark.png, made with tools/plants). Works on small float pictures, one array per channel.
/// </summary>
internal static class HdPlantPainter
{
    public const int Zoom = 8, Pad = 8;
    private const int Z = Zoom, Period = 32;

    /// <summary>Length of a leaf in dots, how close they lie, how far one may turn away, and how much drawn lines count beside the light.</summary>
    private sealed record Style(float Size, float Step, float Turn, float Lines, int Seed);
    private static readonly Dictionary<string, Style> Styles = new()
    {
        ["broad"] = new(5.6f, 1.75f, .55f, .25f, 1), ["long"] = new(6.6f, 1.7f, .40f, .6f, 2), ["round"] = new(3.7f, 1.35f, .8f, .2f, 3), ["maple"] = new(6.4f, 2f, .6f, .2f, 4), ["fern"] = new(13, 3.1f, .30f, 1, 5),
        ["palm"] = new(16, 3.6f, .22f, 1, 6), ["three"] = new(6.5f, 2f, .7f, .3f, 7), ["blade"] = new(9, 1.25f, .20f, 0, 8), ["mix"] = new(6.4f, 1.8f, .5f, .4f, 9),
    };

    // ---- our leaves and bark ----

    private const int CellWide = 192, CellHigh = 115, Rim = 24, Wide = CellWide + 2 * Rim, High = CellHigh + 2 * Rim, Channels = 6, Variants = 6;
    private const float LeafLength = 158, CentreX = 96, CentreY = 57.5f;
    private static readonly string[] Leaves = { "broad", "long", "round", "maple", "fern", "blade", "flower", "palm", "three" };

    /// <summary>Which way each dot of the leaf faces (3), how light it is, how solid, and how solid when blurred (for the shadow under it).</summary>
    internal sealed record Leaf(float[] Data, (float X, float Y)[] Points);

    internal sealed class Art
    {
        private readonly Dictionary<string, Leaf[]> leaves = new();
        private readonly float[] bark;
        private readonly int barkSize;

        public Art(byte[] leavesPng, byte[] barkPng)
        {
            var (pixels, width, height) = Png.Read(leavesPng, 4);
            if (width != CellWide * Variants || height != CellHigh * Leaves.Length * 2) throw new InvalidDataException("leaves.png has another size.");
            foreach (var (name, row) in Leaves.Select((name, row) => (name, row)))
            {
                var size = Styles.TryGetValue(name, out var style) ? style.Size : 6;
                leaves[name] = Enumerable.Range(0, Variants).Select(variant => Cut(pixels, width, variant * CellWide, row * CellHigh, height / 2, .30f * LeafLength / size, (ulong)(row * 10 + variant))).ToArray();
            }
            var (grey, wide, high) = Png.Read(barkPng);
            barkSize = wide;
            bark = new float[wide * high];
            for (var i = 0; i < bark.Length; i++) bark[i] = grey[i * 3];
            var mean = bark.Average();
            for (var i = 0; i < bark.Length; i++) bark[i] /= mean;
        }

        private static Leaf Cut(byte[] pixels, int width, int left, int top, int light, float blur, ulong seed)
        {
            var data = new float[Wide * High * Channels];
            var solid = new float[Wide * High];
            var inside = new List<(float, float)>();
            for (var y = 0; y < CellHigh; y++)
                for (var x = 0; x < CellWide; x++)
                {
                    int from = ((top + y) * width + left + x) * 4, bright = ((top + light + y) * width + left + x) * 4, to = (y + Rim) * Wide + x + Rim;
                    for (var k = 0; k < 3; k++) data[to * Channels + k] = pixels[from + k] / 127.5f - 1;
                    data[to * Channels + 3] = pixels[bright] / 255f / .6f;
                    data[to * Channels + 4] = solid[to] = pixels[from + 3] / 255f;
                    if (pixels[from + 3] > 127) inside.Add(((x - CentreX) / LeafLength, (y - CentreY) / LeafLength));
                }
            var soft = Blur(solid, Wide, High, blur);
            for (var i = 0; i < soft.Length; i++) data[i * Channels + 5] = soft[i];
            var dice = new Dice(seed);
            return new(data, Enumerable.Range(0, 40).Select(_ => inside[dice.Next(inside.Count)]).ToArray());
        }

        internal Leaf[] this[string name] => leaves[name];

        /// <summary>The bark, light and dark around 1; it goes on without a seam in both directions.</summary>
        public float Bark(float x, float y)
        {
            int n = barkSize, x0 = (int)MathF.Floor(x), y0 = (int)MathF.Floor(y);
            float fx = x - x0, fy = y - y0;
            int a = Wrap(x0, n), b = Wrap(x0 + 1, n), c = Wrap(y0, n) * n, d = Wrap(y0 + 1, n) * n;
            return (bark[c + a] * (1 - fx) + bark[c + b] * fx) * (1 - fy) + (bark[d + a] * (1 - fx) + bark[d + b] * fx) * fy;
        }
        private static int Wrap(int v, int n) => ((v % n) + n) % n;
        public int BarkSize => barkSize;
    }

    /// <summary>The same numbers on every computer.</summary>
    private struct Dice(ulong seed)
    {
        private ulong state = seed * 0x9E3779B97F4A7C15 + 0x1234567;
        private ulong Roll() { var z = state += 0x9E3779B97F4A7C15; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9; z = (z ^ (z >> 27)) * 0x94D049BB133111EB; return z ^ (z >> 31); }
        public int Next(int count) => (int)(Roll() % (ulong)count);
        public float Between(float low, float high) => low + (high - low) * (float)((Roll() >> 40) / (double)(1 << 24));
    }

    // ---- small pictures ----

    /// <summary>A Gauss blur; what lies outside is like the rim.</summary>
    private static float[] Blur(float[] from, int w, int h, float sigma)
    {
        var reach = ((int)MathF.Round(sigma * 8 + 1) | 1) / 2;
        var weights = new float[reach + 1];
        for (var i = 0; i <= reach; i++) weights[i] = MathF.Exp(-i * i / (2 * sigma * sigma));
        var sum = weights[0] + 2 * weights.Skip(1).Sum();
        for (var i = 0; i <= reach; i++) weights[i] /= sum;
        var across = new float[from.Length];
        for (var y = 0; y < h; y++)
            for (var x = 0; x < w; x++)
            {
                var at = y * w;
                var v = from[at + x] * weights[0];
                for (var i = 1; i <= reach; i++) v += (from[at + Math.Max(0, x - i)] + from[at + Math.Min(w - 1, x + i)]) * weights[i];
                across[at + x] = v;
            }
        var result = new float[from.Length];
        for (var y = 0; y < h; y++)
        {
            for (var x = 0; x < w; x++) result[y * w + x] = across[y * w + x] * weights[0];
            for (var i = 1; i <= reach; i++)
            {
                int up = Math.Max(0, y - i) * w, down = Math.Min(h - 1, y + i) * w;
                for (var x = 0; x < w; x++) result[y * w + x] += (across[up + x] + across[down + x]) * weights[i];
            }
        }
        return result;
    }

    /// <summary>A blur that takes in only what the mask holds.</summary>
    private static float[] Within(float[] from, float[] mask, int w, int h, float sigma)
    {
        var product = new float[from.Length];
        for (var i = 0; i < from.Length; i++) product[i] = from[i] * mask[i];
        float[] top = Blur(product, w, h, sigma), bottom = Blur(mask, w, h, sigma);
        for (var i = 0; i < top.Length; i++) top[i] /= Math.Max(bottom[i], 1e-3f);
        return top;
    }
    private static float[][] Within(float[][] from, float[] mask, int w, int h, float sigma) => from.Select(one => Within(one, mask, w, h, sigma)).ToArray();

    private static readonly float[][] Cubic = Enumerable.Range(0, Z).Select(i =>
    {
        const float A = -.75f;
        var t = (i + .5f) / Z - .5f; t -= MathF.Floor(t);
        float a = t + 1, b = t, c = 1 - t, d = 2 - t;
        float Far(float v) => ((A * v - 5 * A) * v + 8 * A) * v - 4 * A;
        float Near(float v) => ((A + 2) * v - (A + 3)) * v * v + 1;
        return new[] { Far(a), Near(b), Near(c), Far(d) };
    }).ToArray();

    /// <summary>A part of a picture, Zoom times as large, softly.</summary>
    private static float[] Larger(float[] from, int w, int h, int left, int top, int wide, int high)
    {
        int W = wide * Z, H = high * Z;
        var across = new float[W * h];
        for (var x = 0; x < W; x++)
        {
            int at = left + x / Z + (x % Z < Z / 2 ? -1 : 0);
            var k = Cubic[x % Z];
            int a = Math.Clamp(at - 1, 0, w - 1), b = Math.Clamp(at, 0, w - 1), c = Math.Clamp(at + 1, 0, w - 1), d = Math.Clamp(at + 2, 0, w - 1);
            for (var y = 0; y < h; y++) { var row = y * w; across[y * W + x] = from[row + a] * k[0] + from[row + b] * k[1] + from[row + c] * k[2] + from[row + d] * k[3]; }
        }
        var result = new float[W * H];
        for (var y = 0; y < H; y++)
        {
            int at = top + y / Z + (y % Z < Z / 2 ? -1 : 0);
            var k = Cubic[y % Z];
            int a = Math.Clamp(at - 1, 0, h - 1) * W, b = Math.Clamp(at, 0, h - 1) * W, c = Math.Clamp(at + 1, 0, h - 1) * W, d = Math.Clamp(at + 2, 0, h - 1) * W, to = y * W;
            for (var x = 0; x < W; x++) result[to + x] = across[a + x] * k[0] + across[b + x] * k[1] + across[c + x] * k[2] + across[d + x] * k[3];
        }
        return result;
    }

    /// <summary>One value between the dots, in straight lines.</summary>
    private static float Between(float[] from, int w, int h, int x, int y)
    {
        float fx = (x + .5f) / Z - .5f, fy = (y + .5f) / Z - .5f;
        int x0 = (int)MathF.Floor(fx), y0 = (int)MathF.Floor(fy);
        fx -= x0; fy -= y0;
        int a = Math.Max(0, x0), b = Math.Min(w - 1, x0 + 1), c = Math.Max(0, y0) * w, d = Math.Min(h - 1, y0 + 1) * w;
        return (from[c + a] * (1 - fx) + from[c + b] * fx) * (1 - fy) + (from[d + a] * (1 - fx) + from[d + b] * fx) * fy;
    }

    private static float[] Slope(float[] from, int w, int h, bool down)
    {
        var result = new float[from.Length];
        for (var y = 0; y < h; y++)
            for (var x = 0; x < w; x++)
            {
                int l = Math.Max(0, x - 1), r = Math.Min(w - 1, x + 1), u = Math.Max(0, y - 1) * w, d = Math.Min(h - 1, y + 1) * w, m = y * w;
                result[m + x] = (down ? from[d + l] + 2 * from[d + x] + from[d + r] - from[u + l] - 2 * from[u + x] - from[u + r]
                                      : from[u + r] + 2 * from[m + r] + from[d + r] - from[u + l] - 2 * from[m + l] - from[d + l]) / 8;
            }
        return result;
    }

    /// <summary>Which way the lines of a picture run, and how clearly.</summary>
    private static (float[] Way, float[] Clear) Lines(float[] x, float[] y, int w, int h, float sigma)
    {
        float[] xx = new float[x.Length], xy = new float[x.Length], yy = new float[x.Length];
        for (var i = 0; i < x.Length; i++) { xx[i] = x[i] * x[i]; xy[i] = x[i] * y[i]; yy[i] = y[i] * y[i]; }
        xx = Blur(xx, w, h, sigma); xy = Blur(xy, w, h, sigma); yy = Blur(yy, w, h, sigma);
        for (var i = 0; i < x.Length; i++)
        {
            float a = xx[i], b = xy[i], c = yy[i];
            xx[i] = .5f * MathF.Atan2(2 * b, a - c) + MathF.PI / 2;
            yy[i] = MathF.Sqrt((a - c) * (a - c) + 4 * b * b) / (a + c + 1);
        }
        return (xx, yy);
    }

    private static bool[] Shape(bool[] from, int w, int h, (int X, int Y)[] brush, bool grow)
    {
        var result = new bool[from.Length];
        for (var y = 0; y < h; y++)
            for (var x = 0; x < w; x++)
            {
                var hit = !grow;
                foreach (var (bx, by) in brush)
                {
                    int px = x + bx, py = y + by;
                    if (px < 0 || py < 0 || px >= w || py >= h || from[py * w + px] != grow) continue;
                    hit = grow; break;
                }
                result[y * w + x] = hit;
            }
        return result;
    }
    private static (int X, int Y)[] Brush(int left, int right) => (from y in Enumerable.Range(left, right - left + 1) from x in Enumerable.Range(left, right - left + 1) select (x, y)).ToArray();
    private static readonly (int X, int Y)[] Square = Brush(-1, 1), Round = Brush(-3, 3).Where(at => Math.Abs(at.X) <= (Math.Abs(at.Y) switch { 3 => 0, 2 => 2, _ => 3 })).ToArray(), Before = Brush(-1, 0), Behind = Brush(0, 1);

    /// <summary>The connected parts of a shape, each as its dots.</summary>
    internal static List<List<int>> Parts(bool[] shape, int w, int h, bool corners)
    {
        var seen = new bool[shape.Length];
        var parts = new List<List<int>>();
        for (var start = 0; start < shape.Length; start++)
        {
            if (!shape[start] || seen[start]) continue;
            var part = new List<int> { start };
            seen[start] = true;
            for (var i = 0; i < part.Count; i++)
                for (var dy = -1; dy <= 1; dy++)
                    for (var dx = -1; dx <= 1; dx++)
                    {
                        if (!corners && dx != 0 && dy != 0) continue;
                        int x = part[i] % w + dx, y = part[i] / w + dy;
                        if (x < 0 || y < 0 || x >= w || y >= h || !shape[y * w + x] || seen[y * w + x]) continue;
                        seen[y * w + x] = true;
                        part.Add(y * w + x);
                    }
            parts.Add(part);
        }
        return parts;
    }

    // ---- painting ----

    private static readonly float[] Glow = Enumerable.Range(0, 1025).Select(i => .45f + .80f * MathF.Pow(i / 1024f, 1.3f)).ToArray();
    private const float LightX = -.38076f, LightY = .46092f, LightZ = .80160f;

    /// <summary>One leaf, with its shadow on what lies under it. Canvas: four floats a pixel.</summary>
    private static void Stamp(float[] canvas, int W, int H, Leaf leaf, float X, float Y, float angle, float size, float r, float g, float b, float shade)
    {
        float scale = size * Z / LeafLength, ca = MathF.Cos(angle), sa = MathF.Sin(angle), step = 1 / scale;
        int reach = (int)MathF.Ceiling(scale * 112) + 2, ox = (int)MathF.Round(X * Z), oy = (int)MathF.Round(Y * Z), drop = Math.Max(1, Z / 5);
        int x0 = Math.Max(0, ox - reach), y0 = Math.Max(0, oy - reach), x1 = Math.Min(W, ox + reach), y1 = Math.Min(H, oy + reach);
        var data = leaf.Data;
        Span<float> q = stackalloc float[Channels];
        for (var y = y0; y < y1; y++)
            for (var x = x0; x < x1; x++)
            {
                float dx = x - ox, dy = y - oy;
                float u = (ca * dx + sa * dy) * step + CentreX + Rim, v = (ca * dy - sa * dx) * step + CentreY + Rim;
                float us = u - (ca + sa) * drop * step, vs = v - (ca - sa) * drop * step;
                var to = (y * W + x) * 4;
                if (us >= 0 && vs >= 0 && us < Wide - 1 && vs < High - 1)
                {
                    int iu = (int)us, iv = (int)vs, at = (iv * Wide + iu) * Channels + 5;
                    float fu = us - iu, fv = vs - iv;
                    var soft = (data[at] * (1 - fu) + data[at + Channels] * fu) * (1 - fv) + (data[at + Wide * Channels] * (1 - fu) + data[at + (Wide + 1) * Channels] * fu) * fv;
                    var dark = 1 - shade * Math.Min(1, soft * 1.2f);
                    canvas[to] *= dark; canvas[to + 1] *= dark; canvas[to + 2] *= dark;
                }
                if (u < 0 || v < 0 || u >= Wide - 1 || v >= High - 1) continue;
                {
                    int iu = (int)u, iv = (int)v, at = (iv * Wide + iu) * Channels;
                    float fu = u - iu, fv = v - iv, a = (1 - fu) * (1 - fv), c = fu * (1 - fv), d = (1 - fu) * fv, e = fu * fv;
                    for (var k = 0; k < 5; k++) q[k] = data[at + k] * a + data[at + Channels + k] * c + data[at + Wide * Channels + k] * d + data[at + (Wide + 1) * Channels + k] * e;
                    if (q[4] <= 0) continue;
                    float nx = q[0] * ca + q[1] * sa, ny = q[1] * ca - q[0] * sa, light = Glow[(int)(Math.Clamp(nx * LightX + ny * LightY + q[2] * LightZ, 0, 1) * 1024)] * q[3], over = q[4], under = 1 - over;
                    canvas[to] = canvas[to] * under + Math.Clamp(r * light, 0, 300) * over;
                    canvas[to + 1] = canvas[to + 1] * under + Math.Clamp(g * light, 0, 300) * over;
                    canvas[to + 2] = canvas[to + 2] * under + Math.Clamp(b * light, 0, 300) * over;
                    canvas[to + 3] = Math.Max(canvas[to + 3], over);
                }
            }
    }

    private static (float[] Mask, float[][] Colour) Open(byte[] rgba)
    {
        var n = rgba.Length / 4;
        var mask = new float[n];
        var colour = new[] { new float[n], new float[n], new float[n] };
        for (var i = 0; i < n; i++) { mask[i] = rgba[i * 4 + 3] > 0 ? 1 : 0; for (var k = 0; k < 3; k++) colour[k][i] = rgba[i * 4 + k]; }
        return (mask, colour);
    }

    private static byte[] Close(int count, Func<int, float> solid, Func<int, int, float> colour)
    {
        var result = new byte[count * 4];
        for (var i = 0; i < count; i++)
        {
            for (var k = 0; k < 3; k++) result[i * 4 + k] = (byte)Math.Clamp(colour(i, k), 0, 255);
            result[i * 4 + 3] = (byte)(solid(i) > .5f ? 255 : 0);
        }
        return result;
    }

    private static (float X, float Y, float Wide, float High) Middle(float[] mask, int w)
    {
        int l = int.MaxValue, t = int.MaxValue, r = 0, b = 0;
        for (var i = 0; i < mask.Length; i++) if (mask[i] > 0) { l = Math.Min(l, i % w); r = Math.Max(r, i % w + 1); t = Math.Min(t, i / w); b = Math.Max(b, i / w + 1); }
        return ((l + r) / 2f, (t + b) / 2f, r - l, b - t);
    }

    /// <summary>A trunk: the colours made smooth, with our bark in them.</summary>
    /// <param name="left">Where the piece lies on its page: the bark goes on from piece to piece.</param>
    public static byte[] Trunk(Art art, byte[] rgba, int w, int h, int left, int top)
    {
        var (mask, colour) = Open(rgba);
        var smooth = Within(colour, mask, w, h, .62f).Select(one => Larger(one, w, h, 0, 0, w, h)).ToArray();
        var edge = Larger(Blur(mask, w, h, .55f), w, h, 0, 0, w, h);
        var f = art.BarkSize / 48f;
        return Close(w * h * Z * Z, i => edge[i], (i, k) => smooth[k][i] * (.30f + .70f * art.Bark((i % (w * Z) / (float)Z + left) * f, (i / (w * Z) / (float)Z + top) * f)));
    }

    /// <summary>The foot of a tree seen from above: the grain runs along each root. Green on it stays as it is.</summary>
    public static byte[] Roots(Art art, byte[] rgba, int w, int h)
    {
        var (mask, colour) = Open(rgba);
        var smooth = Within(colour, mask, w, h, .55f).Select(one => Larger(one, w, h, 0, 0, w, h)).ToArray();
        var edge = Larger(Blur(mask, w, h, .55f), w, h, 0, 0, w, h);
        var (cx, cy, _, _) = Middle(mask, w);
        var grain = new float[w * h * Z * Z];
        for (var i = 0; i < grain.Length; i++)
        {
            float x = i % (w * Z) / (float)Z - cx, y = i / (w * Z) / (float)Z - cy, far = MathF.Sqrt(x * x + y * y);
            var much = Math.Clamp((far - 3) / 5, 0, 1) * .6f * (1 - Math.Clamp((smooth[1][i] - smooth[0][i]) / 18, 0, 1));
            grain[i] = 1 - much + much * art.Bark(MathF.Atan2(y, x) / (2 * MathF.PI) * art.BarkSize, far * art.BarkSize / 60);
        }
        return Close(grain.Length, i => edge[i], (i, k) => smooth[k][i] * grain[i]);
    }

    /// <summary>One hanging leaf that is a picture of its own: ribs, and a light line down the middle.</summary>
    public static byte[] Frond(byte[] rgba, int w, int h)
    {
        var (mask, colour) = Open(rgba);
        var smooth = Within(colour, mask, w, h, .8f).Select(one => Larger(one, w, h, 0, 0, w, h)).ToArray();
        var edge = Larger(Blur(mask, w, h, .55f), w, h, 0, 0, w, h);
        var cx = Middle(mask, w).X;
        return Close(w * h * Z * Z, i => edge[i], (i, k) =>
        {
            float t = Math.Abs(i % (w * Z) / (float)Z - cx), y = i / (w * Z) / (float)Z, rib = .5f + .5f * MathF.Cos((y + t * .75f) * 1.9f * 2 * MathF.PI / 2.2f);
            return smooth[k][i] * (.84f + .2f * rib) * (t < .45f ? 1.28f : 1) * (1.06f - .05f * t);
        });
    }

    /// <summary>A small palm seen from above: one frond for each arm.</summary>
    public static byte[] Cross(Art art, byte[] rgba, int w, int h)
    {
        var (mask, colour) = Open(rgba);
        var smooth = Within(colour, mask, w, h, 1).Select(one => Larger(one, w, h, 0, 0, w, h)).ToArray();
        var (cx, cy, wide, high) = Middle(mask, w);
        var length = Math.Max(wide, high) / 2 + 1.2f;
        var canvas = new float[w * h * Z * Z * 4];
        for (var i = 0; i < 4; i++)
        {
            var angle = i * MathF.PI / 2;
            Stamp(canvas, w * Z, h * Z, art["palm"][(1 + i) % Variants], cx + MathF.Cos(angle) * length / 2, cy + MathF.Sin(angle) * length / 2, angle, length / 1.02f, 100, 100, 100, .4f);
        }
        double sum = 0; var count = 0;
        for (var i = 0; i < canvas.Length; i += 4) if (canvas[i + 3] > .5f) { sum += canvas[i] / 100; count++; }
        var mean = Math.Max(.2f, (float)(sum / Math.Max(1, count)));
        return Close(w * h * Z * Z, i => canvas[i * 4 + 3], (i, k) => smooth[k][i] * canvas[i * 4] / 100 / mean);
    }

    private readonly record struct Place(float X, float Y, float Turn, float Free, float Size, int Variant, float Order, float Tone);

    /// <summary>Where leaves may lie. It repeats every 32 dots, as the game's tiles do, so they fit together.</summary>
    private static readonly Dictionary<string, Place[]> Lattices = Styles.ToDictionary(pair => pair.Key, pair =>
    {
        var n = Math.Max(2, (int)MathF.Round(Period / pair.Value.Step));
        var dice = new Dice((ulong)pair.Value.Seed);
        var places = new List<Place>();
        for (var j = 0; j < n; j++)
            for (var i = 0; i < n; i++)
            {
                float x = i + .5f * (j & 1) + .25f + dice.Between(-.38f, .38f), y = j + .5f + dice.Between(-.38f, .38f);
                places.Add(new((x + n) % n * Period / n, (y + n) % n * Period / n, dice.Between(-1, 1), dice.Between(0, 2 * MathF.PI), dice.Between(.82f, 1.18f), dice.Next(Variants), dice.Between(-1, 1), dice.Between(-1, 1)));
            }
        return places.ToArray();
    });

    private static (float Hue, float Full, float Light) Hue(float r, float g, float b)
    {
        float high = Math.Max(r, Math.Max(g, b)), low = Math.Min(r, Math.Min(g, b)), d = high - low;
        var hue = d < 1e-3f ? 0 : high == r ? ((g - b) / d + 6) % 6 : high == g ? (b - r) / d + 2 : (r - g) / d + 4;
        return (hue * 60, d / Math.Max(high, 1), high);
    }

    private readonly record struct Sprig(float Order, float X, float Y, float Angle, float Size, int Variant, float R, float G, float B, string Kind);

    /// <summary>How much of a leaf would lie on the plant.</summary>
    private static float Fits(float[] near, int bw, int bh, Leaf leaf, float x, float y, float angle, float size)
    {
        float ca = MathF.Cos(angle) * size, sa = MathF.Sin(angle) * size, sum = 0;
        foreach (var (px, py) in leaf.Points)
            sum += near[Math.Clamp((int)(y + px * sa + py * ca) + Pad, 0, bh - 1) * bw + Math.Clamp((int)(x + px * ca - py * sa) + Pad, 0, bw - 1)];
        return sum / leaf.Points.Length;
    }

    /// <param name="around">The piece with 8 more dots on each side (what lies beside it on the page, or its own rim again).</param>
    /// <param name="guide">The same in the colours that say where the leaves lie, when a plant is painted in several sets of colours.</param>
    public static byte[] Foliage(Art art, byte[] around, int w, int h, string kind, int left, int top, float[][]? guide = null)
    {
        var style = Styles[kind];
        var blade = kind == "blade";
        int bw = w + 2 * Pad, bh = h + 2 * Pad, W = w * Z, H = h * Z, n = bw * bh;
        var (mask, colour) = Open(around);
        var shape = guide ?? colour;
        float[] lum = new float[n], half = new float[n];
        for (var i = 0; i < n; i++) { lum[i] = (shape[0][i] + shape[1][i] + shape[2][i]) / 3; half[i] = (lum[i] * .5f + 60) * mask[i]; }
        var smooth = Within(colour, mask, bw, bh, .62f);
        var kindColour = guide is null ? smooth : Within(guide, mask, bw, bh, .62f);
        float[] soft = Within(lum, mask, bw, bh, 1.6f), body = Blur(mask, bw, bh, 2.2f), rank = Within(lum, mask, bw, bh, .9f), inner = Blur(mask, bw, bh, 1.1f), near = Blur(mask, bw, bh, .45f), fine = Within(lum, mask, bw, bh, .5f);
        float[] gx = Slope(soft, bw, bh, false), gy = Slope(soft, bw, bh, true), mx = Slope(body, bw, bh, false), my = Slope(body, bw, bh, true), tx = Slope(fine, bw, bh, false), ty = Slope(fine, bw, bh, true);
        for (var i = 0; i < n; i++)
        {
            var k = Math.Clamp(inner[i] * 2 - 1, 0, 1);
            gx[i] = -gx[i] * k / 8 - mx[i] * 5; gy[i] = -gy[i] * k / 8 - my[i] * 5;     // leaves point from light to dark, and out over the rim
            tx[i] *= k; ty[i] *= k;
        }
        var (way, clear) = Lines(tx, ty, bw, bh, 1.5f);
        half = Blur(half, bw, bh, .7f);
        var (wayThin, clearThin) = Lines(Slope(half, bw, bh, false), Slope(half, bw, bh, true), bw, bh, 1.1f);
        var plant = mask.Select(value => value > .5f).ToArray();
        var solid = Shape(Shape(Shape(plant, bw, bh, Round, false), bw, bh, Round, true), bw, bh, Square, true);
        var thin = plant.Select((value, i) => value && !solid[i]).ToArray();

        // Brown among the green is wood.
        var wood = new bool[n];
        if (kind != "mix")
        {
            int green = 0, brown = 0;
            for (var i = 0; i < n; i++)
            {
                if (!plant[i]) continue;
                float r = shape[0][i], g = shape[1][i], b = shape[2][i], high = Math.Max(r, Math.Max(g, b)), low = Math.Min(r, Math.Min(g, b));
                if (g >= r && g > b) green++;
                if (r > g * 1.06f && g > b * 1.05f && high - low > .22f * high && high > 26) { wood[i] = true; brown++; }
            }
            if (green > 1.4f * brown)
            {
                var whole = Shape(Shape(wood, bw, bh, Before, true), bw, bh, Behind, false);
                wood = new bool[n];
                foreach (var part in Parts(whole, bw, bh, corners: true)) if (part.Count >= 7) foreach (var i in part) wood[i] = true;
            }
            else wood = new bool[n];
        }

        // Under the leaves: the plant itself, dark.
        var canvas = new float[W * H * 4];
        var under = smooth.Select(one => Larger(one, bw, bh, Pad, Pad, w, h)).ToArray();
        var own = new float[w * h];
        for (var y = 0; y < h; y++)
            for (var x = 0; x < w; x++)
            {
                var all = true;
                for (var dy = -1; dy <= 1 && all; dy++) for (var dx = -1; dx <= 1 && all; dx++) all = mask[(Math.Clamp(y + dy, 0, h - 1) + Pad) * bw + Math.Clamp(x + dx, 0, w - 1) + Pad] > 0;
                own[y * w + x] = all ? 1 : 0;
            }
        for (var i = 0; i < W * H; i++)
        {
            for (var k = 0; k < 3; k++) canvas[i * 4 + k] = Math.Clamp(under[k][i], 0, 255) * (blade ? .6f : .42f);
            canvas[i * 4 + 3] = !blade && Between(own, w, h, i % W, i / W) > .5f ? 1 : 0;
        }
        if (Array.IndexOf(wood, true) >= 0)
        {
            var branches = Larger(Blur(wood.Select(value => value ? 1f : 0f).ToArray(), bw, bh, .5f), bw, bh, Pad, Pad, w, h);
            var f = art.BarkSize / 40f / Z;
            for (var i = 0; i < W * H; i++)
            {
                if (branches[i] <= .45f) continue;
                var grain = .45f + .6f * art.Bark((i % W + left * Z) * f, (i / W + top * Z) * f);
                for (var k = 0; k < 3; k++) canvas[i * 4 + k] = Math.Clamp(under[k][i], 0, 255) * grain;
                canvas[i * 4 + 3] = 1;
            }
        }

        var sprigs = new List<Sprig>();
        var rim = style.Size * .75f;
        foreach (var place in Lattices[kind])
            for (var X = place.X - Period * MathF.Ceiling((place.X + rim) / Period); X < w + rim; X += Period)
                for (var Y = place.Y - Period * MathF.Ceiling((place.Y + rim) / Period); Y < h + rim; Y += Period)
                {
                    if (X < -rim || Y < -rim) continue;
                    float cx = Math.Clamp(X, -Pad + .5f, w + Pad - .6f), cy = Math.Clamp(Y, -Pad + .5f, h + Pad - .6f);
                    int ix = (int)(cx + Pad), iy = (int)(cy + Pad), at = iy * bw + ix;
                    if (!plant[at] || wood[at]) continue;
                    var tone = 1 + .12f * place.Tone;
                    var inside = X >= 0 && Y >= 0 && X < w && Y < h;
                    if (blade)
                    {
                        // Grass: each blade goes up as far as the game's does.
                        if (!inside) continue;
                        int up = 0, gap = 0;
                        for (var yy = iy; yy > Pad && up < 14 && gap <= 1;) { yy--; up++; gap = plant[yy * bw + ix] ? 0 : gap + 1; }
                        up -= gap;
                        if (up < 2) continue;
                        var length = Math.Min(up + 1.2f, 13) * place.Size;
                        var middle = Math.Max(Pad, (int)(iy - length * .45f)) * bw + ix;
                        if (!plant[middle]) middle = at;
                        tone = 1 + .14f * place.Tone;
                        sprigs.Add(new(Y, X, Y + .5f - length * .5f, -MathF.PI / 2 + place.Turn * style.Turn * 1.6f, length / .83f, place.Variant, smooth[0][middle] * tone, smooth[1][middle] * tone, smooth[2][middle] * tone, kind));
                        continue;
                    }
                    var edge = Math.Min(Math.Min(cx, cy), Math.Min(w - cx, h - cy));
                    var free = inside ? Math.Clamp((edge - 1) / Math.Max(4, style.Size * .4f), 0, 1) : 0;     // near the rim of a tile the way is the lattice's own: the next tile has the same
                    float vx = gx[at] * free + .10f * MathF.Cos(place.Free), vy = gy[at] * free + .10f * MathF.Sin(place.Free), angle = MathF.Atan2(vy, vx);
                    if (style.Lines > 0 && clear[at] > .25f)
                    {
                        var q = MathF.Cos(way[at] - angle) >= 0 ? way[at] : way[at] + MathF.PI;
                        var much = style.Lines * free * Math.Min(1, (clear[at] - .25f) * 2.5f);
                        angle = MathF.Atan2(MathF.Sin(angle) * (1 - much) + MathF.Sin(q) * much, MathF.Cos(angle) * (1 - much) + MathF.Cos(q) * much);
                    }
                    float size = style.Size * place.Size, turn = place.Turn, first = 0;
                    var name = kind;
                    if (thin[at])
                    {
                        size *= .62f;
                        if (clearThin[at] > .2f)
                        {
                            float q = wayThin[at], ax = ix - Pad - w / 2f, ay = iy - Pad - h / 2f;
                            angle = MathF.Cos(q) * (ax * .5f + gx[at] * 9) + MathF.Sin(q) * (ay * .5f + gy[at] * 9) >= 0 ? q : q + MathF.PI;
                            turn *= .4f;
                        }
                    }
                    if (kind == "mix")
                    {
                        var (hue, full, bright) = Hue(kindColour[0][at], kindColour[1][at], kindColour[2][at]);
                        name = (hue < 62 || hue > 330) && full > .55f && bright > 70 ? "maple" : "long";
                        first = name == "maple" ? 60 : 0;
                    }
                    var leaf = art[name][place.Variant];
                    var lies = angle + turn * style.Turn;
                    var ok = Fits(near, bw, bh, leaf, X, Y, lies, size);
                    if (ok < .62f) { lies = angle; size *= .8f; ok = Fits(near, bw, bh, leaf, X, Y, lies, size); }
                    if (ok < (thin[at] ? .5f : .42f)) continue;
                    sprigs.Add(new(rank[at] + place.Order * 8 + first, X, Y, lies, size, place.Variant, smooth[0][at] * tone, smooth[1][at] * tone, smooth[2][at] * tone, name));
                }
        foreach (var sprig in sprigs.OrderBy(sprig => sprig.Order)) Stamp(canvas, W, H, art[sprig.Kind][sprig.Variant], sprig.X, sprig.Y, sprig.Angle, sprig.Size, sprig.R, sprig.G, sprig.B, blade ? .25f : .50f);
        if (guide is null && kind is "blade" or "round" or "long") Blossoms(art, canvas, around, w, h);
        return Finish(canvas, mask, colour, w, h);
    }

    /// <summary>Small spots in a colour no leaf has.</summary>
    private static void Blossoms(Art art, float[] canvas, byte[] around, int w, int h)
    {
        int bw = w + 2 * Pad;
        var spots = new bool[w * h];
        for (var i = 0; i < spots.Length; i++)
        {
            var at = ((i / w + Pad) * bw + i % w + Pad) * 4;
            if (around[at + 3] == 0) continue;
            var (hue, full, light) = Hue(around[at], around[at + 1], around[at + 2]);
            spots[i] = full > .45f && light > 95 && (hue < 38 || hue > 250) || full < .18f && light > 165;
        }
        var number = 0;
        foreach (var part in Parts(spots, w, h, corners: false))
        {
            number++;
            if (part.Count is < 2 or > 60) continue;
            part.Sort();
            float r = 0, g = 0, b = 0;
            foreach (var i in part) { var at = ((i / w + Pad) * bw + i % w + Pad) * 4; r += around[at]; g += around[at + 1]; b += around[at + 2]; }
            var many = Math.Max(1, (int)MathF.Round(part.Count / 9f));
            for (var t = 0; t < many; t++)
            {
                var one = part[(int)((t + .5f) * part.Count / many)];
                float x = part.Count < 14 ? (float)part.Average(i => i % w) + .5f : one % w + .5f, y = part.Count < 14 ? (float)part.Average(i => i / w) + .5f : one / w + .5f;
                Stamp(canvas, w * Z, h * Z, art["flower"][(number + t) % Variants], x, y, number * 1.7f % 6.28f, Math.Min(5.2f, 1.9f * MathF.Sqrt(Math.Min(part.Count, 9)) + 1.2f) * 1.9f, r / part.Count * 1.05f, g / part.Count * 1.05f, b / part.Count * 1.05f, .35f);
            }
        }
    }

    /// <summary>Nothing far outside the game's own outline, and on average the game's own colours.</summary>
    private static byte[] Finish(float[] canvas, float[] mask, float[][] colour, int w, int h)
    {
        int bw = w + 2 * Pad, W = w * Z;
        float[] far = new float[w * h], own = new float[w * h];
        for (var y = 0; y < h; y++)
            for (var x = 0; x < w; x++)
            {
                own[y * w + x] = mask[(y + Pad) * bw + x + Pad];
                var best = own[y * w + x] > 0 ? 0f : 5f;
                for (var dy = -4; dy <= 4 && best > 0; dy++) for (var dx = -4; dx <= 4; dx++) if (mask[(y + Pad + dy) * bw + x + Pad + dx] > 0) best = Math.Min(best, MathF.Sqrt(dx * dx + dy * dy));
                far[y * w + x] = best;
            }
        var sums = new[] { new float[w * h], new float[w * h], new float[w * h] };
        var count = new float[w * h];
        for (var i = 0; i < canvas.Length / 4; i++)
        {
            int x = i % W, y = i / W, dot = y / Z * w + x / Z;
            canvas[i * 4 + 3] = canvas[i * 4 + 3] > .5f && Between(far, w, h, x, y) < 1.5f ? 1 : 0;
            if (canvas[i * 4 + 3] == 0) continue;
            count[dot]++;
            for (var k = 0; k < 3; k++) sums[k][dot] += canvas[i * 4 + k];
        }
        var both = new float[w * h];
        for (var i = 0; i < both.Length; i++) both[i] = own[i] > 0 && count[i] > .3f * Z * Z ? 1 : 0;
        for (var k = 0; k < 3; k++)
        {
            var wanted = new float[w * h];
            for (var y = 0; y < h; y++) for (var x = 0; x < w; x++) wanted[y * w + x] = colour[k][(y + Pad) * bw + x + Pad];
            for (var i = 0; i < both.Length; i++) sums[k][i] /= Math.Max(count[i], .1f);
            float[] want = Within(wanted, both, w, h, 1.6f), have = Within(sums[k], both, w, h, 1.6f);
            for (var i = 0; i < want.Length; i++) want[i] = Math.Clamp(want[i] / Math.Max(have[i], 4), .5f, 2.2f);
            for (var i = 0; i < canvas.Length / 4; i++) canvas[i * 4 + k] *= Between(want, w, h, i % W, i / W);
        }
        return Close(canvas.Length / 4, i => canvas[i * 4 + 3], (i, k) => canvas[i * 4 + k]);
    }
}
