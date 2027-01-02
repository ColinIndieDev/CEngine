#include "UI.h"
#include "Core/VulkanCore.h"

#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <Textures/Texture.h>
#include <Buffers/Buffers.h>
#include <Core/VulkanEngine.h>
#include <Core/Window.h>

typedef struct {
    vec3s pos;
    uint32_t instance;
} Vertex;

typedef struct {
    vec4s color;
    mat4s transform;
} Instance;

typedef struct {
    vec2s pos;
    vec2s uv;
    uint32_t instance;
} CharacterVertex;

typedef struct {
    float color[4];
    uint32_t idx;
} CharacterInstance;

typedef struct {
    vec2s pos;
    vec2s uv;
    uint32_t instance;
} TexVertex;

typedef struct {
    float color[4];
    uint32_t idx;
} TexInstance;

CeVertexBuffer vertexBuffer = CE_VERTEX_BUFFER_INITIALIZER;
Vertex *vertices = NULL;
uint32_t nVertices = 0;
uint32_t verticesCap = 6 * 10;

CeInstanceBuffer instanceBuffer = CE_INSTANCE_BUFFER_INITIALIZER;
Instance *instances = NULL;
uint32_t nInstances = 0;
uint32_t instancesCap = 10;

CeVertexBuffer characterVertexBuffer = CE_VERTEX_BUFFER_INITIALIZER;
CharacterVertex *characterVertices = NULL;
uint32_t nCharacterVertices = 0;
uint32_t characterVerticesCap = 6 * 10;

CeInstanceBuffer characterInstanceBuffer = CE_INSTANCE_BUFFER_INITIALIZER;
CharacterInstance *characterInstances = NULL;
uint32_t nCharacterInstances = 0;
uint32_t characterInstancesCap = 10;

CeVertexBuffer texVertexBuffer = CE_VERTEX_BUFFER_INITIALIZER;
TexVertex *texVertices = NULL;
uint32_t nTexVertices = 0;
uint32_t texVerticesCap = 6 * 10;

CeInstanceBuffer texInstanceBuffer = CE_INSTANCE_BUFFER_INITIALIZER;
TexInstance *texInstances = NULL;
uint32_t nTexInstances = 0;
uint32_t texInstancesCap = 10;

void ceUIBegin() {
    if (!vertices) {
        vertices = malloc(verticesCap * sizeof(Vertex));
    }
    if (!instances) {
        instances = malloc(instancesCap * sizeof(Instance));
    }
    nVertices = 0;
    nInstances = 0;

    if (!characterVertices) {
        characterVertices = malloc(characterVerticesCap * sizeof(CharacterVertex));
    }
    if (!characterInstances) {
        characterInstances = malloc(characterInstancesCap * sizeof(CharacterInstance));
    }
    nCharacterVertices = 0;
    nCharacterInstances = 0;

    if (!texVertices) {
        texVertices = malloc(texVerticesCap * sizeof(TexVertex));
    }
    if (!texInstances) {
        texInstances = malloc(texInstancesCap * sizeof(TexInstance));
    }
    nTexVertices = 0;
    nTexInstances = 0;

    ceDepthFunc(VK_COMPARE_OP_ALWAYS);
    ceCullMode(VK_CULL_MODE_NONE);
    ceDepthMask(VK_FALSE);
}

void ceUIDrawRectangle(vec2s pos, vec2s size, vec4s color) {
    color = glms_vec4_scale(color, 1.0f / 255.0f);

    while (nVertices + 6 > verticesCap) {
        verticesCap *= 2;
        vertices = realloc(vertices, verticesCap * sizeof(Vertex));
    }
    while (nInstances + 1 > instancesCap) {
        instancesCap *= 2;
        instances = realloc(instances, instancesCap * sizeof(Instance));
    }

    Vertex rectVertices[6] = {
        {{size.x, 0, 0}, nInstances},
        {{size.x, size.y, 0}, nInstances},
        {{0, 0, 0}, nInstances},

        {{size.x, size.y, 0}, nInstances},
        {{0, size.y, 0}, nInstances},
        {{0, 0, 0}, nInstances},
    };
    memcpy(&vertices[nVertices], &rectVertices, sizeof(rectVertices));
    nVertices += 6;

    mat4s transform = glms_mat4_identity();
    transform = glms_translate(transform, (vec3s){pos.x, pos.y, 0});
    instances[nInstances++] = (Instance){
        .color = color,
        .transform = transform
    };
}

