#version 450
layout (location = 0) out vec4 outOcclusion;

layout (location = 0) in vec2 inUv;

void main() {
    float d     = length(inUv - 0.5) * 2.0;
    float glow  = smoothstep(1.0, 0.0, d);
    float alpha = glow;

    if (alpha < 0.8) {
        outOcclusion = vec4(0);
        return;
    }
    // Some yellowish color for the godrays
    outOcclusion = vec4(1, 1, 0.67, 1);
}
