#version 450

#extension GL_EXT_nonuniform_qualifier : require

layout (location = 0) out vec4 outColor;
layout (location = 1) out vec4 outOcclusion;

layout (location = 0) in vec2 inUv;
layout (location = 1) in flat uint inSamplerIdx;
layout (location = 2) in vec3 inFragPos;
layout (location = 3) in vec3 inNormal;
layout (location = 4) in flat uint inSamplerNormalIdx;
layout (location = 5) in vec3 inT;
layout (location = 6) in vec3 inB;
layout (location = 7) in vec3 inN;

layout (set = 0, binding = 2) uniform sampler2DArrayShadow uShadowMap;
layout (set = 0, binding = 4) uniform sampler2D uSamplers[];

struct DirLight {
    vec3 dir;
    vec3 ambient;
    vec3 diff;
    vec3 spec;
};

layout (set = 1, binding = 0) uniform UBO {
    DirLight dirLight; 
    vec3 viewPos;
    float specStrength;

    mat4 view;
    float cascadePlaneDistanes[16];
    float farPlane;
    int nCascades;
} ubo;

layout (set = 1, binding = 1) uniform LightSpaceUBO {
    mat4 lsMatrices[16];
} lsUbo;

vec3 toLinear(vec3 srgb) {
    bvec3 cutoff = lessThan(srgb, vec3(0.04045));
    vec3 higher = pow((srgb + vec3(0.055)) / vec3(1.055), vec3(2.4));
    vec3 lower  = srgb / vec3(12.92);
    return mix(higher, lower, cutoff);
}

const vec2 poissonDisk[12] = vec2[](
    vec2(-0.94201624, -0.39906216),
    vec2( 0.94558609, -0.76890725),
    vec2(-0.094184101,-0.92938870),
    vec2( 0.34495938,  0.29387760),
    vec2(-0.91588581,  0.45771432),
    vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543,  0.27676845),
    vec2( 0.97480308,  0.26034433),
    vec2( 0.90638247, -0.42559391),
    vec2( 0.26877449, -0.26860061),
    vec2( 0.98877559, -0.11996341),
    vec2(-0.78048752,  0.22820008)
);

#define PCF_SAMPLES 12

float calculateShadow(vec3 lightDir) {
    vec4 vsFragPos = ubo.view * vec4(inFragPos, 1.0);
    float depthVal = abs(vsFragPos.z);

    int layer = ubo.nCascades;
    for (int i = 0; i < ubo.nCascades; ++i) {
        if (depthVal < ubo.cascadePlaneDistanes[i]) {
            layer = i;
            break;
        }
    }

    vec4 lsFragPos = lsUbo.lsMatrices[layer] * vec4(inFragPos, 1.0);
    if (lsFragPos.w <= 0) return 0.0;
    vec3 projCoords = lsFragPos.xyz / lsFragPos.w;
    projCoords.xy = projCoords.xy * 0.5 + 0.5;

    if (projCoords.z > 1.0 ||
        projCoords.z < 0.0 ||
        projCoords.x < 0.0 ||
        projCoords.x > 1.0 ||
        projCoords.y < 0.0 ||
        projCoords.y > 1.0) {
        return 0.0;
    }

    float curDepth = projCoords.z;

    if (curDepth > 1.0) {
        return 0.0;
    }

    vec3 normal = normalize(inNormal);

    float NdotL = max(dot(normal, lightDir), 0.0);
    float normalBias = 0.0005 * (1.0 - NdotL);

    vec3 biasedWPos = inFragPos + normal * normalBias;

    lsFragPos = lsUbo.lsMatrices[layer] * vec4(biasedWPos, 1.0);
    projCoords = lsFragPos.xyz / lsFragPos.w;
    projCoords.xy = projCoords.xy * 0.5 + 0.5;

    float depthBias = 0.0005 * (1.0 + 2.0 * (1.0 - NdotL));

    float referenceDepth = projCoords.z - depthBias;

    float visibility = 0.0;
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    for (int i = 0; i < PCF_SAMPLES; ++i) {
        vec2 off = poissonDisk[i] * texel * 1.5;
        vec2 sampleUv = projCoords.xy + off;

        visibility += texture(uShadowMap, vec4(sampleUv, layer, referenceDepth));
    }
    visibility /= float(PCF_SAMPLES);

    return 1.0 - visibility;
}

void main() {
    vec4 color = texture(uSamplers[inSamplerIdx], inUv);

    if (color.a < 0.1) discard;

    vec3 ambient = toLinear(ubo.dirLight.ambient) * vec3(color);
    vec3 lightDir = normalize(-ubo.dirLight.dir);
    vec3 normal = texture(uSamplers[inSamplerNormalIdx], inUv).xyz;
    normal = normal * 2.0 - 1.0;
    mat3 TBN = mat3(inT, inB, inN);
    normal = normalize(TBN * normal);
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = toLinear(ubo.dirLight.diff) * diff * vec3(color);
    vec3 viewDir = normalize(ubo.viewPos - inFragPos);
    vec3 reflectDir = reflect(-lightDir, normal);
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(normal, halfwayDir), 0.0), ubo.specStrength);
    vec3 specular = toLinear(ubo.dirLight.spec) * spec;

    float shadow = calculateShadow(lightDir);
    vec3 result = ambient + (1.0 - shadow) * (diffuse + specular);
    outColor = vec4(result, color.a);

    outOcclusion = vec4(0, 0, 0, 1);
}