void ceUIEnd(CeShader *shapeShader, CeShader *textShader, uint32_t vertexPcSize) {
    ceShaderBind(shapeShader);

    typedef struct {
        uint64_t vertexBufferAddr;
        uint64_t instanceBufferAddr;
        mat4s projection;
    } PushConstant;

    mat4s uiProjection = glms_mat4_identity();

    uiProjection.raw[0][0] = 2.0f / ceWindowWidth;
    uiProjection.raw[1][1] = -2.0f / ceWindowHeight;

    uiProjection.raw[3][0] = -1.0f;
    uiProjection.raw[3][1] = 1.0f;

    PushConstant vertexPc = {
        .projection = uiProjection
    };

    if (nVertices > 0 && nInstances > 0) {
        ceUploadVertexBuffer(vertices, sizeof(Vertex), nVertices, &vertexBuffer);
        ceUploadInstanceBuffer(instances, sizeof(Instance), nInstances, &instanceBuffer);

        vertexPc.vertexBufferAddr = vertexBuffer.addr;
        vertexPc.instanceBufferAddr = instanceBuffer.addr;
        ceUploadShaderPushConstants(0, vertexPcSize, &vertexPc, VK_SHADER_STAGE_VERTEX_BIT);

        ceDraw(nVertices, 1);
    }

    ceShaderBind(textShader);

    if (nCharacterVertices > 0 && nCharacterInstances > 0) {
        ceUploadVertexBuffer(characterVertices, sizeof(CharacterVertex), nCharacterVertices, &characterVertexBuffer);
        ceUploadInstanceBuffer(characterInstances, sizeof(CharacterInstance), nCharacterInstances, &characterInstanceBuffer);

        vertexPc.vertexBufferAddr = characterVertexBuffer.addr;
        vertexPc.instanceBufferAddr = characterInstanceBuffer.addr;
        ceUploadShaderPushConstants(0, vertexPcSize, &vertexPc, VK_SHADER_STAGE_VERTEX_BIT);

        ceDraw(nCharacterVertices, 1);
    }

    // TODO Draw the vertices and instances of the texture quads

    ceDepthFunc(VK_COMPARE_OP_LESS);
    ceCullMode(VK_CULL_MODE_FRONT_BIT);
    ceDepthMask(VK_TRUE);
}

void ceUICleanup() {
    ceVertexBufferDestroy(&vertexBuffer);
    ceInstanceBufferDestroy(&instanceBuffer);

    ceVertexBufferDestroy(&characterVertexBuffer);
    ceInstanceBufferDestroy(&characterInstanceBuffer);

    ceVertexBufferDestroy(&texVertexBuffer);
    ceInstanceBufferDestroy(&texInstanceBuffer);

    free(vertices);
    free(instances);

    free(characterVertices);
    free(characterInstances);

    free(texVertices);
    free(texInstances);
}

void ceUIFontLoad(CeUIFont *self, const char *path, VkFilter filter, CeDescriptorSet *set, uint32_t binding) {
    FT_Library ft;
    if (FT_Init_FreeType(&ft)) {
        VULKAN_ERROR("Cannot init freetype");
    }

    FT_Face face;
    if (FT_New_Face(ft, path, 0, &face)) {
        VULKAN_ERROR("Cannot load font");
    }
    FT_Set_Pixel_Sizes(face, 0, 48);

    CeTexture textures[128];
    for (uint8_t c = 0; c < 128; ++c) {
        if (FT_Load_Char(face, c, FT_LOAD_RENDER)) {
            VULKAN_ERROR("Cannot load glyph");
        }

        FT_Bitmap *bitmap = &face->glyph->bitmap;
        if (bitmap->pixel_mode != FT_PIXEL_MODE_GRAY) {
            VULKAN_ERROR("Unsupported pixel mode: %u for character %u\n", bitmap->pixel_mode, c);
        }

        uint32_t width = bitmap->width;
        uint32_t height = bitmap->rows;

        uint8_t emptyPixel = 0;
        uint8_t *pixels = &emptyPixel;

        if (width > 0 && height > 0) {
            pixels = malloc(width * height);

            if (!pixels) {
                VULKAN_ERROR("Cannot allocate glyph pixels");
            }

            int pitch = bitmap->pitch;
            int absPitch = pitch < 0 ? -pitch : pitch;

            for (uint32_t y = 0; y < height; ++y) {
                const uint8_t *src;

                if (pitch >= 0) {
                    src = bitmap->buffer + y * absPitch;
                } else {
                    src = bitmap->buffer + (height - 1 - y) * absPitch;
                }

                memcpy(pixels + y * width, src, width);
            }
        } else {
            width = 1;
            height = 1;
        }

        textures[c] = (CeTexture)CE_TEXTURE_INITIALIZER;
        textures[c] = ceTextureCreateFromPixels(
            filter,
            VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            VK_FORMAT_R8_UNORM,
            width,
            height,
            1,
            pixels
        );

        CeUILetter character = {
            .texture = textures[c],
            .size = {
                face->glyph->bitmap.width, face->glyph->bitmap.rows
            },
            .bearing = {
                face->glyph->bitmap_left, face->glyph->bitmap_top
            },
            .advance = face->glyph->advance.x
        };
        self->letters[c] = character;

        if (pixels != &emptyPixel) {
            free(pixels);
        }
    }

    ceTextureUpdateDescriptorSetDescriptorArray(textures, 128, set, binding);

    FT_Done_Face(face);
    FT_Done_FreeType(ft);
}

