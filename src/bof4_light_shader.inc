/* Sunlight and shadows: runs over the finished picture, with the distance of every dot (bof4_light.cpp gives it the sun and the camera). */
/* Where people are in the picture: each is an upright card that faces the camera, a little before the place they stand on. */
const char kPeople[] = R"GLSL(
int g_people = 0;
void people() { g_people = int(texelFetch(u_who, ivec2(0), 0).x); }
vec4 who(int i) { return texelFetch(u_who, ivec2(i + 1, 0), 0); }
/* 1: this dot belongs to one of them */
float person(vec2 uv, float sz) {
    vec3 eye = vec3(u_place0.w, u_place1.w, u_place2.w), way = vec3(u_place0.z, u_place1.z, u_place2.z) + vec3(u_place0.x, u_place1.x, u_place2.x) * (uv.x - u_proj.y) * u_proj.w * u_proj.x - vec3(u_place0.y, u_place1.y, u_place2.y) * (uv.y - u_proj.z) * u_proj.x;
    vec2 right = normalize(vec2(u_place0.x, u_place1.x)), on = vec2(-right.y, right.x);
    vec3 p = eye + way * sz;
    vec2 up = vec2(0.0, sign(-u_place2.y) * 0.34 / 240.0);       /* a third of a dot of the old picture. The ground and roofs get farther away upwards, someone who stands there does not */
    float above = texture(u_depth, uv + up).r - sz, below = sz - texture(u_depth, uv - up).r;
    if (min(above, below) > 0.2 && max(above, below) < 12.0) return 0.0;
    for (int i = 0; i < g_people; ++i) {
        vec4 w = who(i);
        if (p.z - w.z > 3.4 * abs(w.w) + 12.0) continue;       /* a roof over somebody's head */
        if (abs(w.w) < 1.0 || abs(dot(p.xy - w.xy, right)) > abs(w.w) * 1.2 || abs(p.z - w.z) < 3.0) continue;        /* at the height of the feet it can just as well be the ground */
        if (abs(dot(w.xy - eye.xy, on) / dot(way.xy, on) - 40.0 - sz) < 12.0 + 0.6 * max(u_sun.w - 1.0, 0.0)) return 1.0;       /* w - 1: how far the camera went since the last picture */
    }
    return 0.0;
}
/* Water behind the map: where the map has no more squares there is one plain colour behind it. True for that, with its place on the map. */
float watery(vec3 c) { return smoothstep(0.05, 0.14, min(c.g, c.b) - c.r) * smoothstep(-0.22, -0.12, c.b - c.g); }
bool sea(vec2 uv, vec3 c, out vec3 p) {
    vec3 eye = vec3(u_place0.w, u_place1.w, u_place2.w), way = vec3(u_place0.z, u_place1.z, u_place2.z) + vec3(u_place0.x, u_place1.x, u_place2.x) * (uv.x - u_proj.y) * u_proj.w * u_proj.x - vec3(u_place0.y, u_place1.y, u_place2.y) * (uv.y - u_proj.z) * u_proj.x;
    p = eye - way * eye.z / min(way.z, -1e-4);
    if (way.z > -1e-3 || watery(c) < 0.5) return false;
    float same = 0.0;
    for (int i = 0; i < 12; ++i) {                    /* a sky has shades, a window or a bar in it is small */
        float a = float(i) * 2.3999632, r = 0.10 * sqrt((float(i) + 0.5) / 12.0);
        vec2 off = r * vec2(cos(a) / u_proj.w, sin(a)), at = uv + off;
        if (at.x < 0.0 || at.x > 1.0) at.x = uv.x - off.x;
        if (at.y < 0.0 || at.y > 1.0) at.y = uv.y - off.y;
        if (texture(u_mask, at).r > 0.5) continue;
        vec3 d = abs(texture(u_tex, at).rgb - c);
        if (max(d.r, max(d.g, d.b)) > 0.02) return false;
        same += 1.0;
    }
    return same > 2.0;
}
const float SEA = 254.0 / 255.0;      /* one pass tells the next: this is such water */
)GLSL";
const char kSun[] = R"GLSL(
vec3 place(vec2 uv, float sz) {
    vec4 v = vec4((uv.x - u_proj.y) * u_proj.w * u_proj.x * sz, -(uv.y - u_proj.z) * u_proj.x * sz, sz, 1.0);
    return vec3(dot(u_place0, v), dot(u_place1, v), dot(u_place2, v));
}
const float AWAY = 0.20;              /* how much light a side has that is turned away from the sun */
const float U = 2.0;                  /* the distance counts in the game's own units, a place on the map in halves of them */
float far(vec2 uv) { return texture(u_depth, uv).r; }
float noise(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
vec3 to_sun(vec3 p) { vec4 q = vec4(p, 1.0); return vec3(dot(u_shade0, q), dot(u_shade1, q), dot(u_shade2, q)); }
/* how 1 / distance changes over seven dots, from this side or from that one: the likely one, and the other one */
vec2 slope_(vec2 uv, vec2 step_, float i0, float dots) {
    float a = far(uv + step_ * dots), b = far(uv - step_ * dots);
    float up = a > 0.0 ? 1.0 / a - i0 : 9.0, down = b > 0.0 ? i0 - 1.0 / b : 9.0;
    return (abs(up - down) < i0 * 0.004 ? vec2(0.5 * (up + down)) : abs(up) < abs(down) ? vec2(up, down) : vec2(down, up)) * 7.0 / dots;
}
vec2 slope(vec2 uv, vec2 step_, float i0) {
    vec2 wide = slope_(uv, step_, i0, 7.0), close = slope_(uv, step_, i0, 2.0);
    return abs(wide.x) > abs(close.x) * 2.5 + i0 * 0.02 ? close.xx : wide;         /* a strip narrower than that, with other things on both sides */
}
void main() {
    vec3 c = texture(u_tex, v_uv).rgb;
    float sz = far(v_uv), drawn = texture(u_mask, v_uv).r;
    vec2 dx = vec2(u_rcp.x, 0.0), dy = vec2(0.0, u_rcp.y);
    /* A dot at the rim of a figure is a mix of it and what lies behind, and the two get different light: take the colour from further in. */
    if (u_sun.w > 0.5 && drawn > 0.5) {
        float gap = 40.0 * U;
        vec4 off = step(vec4(gap), abs(vec4(far(v_uv + dx), far(v_uv - dx), far(v_uv + dy), far(v_uv - dy)) - sz));
        vec2 in_ = (off.xy == vec2(1.0) ? 0.0 : off.y - off.x) * dx + (off.zw == vec2(1.0) ? 0.0 : off.w - off.z) * dy;
        if (in_ != vec2(0.0) && abs(far(v_uv + in_) - sz) < gap && texture(u_mask, v_uv + in_).r > 0.5) c = texture(u_tex, v_uv + in_).rgb;
    }
    vec3 water;
    bool behind = sz <= 0.0 || drawn < 0.5, sea_ = u_sun.w > 0.5 && behind && (sea(v_uv, c, water) || abs(texture(u_tex, v_uv).a - SEA) < 0.001);
    if (u_sun.w < 0.5 || (behind && !sea_)) { o = vec4(c, 1.0); return; }
    if (sea_) sz = length(water - vec3(u_place0.w, u_place1.w, u_place2.w)) / length(place(v_uv, 1.0) - place(v_uv, 0.0));
    vec3 p = place(v_uv, sz), eye = vec3(u_place0.w, u_place1.w, u_place2.w);
    /* the slope here: over a stretch, because the distances can come in coarser steps than the dots of the window. For a flat piece 1 / distance is a straight line. */
    float i0 = 1.0 / sz, r0 = far(v_uv + dx * 7.0), l0 = far(v_uv - dx * 7.0);
    vec2 sx = slope(v_uv, dx, i0), sy = slope(v_uv, dy, i0);
    vec3 n, up = vec3(0.0, 0.0, 1.0);
    float ground = -1.0;
    for (int i = 3; i >= 0; --i) {
        float x = i % 2 == 0 ? sx.x : sx.y, y = i < 2 ? sy.x : sy.y;
        n = sea_ || max(abs(x), abs(y)) > 1.0 ? up : normalize(cross(place(v_uv + dy * 7.0, 1.0 / (i0 + y)) - p, place(v_uv + dx * 7.0, 1.0 / (i0 + x)) - p));      /* a gap too small to tell: ground */
        if (i == 0 || max(abs(x), abs(y)) < i0 * 0.05) ground = max(ground, n.z);         /* at the foot of a wall a dot can be both */
    }
    people();
    float flat_ = person(v_uv, sz);
    float open_ = sea_ ? 1.0 : texture(u_open, (p.xy + 64.0) / 32768.0).g;
    if (sea_) flat_ = 0.0;
    float per = 1.0 / length(u_shade2.xyz), a = noise(gl_FragCoord.xy) * 6.2831853;

    vec3 s = to_sun(p + vec3(normalize(u_sun.xy), 0.0) * 5.0 * smoothstep(0.6, 0.9, ground));     /* right at the foot of a wall the ground is behind it, but by less than "near" */
    vec2 wide = vec2(length(u_shade0.xyz), length(u_shade1.xyz)) * mix(6.0, 26.0, flat_);
    float towards = dot(n, -u_sun.xyz);
    float light = 0.0, near = mix(9.0 / pow(clamp(towards, 0.12, 1.0), 1.5), 9.0, smoothstep(0.6, 0.9, ground));      /* the more the sun only grazes a piece, the more room it needs before it shades itself: there a small dent throws a long shadow */
    for (int i = 0; i < 24; ++i) {
        float r = sqrt((float(i) + 0.5) / 24.0), t = float(i) * 2.3999632 + a;
        float behind = (s.z - texture(u_sunmap, s.xy + r * wide * vec2(cos(t), sin(t))).r) * per;
        light += mix(max(1.0 - smoothstep(near, near * 3.0 - 17.5, behind), smoothstep(1150.0, 1500.0, behind)), max(exp(-max(behind - 6.0, 0.0) * 0.012), smoothstep(1150.0, 1500.0, behind)), flat_);
    }
    light /= 24.0;
    /* characters are not in the sun's picture: each stands as an upright card that is turned to the sun, in the shape it has on the screen */
    if (flat_ < 0.5 && light > 0.01) {
        mat3 back = inverse(transpose(mat3(u_place0.xyz, u_place1.xyz, u_place2.xyz)));
        vec2 away = normalize(u_sun.xy), side = vec2(-away.y, away.x);
        vec2 right = normalize(vec2(u_place0.x, u_place1.x));
        if (dot(side, right) < 0.0) side = -side;
        for (int i = 0; i < g_people; ++i) {
            vec4 w = who(i);
            if (w.w < 1.0) continue;                      /* w: how wide they are to one side; less than 0 for those without a shadow */
            vec2 d = p.xy - w.xy;
            float t = dot(d, away) / length(u_sun.xy), u = dot(d, side), h = p.z - w.z - u_sun.z * t;
            if (t < 0.0 || h > 170.0 || abs(u) > w.w * 1.15 || h < -20.0) continue;
            float hit = 0.0, soft = 1.0 + t * 0.03;
            for (int k = 0; k < 8; ++k) {
                float r = sqrt((float(k) + 0.5) / 8.0) * soft * 3.0, g = float(k) * 2.3999632 + a;
                vec3 at = vec3(w.xy + right * (u + r * cos(g)), w.z + max(h, 0.0) + r * sin(g));
                vec3 v = back * (at - eye);
                vec2 uv = vec2(v.x / (v.z * u_proj.x * u_proj.w) + u_proj.y, u_proj.z - v.y / (v.z * u_proj.x));
                float z = far(uv);
                hit += smoothstep(48.0 * U, 26.0 * U, abs(v.z - 20.0 * U - z)) * step(w.z + 4.0, place(uv, z).z);      /* a rider and a horse are two pictures, not quite at the same place */
            }
            light *= 1.0 - hit / 8.0 * smoothstep(w.w * 1.15, w.w * 0.85, abs(u));        /* who stands close by has a shadow of their own */
        }
    }
    float nl = mix(clamp(towards * 1.25, 0.0, 1.0), 0.82, flat_);
    light = max(light * mix(0.35, 1.0, nl), 0.14 * flat_);          /* people in the shade stay easy to see */
    /* A side turned away from the sun gets none, whatever stands before it: one even tone, no shadows. The sun's picture can't tell: a thin piece lets it through, a thick one doesn't, and that made triangles on rocks. */
    light = mix(AWAY, light, max(smoothstep(0.0, 0.22, towards), flat_));

    /* where two things meet it is darker */
    float dark = 0.0, reach = 70.0, uvr = reach * U / (sz * u_proj.x);
    for (int i = 0; i < 12; ++i) {
        float r = (float(i) + 0.5) / 12.0, t = float(i) * 2.3999632 + a;
        vec2 uv = v_uv + r * uvr * vec2(cos(t) / u_proj.w, sin(t));
        float z = far(uv);
        if (z <= 0.0) continue;
        vec3 d = place(uv, z) - p;
        float l = length(d) + 0.01;
        dark += max(0.0, dot(n, d) / l - 0.12) * smoothstep(1.6, 0.4, l / reach);
    }
    dark = clamp(1.0 - (1.0 - flat_) * dark / 12.0 * 2.2, 0.35, 1.0);

    /* light in the air */
    vec3 way = normalize(eye - p);
    float air = 0.0, span = 900.0, step_ = span / 20.0, begin = noise(gl_FragCoord.yx + 17.0);
    for (int i = 0; i < 20; ++i) {
        vec3 at = p + way * (float(i) + begin) * step_;
        vec3 m = to_sun(at);
        float behind = (m.z - texture(u_sunmap, m.xy).r) * per;
        air += max(step(behind, 20.0), smoothstep(1150.0, 1500.0, behind)) * exp(-float(i) * 0.05);
    }
    air /= 12.6;

    vec3 l = pow(c, vec3(2.2));
    vec3 sun = vec3(1.40, 1.17, 0.84), sky = vec3(0.17, 0.24, 0.39);
    vec3 inside = l * mix(1.0, dark, 0.75);      /* no sun here: only darker in the corners */
    l *= sky * dark + sun * light * mix(1.0, dark, 0.5);
    l += vec3(1.0, 0.84, 0.56) * 0.014 * air * air * smoothstep(0.02, 0.30, max(c.r, max(c.g, c.b)));      /* the black rim of a map stays black */
    l *= 1.12;
    l = l * (1.0 + l * 0.10) / (1.0 + 0.55 * l);
    l = mix(inside, l, open_);
    o = vec4(pow(clamp(l, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
)GLSL";
