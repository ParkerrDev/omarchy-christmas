#version 440
// Frost creeping in from the screen corners while the user is away.
// Adapted from Frostline's FROST_FS, Copyright (c) 2026 Yorben Vander Sleyen,
// MIT License (see ../LICENSES/Frostline.txt). Softened for a calmer look.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 res;       // item size, logical px
    float amount;   // 0..1
    float time;     // seconds, wrapped
};

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1.0, 0.0)), u.x),
               mix(hash12(i + vec2(0.0, 1.0)), hash12(i + vec2(1.0, 1.0)), u.x), u.y);
}
float fbm(vec2 p) {
    float a = 0.5, s = 0.0;
    for (int i = 0; i < 5; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(17.1, 9.2); a *= 0.5; }
    return s;
}

void main() {
    vec2 p = qt_TexCoord0 * res;
    float m = min(res.x, res.y);
    vec2 c = vec2(p.x < res.x * 0.5 ? 0.0 : res.x, p.y < res.y * 0.5 ? 0.0 : res.y);
    vec2 v = p - c;
    float r = length(v) / m;
    vec2 q = min(p, res - p) / m;
    float edgeD = min(q.x, q.y);
    float reach = amount * 0.32;
    // Cheap reject before the noise: far from every corner and edge.
    if (r > reach + 0.08 && edgeD > amount * 0.035 + 0.03) { fragColor = vec4(0.0); return; }
    float n = fbm(p / 85.0);
    float rr = r + (n - 0.5) * 0.14;
    float cornerMask = 1.0 - smoothstep(reach * 0.62, reach, rr);
    float edgeReach = amount * 0.03;
    float edgeMask = 1.0 - smoothstep(edgeReach * 0.3, edgeReach + 0.004, edgeD + (n - 0.5) * 0.025);
    float mask = max(cornerMask, edgeMask * 0.8);
    if (mask <= 0.002) { fragColor = vec4(0.0); return; }

    // Ice needles radiating from the corner, feathery dendrites, fine detail.
    float ang = atan(v.y, v.x);
    float lr = log(length(v) + 12.0);
    float nd = vnoise(vec2(ang * 34.0, lr * 2.2)) * 0.65 + vnoise(vec2(ang * 90.0, lr * 5.0)) * 0.35;
    float needles = pow(1.0 - abs(nd * 2.0 - 1.0), 12.0);
    vec2 wp = p / 26.0 + vec2(fbm(p / 64.0), fbm(p / 64.0 + 7.3)) * 2.2;
    float f = fbm(wp);
    float feathers = pow(1.0 - abs(f * 2.0 - 1.0), 11.0);
    float fine = pow(1.0 - abs(vnoise(p / 2.6 + f * 3.0) * 2.0 - 1.0), 16.0);
    float dense = 1.0 - smoothstep(0.0, max(reach, 0.001), rr);
    float haze = 0.04 + 0.16 * dense * dense;
    float a = mask * (haze + 0.38 * feathers + 0.28 * needles * (0.3 + dense) + 0.10 * fine);
    vec3 col = mix(vec3(0.78, 0.89, 1.0), vec3(1.0), clamp(feathers + needles * 0.6 + fine, 0.0, 1.0));
    float g = hash12(floor(p / 2.5));
    float glint = step(0.994, g) * pow(max(0.0, sin(time * (0.8 + g * 2.0) + g * 40.0)), 16.0) * mask;
    col += glint * 1.2;
    a = clamp(a + glint * 0.5, 0.0, 0.6);
    fragColor = vec4(min(col, vec3(1.0)) * a, a) * qt_Opacity;
}
