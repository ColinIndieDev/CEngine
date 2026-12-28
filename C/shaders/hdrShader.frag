#version 450
layout (location = 0) out vec4 outColor;

layout (location = 0) in vec2 inUv;

layout (set = 0, binding = 1) uniform sampler2D uHdrBuffer;
layout (set = 0, binding = 3) uniform sampler2D uOcclusionBuffer;

layout (set = 1, binding = 2) uniform UBO {
    mat4 projection;
    mat4 view;
    vec3 viewPos;
    vec3 lightDir;
} ubo;

// from texture srgb to swapchain image unorm
vec3 toSrgb(vec3 c) {
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

// I know it is risky when i change sth in sunShader, this will not be changed but cannot care less
#define DISTANCE 500.0
vec3 computeGodray(sampler2D samp) {
    const int samples = 130;
    const float decay = 0.96;
    const float density = 0.9;
    const float weight = 0.5;
    const float godrayExposure = 0.3;

    vec3 toSun = normalize(-ubo.lightDir);
    vec3 sunCenter = ubo.viewPos + toSun * DISTANCE;
    vec4 clip = ubo.projection * ubo.view * vec4(sunCenter, 1.0);
    if (clip.w <= 0.0) {
        return vec3(0.0);
    }
    vec2 ndc = clip.xy / clip.w;
    vec2 lightScreenPos = (ndc + 1.0) * 0.5;

    vec2 localUv = inUv;
    vec2 direction = inUv - lightScreenPos;
    direction *= 1.0 / float(samples) * density;

    float illuminationDecay = 1.0;
    vec3 result = texture(samp, inUv).rgb;
    for (int i = 0; i < samples; ++i) {
        localUv -= direction;
        if (localUv.x < 0.0 || localUv.x > 1.0 || localUv.y < 0.0 || localUv.y > 1.0) break;
        vec3 texSample = texture(samp, localUv).rgb;
        texSample *= illuminationDecay * weight;
        result += texSample;
        illuminationDecay *= decay;
    }
    return result * godrayExposure;
}

vec3 acesFilm(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;

    return clamp(
        (x * (a * x + b)) /
        (x * (c * x + d) + e),
        0.0,
        1.0
    );
}

void main() {
    vec4 color = texture(uHdrBuffer, inUv);
    color += vec4(computeGodray(uOcclusionBuffer), 0);
    const float exposure = 2.0;
    vec3 result = acesFilm(color.rgb * exposure);

    outColor = vec4(toSrgb(result), 1.0);
}
