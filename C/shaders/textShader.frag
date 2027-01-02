#version 450
layout (location = 0) out vec4 outColor;

layout (location = 0) in vec4 inColor;
layout (location = 1) in flat uint inIdx;
layout (location = 2) in vec2 inUv;

layout (set = 0, binding = 4) uniform sampler2D uSamplers[128];

void main() {
    vec4 sampled = vec4(1.0, 1.0, 1.0, texture(uSamplers[inIdx], inUv).r);

    outColor = sampled * inColor;
}
