/* Wind in the treetops: runs over the finished picture, after the sunlight. Every dot of a treetop (bof4_light.cpp says where
 * they are) takes the colour from a little beside it, further up more than further down. Roofs, walls and people stay still. */
const char kWind[] = R"GLSL(
vec3 place(vec2 uv, float sz) {
    vec4 v = vec4((uv.x - u_proj.y) * u_proj.w * u_proj.x * sz, -(uv.y - u_proj.z) * u_proj.x * sz, sz, 1.0);
    return vec3(dot(u_place0, v), dot(u_place1, v), dot(u_place2, v));
}
mat3 g_back;
vec3 g_eye;
vec2 seen(vec3 p) { vec3 v = g_back * (p - g_eye); return vec2(v.x / (v.z * u_proj.x * u_proj.w) + u_proj.y, u_proj.z - v.y / (v.z * u_proj.x)); }
/* the place of a dot; w: how far over the lowest leaves, or less than 0 where there are none */
vec4 leaves(vec2 uv) {
    float sz = texture(u_depth, uv).r;
    if (sz <= 0.0 || texture(u_mask, uv).r < 0.5 || uv.x < 0.0 || uv.x > 1.0) return vec4(0.0, 0.0, 0.0, -2.0);
    vec3 p = place(uv, sz);
    vec2 c = texelFetch(u_open, ivec2(clamp((p.xy + 64.0) / 128.0, 0.0, 255.0)), 0).rg;
    float tops = floor(c.r * 255.0 + 0.5), high = (floor(tops * 0.5) - 32.0) * 16.0;
    return vec4(p, c.g > 0.5 && mod(tops, 2.0) > 0.5 && p.z > high - 6.0 ? max(p.z - high, 0.0) : -1.0);
}
vec2 moved(vec4 p) {
    float t = u_time, along = dot(p.xy, vec2(0.35, -0.22)) / 128.0;
    float gust = 0.55 + 0.45 * sin(t * 0.43 - along * 0.6), swing = sin(t * 1.9 - along * 2.1) + 0.45 * sin(t * 3.3 + dot(p.xy, vec2(1.7, 2.9)) / 128.0);
    vec2 far = vec2(0.8, -0.6) * 2.6 * (0.35 + gust * (0.6 + swing)) * (0.7 + min(p.w / 90.0, 1.0));
    far += gust * 1.1 * vec2(sin(t * 5.1 + dot(p.xy, vec2(0.21, 0.13))), cos(t * 4.3 + dot(p.xy, vec2(0.11, -0.19))));
    return seen(p.xyz + vec3(far, 0.0)) - seen(p.xyz);
}

void main() {
    o = vec4(texture(u_tex, v_uv).rgb, 1.0);
    if (u_sun.w < 0.5) return;
    vec4 p = leaves(v_uv);
    if (p.w < -1.5) return;
    g_eye = vec3(u_place0.w, u_place1.w, u_place2.w);
    g_back = inverse(transpose(mat3(u_place0.xyz, u_place1.xyz, u_place2.xyz)));
    vec2 from = v_uv - moved(p);
    vec4 there = leaves(from);
    if (there.w < 0.0) return;
    if (p.w < 0.0) { from = v_uv - moved(there); if (leaves(from).w < 0.0) return; }        /* beside the treetop: as far as its leaves move */
    o.rgb = texture(u_tex, from).rgb;
}
)GLSL";
