#version 450

#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require

layout (location = 0) out vec4 outColor;
layout (location = 1) out flat uint outIdx;
layout (location = 2) out vec2 outUv;

struct Vertex {
    vec2 pos;
    vec2 uv;
    uint instance;
};

struct Instance {
    vec4 color;
    uint idx;
};

layout (buffer_reference, std430, scalar) readonly buffer VertexBufRef {
    Vertex vertices[];
};
layout (buffer_reference, std430, scalar) readonly buffer InstanceBufRef {
    Instance instances[];
};

layout (push_constant) uniform PushConstant {
    VertexBufRef vertexBuffer;
    InstanceBufRef instanceBuffer;
    mat4 projection;
} pc;

void main() {
    Vertex vertex = pc.vertexBuffer.vertices[gl_VertexIndex];
    gl_Position = pc.projection * vec4(vertex.pos, 0.0, 1.0);
    gl_Position.y = -gl_Position.y;
    
    outColor = pc.instanceBuffer.instances[vertex.instance].color;
    outIdx = pc.instanceBuffer.instances[vertex.instance].idx;
    outUv = vertex.uv;
}