void ceUIFontDestroy(CeUIFont *self) {
    for (int i = 0; i < 128; ++i) {
        ceTextureDestroy(&self->letters[i].texture);
    }
}

void ceUIDrawText(CeUIFont *font, vec2s pos, float scale, vec4s color, const char *fmt, ...) {
    color = glms_vec4_scale(color, 1.0f / 255.0f);

    char text[1024] = {0};
    if (fmt) {
        va_list args;
        va_start(args, fmt);
        vsnprintf(text, 1024, fmt, args);
        va_end(args);
    }

    while (nCharacterVertices + 6 * strlen(text) > characterVerticesCap) {
        characterVerticesCap *= 2;
        characterVertices = realloc(characterVertices, characterVerticesCap * sizeof(CharacterVertex));
    }
    while (nCharacterInstances + strlen(text) > characterInstancesCap) {
        characterInstancesCap *= 2;
        characterInstances = realloc(characterInstances, characterInstancesCap * sizeof(CharacterInstance));
    }

    for (int i = 0; i < strlen(text); ++i) {
        CeUILetter *l = &font->letters[text[i]];

        float posX = pos.x + l->bearing.x * scale;
        float posY = pos.y + (font->letters['H'].bearing.y - l->bearing.y) * scale;
        float width = l->size.x * scale;
        float height = l->size.y * scale;

        CharacterVertex charVertices[6] = {
            {{posX, posY + height}, {0, 1}, nCharacterInstances},
            {{posX, posY}, {0, 0}, nCharacterInstances},
            {{posX + width, posY}, {1, 0}, nCharacterInstances},

            {{posX, posY + height}, {0, 1}, nCharacterInstances},
            {{posX + width, posY}, {1, 0}, nCharacterInstances},
            {{posX + width, posY + height}, {1, 1}, nCharacterInstances},
        };
        memcpy(&characterVertices[nCharacterVertices], &charVertices, sizeof(charVertices));
        nCharacterVertices += 6;

        characterInstances[nCharacterInstances++] = (CharacterInstance){
            .idx = text[i],
            .color = {
                color.r, color.g, color.b, color.a
            }
            
        };

        pos.x += (l->advance >> 6) * scale;
    }
}

void ceUIDrawTextureQuad(vec2s pos, vec2s size, vec4s color, uint32_t id) {
    color = glms_vec4_scale(color, 1.0f / 255.0f);

    while (nTexVertices + 6 > texVerticesCap) {
        texVerticesCap *= 2;
        texVertices = realloc(texVertices, texVerticesCap * sizeof(TexVertex));
    }
    while (nTexInstances + 1 > texInstancesCap) {
        texInstancesCap *= 2;
        texInstances = realloc(texInstances, texInstancesCap * sizeof(TexInstance));
    }

    float posX = pos.x;
    float posY = pos.y;
    float width = size.x;
    float height = size.y;

    TexVertex tVertices[6] = {
        {{posX, posY + height}, {0, 1}, nTexInstances},
        {{posX, posY}, {0, 0}, nTexInstances},
        {{posX + width, posY}, {1, 0}, nTexInstances},

        {{posX, posY + height}, {0, 1}, nTexInstances},
        {{posX + width, posY}, {1, 0}, nTexInstances},
        {{posX + width, posY + height}, {1, 1}, nTexInstances},
    };
    memcpy(&texVertices[nTexVertices], &tVertices, sizeof(tVertices));
    nTexVertices += 6;

    texInstances[nTexInstances++] = (TexInstance){
        .idx = id,
        .color = {
            color.r, color.g, color.b, color.a
        }
    };
}

vec2s ceUIGetTextSize(CeUIFont *font, float scale, const char *fmt, ...) {
    float width = 0.0f;
    float height = 0.0f;
    float maxAboveBase = 0.0f;
    float maxBelowBase = 0.0f;

    char text[1024] = {0};
    if (fmt) {
        va_list args;
        va_start(args, fmt);
        vsnprintf(text, 1024, fmt, args);
        va_end(args);
    }

    for (int i = 0; i < strlen(text); i++) {
        CeUILetter *l = &font->letters[text[i]];
        float h = l->size.y * scale;
        maxAboveBase = fmax(maxAboveBase, l->bearing.y * scale);
        maxBelowBase = fmax(maxBelowBase, (h - (l->bearing.y * scale)));
        width += (float)(l->advance >> 6) * scale;
    }
    height = maxAboveBase + maxBelowBase;
    return (vec2s){width, height};
}
