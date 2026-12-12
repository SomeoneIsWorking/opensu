#version 450
// A fixed, adjustable GPU cost: `load` iterations of arithmetic per pixel, fed by the pixel and the
// time so the compiler cannot fold it, and a moving picture so a compositor cannot skip frames.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

layout(push_constant) uniform Push {
    float time;
    uint load;
    float width;
    float height;
} push;

void main() {
    vec2 p = uv * vec2(push.width / push.height, 1.0) * 3.0;
    vec3 c = vec3(0.0);
    float t = push.time;
    for (uint i = 0u; i < push.load; i++) {
        float f = float(i) * 0.013;
        p = vec2(p.x * cos(f + t * 0.1) - p.y * sin(f), p.x * sin(f) + p.y * cos(f + t * 0.1));
        c += 0.5 + 0.5 * cos(vec3(0.0, 2.0, 4.0) + p.xyx + t);
        p = fract(p * 1.01) * 2.0 - 1.0;
    }
    color = vec4(c / max(float(push.load), 1.0), 1.0);
}
