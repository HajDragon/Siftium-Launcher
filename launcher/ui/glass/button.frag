#version 440
// Liquid-glass pill button (after the Apple Tahoe style): clear glass that
// bends what is behind it at the rim, a specular line along the top and
// bottom edges, soft side shading and a glow that follows the pointer.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;
    float radius;
    float bevel;
    float strength;
    float glow;      // 0..1 pointer glow amount
    vec2 glowPos;    // pointer position in pixels
    float hasSource; // 0 = no backdrop available, flat fallback
    vec4 tintA;      // left tint (alpha = amount)
    vec4 tintB;      // right tint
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
    float alpha = 1.0 - smoothstep(-0.5, 0.5, d);
    if (alpha <= 0.0) {
        fragColor = vec4(0.0);
        return;
    }

    vec2 e = vec2(1.0, 0.0);
    vec2 n = normalize(vec2(roundBox(p + e.xy, halfSize, radius) - roundBox(p - e.xy, halfSize, radius),
                            roundBox(p + e.yx, halfSize, radius) - roundBox(p - e.yx, halfSize, radius)) + 1e-5);

    // Circular falloff: full bend at the lip, none in the flat middle.
    float depth = clamp(-d / bevel, 0.0, 1.0);
    float edge = 1.0 - clamp(sqrt((2.0 - depth) * depth), 0.0, 1.0);
    vec2 uv = qt_TexCoord0 - n * edge * strength / size;

    vec3 c = vec3(0.12, 0.10, 0.18);
    if (hasSource > 0.5) {
        c = texture(source, uv).rgb;
        c = (c + texture(source, uv + vec2(1.5, 0.0) / size).rgb
               + texture(source, uv - vec2(1.5, 0.0) / size).rgb) / 3.0;
    }
    // Slight lift like clear glass, then the tint.
    c = c * 1.08 + 0.04;
    vec4 tint = mix(tintA, tintB, qt_TexCoord0.x);
    c = mix(c, tint.rgb, tint.a);

    // Specular rim on the top and bottom edges, shade on the sides.
    float band = smoothstep(-1.6, 0.0, d);
    float spec = pow(clamp((abs(n.y) - 0.35) / 0.65, 0.0, 1.0), 1.25) * band;
    float topBias = n.y < 0.0 ? 1.0 : 0.55;
    c += spec * 0.75 * topBias;
    float diffuse = pow(clamp((abs(n.y) - 0.2) / 0.8, 0.0, 1.0), 1.25) * 0.14 * (1.0 - clamp(-d / 6.0, 0.0, 1.0));
    c += diffuse;
    float side = pow(clamp((abs(n.x) - 0.6) / 0.4, 0.0, 1.0), 1.5) * smoothstep(-2.0, 0.0, d);
    c -= side * 0.18;

    // Pointer glow.
    float g = glow * smoothstep(0.0, 1.0, 1.0 - length(p + halfSize - glowPos) / (max(size.x, size.y) * 0.9));
    c += g * 0.22;

    fragColor = vec4(clamp(c, 0.0, 1.0), 1.0) * alpha * qt_Opacity;
}
