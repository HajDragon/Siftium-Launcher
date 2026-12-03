#version 440
// Liquid glass: a rounded slab that refracts, frosts and lights what is
// behind it. Compile with: qsb --glsl "100es,120,150" --hlsl 50 --msl 12
//                              -o glass.frag.qsb glass.frag

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;      // item size in pixels
    float radius;   // corner radius
    float bevel;    // width of the curved, refracting rim
    float strength; // how far the rim bends the background, in pixels
    float frost;    // blur radius in pixels
    vec4 tint;      // colour mixed over the glass, alpha = amount
};

layout(binding = 1) uniform sampler2D source;

float roundBox(vec2 p, vec2 halfSize, float r)
{
    vec2 q = abs(p) - halfSize + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

void main()
{
    vec2 halfSize = size * 0.5;
    vec2 p = qt_TexCoord0 * size - halfSize;
    float d = roundBox(p, halfSize, radius);
    if (d > 0.5) {
        fragColor = vec4(0.0);
        return;
    }

    // Outward normal of the slab's edge.
    vec2 e = vec2(1.0, 0.0);
    vec2 n = normalize(vec2(roundBox(p + e.xy, halfSize, radius) - roundBox(p - e.xy, halfSize, radius),
                            roundBox(p + e.yx, halfSize, radius) - roundBox(p - e.yx, halfSize, radius)) + 1e-5);

    // 0 in the flat middle, 1 at the very edge: the curved rim bends light inward.
    float rim = clamp(1.0 + d / bevel, 0.0, 1.0);
    float bend = rim * rim * rim * strength;
    vec2 uv = qt_TexCoord0 - n * bend / size;

    // Frosted interior: a small disc blur.
    vec3 c = vec3(0.0);
    float total = 0.0;
    for (int i = -3; i <= 3; ++i) {
        for (int j = -3; j <= 3; ++j) {
            vec2 o = vec2(float(i), float(j));
            float w = exp(-dot(o, o) / 6.0);
            c += texture(source, uv + o * (frost / 3.0) / size).rgb * w;
            total += w;
        }
    }
    c /= total;

    // A hint of dispersion where the rim bends the most.
    float split = rim * rim * 0.006;
    c.r = mix(c.r, texture(source, uv - n * split).r, rim);
    c.b = mix(c.b, texture(source, uv + n * split).b, rim);

    // Tint, then light: a bright rim facing the top-left light, a soft
    // sheen near the top and a faint dark inner edge for depth.
    c = mix(c, tint.rgb, tint.a);
    vec2 light = normalize(vec2(-0.55, -0.85));
    float edge = smoothstep(-4.5, 0.0, d);
    float glow = smoothstep(-bevel, 0.0, d);
    float facing = max(dot(n, light), 0.0);
    c += edge * (0.10 + 0.75 * facing);
    c += edge * 0.25 * max(dot(n, -light), 0.0);
    c += glow * glow * 0.10 * facing;
    float sheen = (1.0 - qt_TexCoord0.y) * 0.06 * (1.0 - rim);
    c += sheen;
    c *= 1.0 - 0.10 * smoothstep(-bevel * 0.6, -bevel * 0.1, d) * (1.0 - edge);

    float alpha = 1.0 - smoothstep(-0.5, 0.5, d);
    fragColor = vec4(c, 1.0) * alpha * qt_Opacity;
}
