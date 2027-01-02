#pragma once

#include <cglm/struct.h>

#include <Core/DescriptorSet.h>
#include <Core/Shader.h>
#include <Core/VulkanEngine.h>
#include <Buffers/Buffers.h>
#include <Textures/Texture.h>

typedef struct {
    CeTexture texture;
    vec2s size;
    vec2s bearing;
    uint32_t advance;
} CeUILetter;
#define CE_UI_LETTER_INITIALIZER {CE_TEXTURE_INITIALIZER, {0, 0}, {0, 0}, 0}

typedef struct {
    CeUILetter letters[128];
} CeUIFont;
#define CE_UI_FONT_INITIALIZER {{0}}

void ceUIBegin  ();
void ceUIEnd    (CeShader *shapeShader, CeShader *textShader, uint32_t vertexPcSize);

void ceUIDrawRectangle(vec2s pos, vec2s size, vec4s color);

void ceUIFontLoad(CeUIFont *self, const char *path, VkFilter filter, CeDescriptorSet *set, uint32_t binding);
void ceUIFontDestroy(CeUIFont *self);
void ceUIDrawText(CeUIFont *font, vec2s pos, float scale, vec4s color, const char *fmt, ...);

void ceUIDrawTextureQuad(vec2s pos, vec2s size, vec4s color, uint32_t id);

vec2s ceUIGetTextSize(CeUIFont *font, float scale, const char *fmt, ...);

void ceUICleanup();
