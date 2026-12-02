#version 440

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform Parameters {
    mat4 qt_Matrix;
    float qt_Opacity;
    float phase;
    float compact;
    vec2 viewport;
    vec4 backgroundColor;
    vec4 glowColor;
    float lightMode;
};

vec2 rotate(vec2 p, float angle)
{
    float c = cos(angle);
    float s = sin(angle);
    return vec2(c * p.x - s * p.y, s * p.x + c * p.y);
}

// Shaded cross section of an elliptical ribbon with a soft silhouette.
vec3 ribbon(vec3 scene, vec2 p, float radius, float width, float twist, vec3 tint)
{
    float angle = atan(p.y, p.x);
    float wave = angle * 3.0 + twist;
    float path = radius + 0.048 * sin(wave) + 0.021 * cos(angle * 5.0 - twist);
    float halfWidth = width * (0.68 + 0.32 * cos(angle * 2.0 + twist));
    float edge = (length(p) - path) / halfWidth;
    float across = clamp(edge, -1.0, 1.0);
    float aa = 1.5 / (viewport.y * halfWidth);
    float mask = 1.0 - smoothstep(1.0 - aa, 1.0 + aa, abs(edge));
    float light = 0.5 + 0.5 * cos(angle - twist * 0.55 + across * 1.6);
    float grain = 0.5 + 0.5 * cos(across * 41.0 + 2.0 * sin(wave));
    vec3 silk = mix(tint * 0.25, tint, 0.24 + 0.76 * light * light);
    silk += tint * (0.13 * grain * light + 0.27 * pow(1.0 - abs(across), 12.0));
    silk = mix(silk, vec3(0.97, 0.92, 1.0), 0.48 * pow(light, 10.0));
    float halo = exp(-3.2 * max(abs(edge) - 1.0, 0.0));
    vec3 haloColor = mix(scene + tint * 0.075, mix(scene, tint, 0.075), lightMode);
    return mix(mix(scene, haloColor, halo * light), silk, mask);
}

void main()
{
    vec2 center = mix(vec2(0.735, 0.50), vec2(0.5, 0.42), compact);
    float aspect = viewport.x / max(viewport.y, 1.0);
    float tight = 1.0 - smoothstep(1.7, 2.35, aspect);
    vec2 p = (uv - center) * vec2(aspect, 1.0);
    p *= mix(1.0 + 0.18 * tight, 0.87, compact);
    float drift = sin(phase);
    float sway = cos(phase);
    vec3 base = backgroundColor.rgb;
    vec3 scene = mix(base, glowColor.rgb, exp(-5.5 * dot(p, p)));
    vec2 glow = p - vec2(0.24, 0.18);
    scene = mix(scene, glowColor.rgb, 0.65 * exp(-11.0 * dot(glow, glow)));

    vec2 orbit = rotate(p, -0.47 + 0.13 * drift);
    vec2 farSide = rotate(p - vec2(0.036, -0.025), -0.66 + 0.11 * sway);
    scene = ribbon(scene, farSide * vec2(0.95, 1.9), 0.57, 0.093,
                   0.7 + 0.37 * drift, vec3(0.47, 0.34, 0.93));
    scene = ribbon(scene, orbit * vec2(1.08, 1.63), 0.49, 0.125,
                   2.1 + 0.44 * sway, vec3(0.73, 0.37, 0.94));
    vec2 nearSide = rotate(p + vec2(0.016, -0.048), 0.44 + 0.16 * drift);
    scene = ribbon(scene, nearSide * vec2(1.02, 1.92), 0.375, 0.065,
                   4.3 + 0.38 * sway, vec3(0.98, 0.52, 0.39));
    scene = ribbon(scene, orbit * vec2(1.19, 1.28), 0.34, 0.031,
                   5.8 + 0.44 * drift, vec3(0.47, 0.72, 0.99));

    // A restrained dot field stays behind the artwork and away from the copy.
    vec2 dots = fract(p * 34.0) - 0.5;
    float dotField = 1.0 - smoothstep(0.05, 0.15, length(dots));
    scene = mix(scene, mix(vec3(0.72, 0.77, 0.96), vec3(0.35, 0.44, 0.70), lightMode),
                0.15 * dotField * exp(-4.0 * dot(p, p)));
    float reveal = mix(smoothstep(0.32 + 0.17 * tight, 0.57 + 0.09 * tight, uv.x),
                       1.0 - smoothstep(0.61, 0.94, uv.y), compact);

    // Match the QML card radius without an offscreen layer or a second pass.
    vec2 bounds = viewport * 0.5;
    vec2 corner = abs(uv * viewport - bounds) - bounds + 22.0;
    float rounded = length(max(corner, vec2(0.0))) + min(max(corner.x, corner.y), 0.0) - 22.0;
    float alpha = (1.0 - smoothstep(-0.8, 0.5, rounded)) * qt_Opacity;
    fragColor = vec4(mix(base, scene, reveal) * alpha, alpha);
}
