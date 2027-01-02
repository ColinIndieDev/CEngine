#version 450

#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require

layout (location = 0) out vec4 outColor;

struct Vertex {
    vec3 pos;
    uint instance;
};

struct Instance {
    vec4 color;
    mat4 transform;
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
    gl_Position = pc.projection * pc.instanceBuffer.instances[vertex.instance].transform * vec4(vertex.pos, 1.0);
    gl_Position.y = -gl_Position.y;
    
    outColor = pc.instanceBuffer.instances[vertex.instance].color;
}
