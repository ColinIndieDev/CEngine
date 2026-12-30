#include "Model.h"

CeTexture LoadTexFromFile(const char *path, const char *directory, enum aiTextureType type) {
    char buf[1024] = {0};
    snprintf(buf, sizeof(buf), "%s/%s", directory, path);
    return type == aiTextureType_DIFFUSE ? ceTextureCreate(buf, VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT) 
                                         : ceTextureCreateNoSRGB(buf, VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT);
}

void ceMeshCreate(CeMesh *self, CeMeshVertex *vertices, uint32_t nVertices, uint32_t *indices, uint32_t nIndices, 
                  CeMeshTexture *textures, uint32_t nTextures, uint32_t diffTexIdx, uint32_t normTexIdx) {
    self->vertices = vertices;
    self->nVertices = nVertices;
    self->indices = indices;
    self->nIndices = nIndices;
    self->textures = textures;
    self->nTextures = nTextures;
    self->diffTexIdx = diffTexIdx;
    self->normTexIdx = normTexIdx;
    ceUploadVertexBuffer(vertices, sizeof(CeMeshVertex), nVertices, &self->vertexBuffer);
    ceUploadIndexBuffer(indices, sizeof(uint32_t), nIndices, &self->indexBuffer);
}

void ceMeshDestroy(CeMesh *self) {
    free(self->vertices);
    free(self->indices);
    free(self->textures);
    ceVertexBufferDestroy(&self->vertexBuffer);
    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        ceInstanceBufferDestroy(&self->instanceBuffers[i]);
    }
    ceIndexBufferDestroy(&self->indexBuffer);
}

void ceMeshUpdateInstanceBuf(CeMesh *self, void *data, uint32_t n) {
    uint8_t *bufData = calloc(sizeof(uint32_t) * 2 + n, 1);
    memcpy(bufData, &self->diffTexIdx, sizeof(uint32_t));
    memcpy(bufData + sizeof(uint32_t), &self->normTexIdx, sizeof(uint32_t));
    if (data && n > 0) {
        memcpy(bufData + sizeof(uint32_t) * 2, data, n);
    }
    ceUploadInstanceBuffer(bufData, sizeof(uint32_t) * 2 + n, 1, &self->instanceBuffers[ceCoreFrameSlot]);
    free(bufData);
}

void ceMeshDraw(CeMesh *self, CeShader *shader, mat4s projection, mat4s view, uint32_t vertexPcSize) {
    typedef struct {
        uint64_t vertexBufAddr;
        uint64_t indexBufAddr;
        uint64_t instanceBufAddr;
        mat4s projection;
        mat4s view;
    } PushConstant;
    PushConstant pc = {
        .vertexBufAddr = self->vertexBuffer.addr,
        .indexBufAddr = self->indexBuffer.addr,
        .instanceBufAddr = self->instanceBuffers[ceCoreFrameSlot].addr,
        .projection = projection,
        .view = view
    };
    ceUploadShaderPushConstants(0, vertexPcSize, &pc, VK_SHADER_STAGE_VERTEX_BIT);
    ceDraw(self->nIndices, 1);
}

void ceModelAppendMatTex(CeModel *self, CeMeshTexture **textures, uint32_t *nTextures,
                         struct aiMaterial *mat, enum aiTextureType type, const char *typeName) {
    uint32_t count = aiGetMaterialTextureCount(mat, type);
    if (count == 0) return;

    *textures = realloc(*textures, (*nTextures + count) * sizeof(CeMeshTexture));
    for (uint32_t i = 0; i < count; ++i) {
        struct aiString str;
        aiGetMaterialTexture(mat, type, i, &str, NULL, NULL, NULL, NULL, NULL, NULL);

        bool found = false;
        for (uint32_t j = 0; j < self->nTexturesLoaded; ++j) {
            if (strcmp(self->texturesLoaded[j].path, str.data) == 0) {
                (*textures)[(*nTextures)++] = self->texturesLoaded[j];
                found = true;
                break;
            }
        }

        if (!found) {
            CeMeshTexture tex = CE_MESH_TEXTURE_CREATE(
                LoadTexFromFile(str.data, self->directory, type),
                strdup(typeName),
                strdup(str.data),
                self->nTexturesLoaded
            );
            (*textures)[(*nTextures)++] = tex;

            self->texturesLoaded = realloc(self->texturesLoaded, (self->nTexturesLoaded + 1) * sizeof(CeMeshTexture));
            self->texturesLoaded[self->nTexturesLoaded++] = tex;
        }
    }
}

CeMesh ceModelProcessMesh(CeModel *self, struct aiMesh *mesh, const struct aiScene *scene) {
    CeMeshVertex *vertices = NULL;
    uint32_t nVertices = mesh->mNumVertices;
    uint32_t *indices = NULL;
    uint32_t nIndices = 0;
    CeMeshTexture *textures = NULL;
    uint32_t nTextures = 0;

    for (int i = 0; i < mesh->mNumFaces; ++i) {
        struct aiFace face = mesh->mFaces[i];
        for (int j = 0; j < face.mNumIndices; ++j) {
            nIndices++;
        }
    }

    vertices = malloc(nVertices * sizeof(CeMeshVertex));
    indices = malloc(nIndices * sizeof(uint32_t));

    uint32_t verticesIdx = 0;
    uint32_t indicesIdx = 0;
    uint32_t diffTexIdx = 0;
    uint32_t normTexIdx = UINT32_MAX;

    if (mesh->mMaterialIndex >= 0) {
        struct aiMaterial *material = scene->mMaterials[mesh->mMaterialIndex];
        ceModelAppendMatTex(self, &textures, &nTextures, material, aiTextureType_DIFFUSE, "texture_diffuse");
        ceModelAppendMatTex(self, &textures, &nTextures, material, aiTextureType_NORMALS, "texture_normal");

        // Fallback (when using height as normal map) 
        uint32_t beforeHeight = nTextures;
        ceModelAppendMatTex(self, &textures, &nTextures, material, aiTextureType_HEIGHT, "texture_normal");

        bool gotDiff = false;
        for (uint32_t i = 0; i < nTextures; ++i) {
            if (!gotDiff && strcmp(textures[i].type, "texture_diffuse") == 0) {
                diffTexIdx = textures[i].index;
                gotDiff = true;
            } else if (normTexIdx == UINT32_MAX && strcmp(textures[i].type, "texture_normal") == 0) {
                normTexIdx = textures[i].index;
            }
        }
    }

    if (normTexIdx == UINT32_MAX) {
        normTexIdx = diffTexIdx;
    }

    for (int i = 0; i < mesh->mNumVertices; ++i) {
        vec2s uv = {0, 0};        
        if (mesh->mTextureCoords[0]) {
            uv = (vec2s){mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y};
        }
        vec3s tangent = {0, 0, 0};        
        if (mesh->mTangents) {
            tangent = (vec3s){mesh->mTangents[i].x, mesh->mTangents[i].y, mesh->mTangents[i].z};
        }
        vec3s bitangent = {0, 0, 0};        
        if (mesh->mBitangents) {
            tangent = (vec3s){mesh->mBitangents[i].x, mesh->mBitangents[i].y, mesh->mBitangents[i].z};
        }
        vertices[verticesIdx++] = (CeMeshVertex) {
            .position = {mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z},
            .normal = {mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z},
            .uv = uv,
            .tangent = tangent,
            .bitangent = tangent
        };
    }
    for (int i = 0; i < mesh->mNumFaces; ++i) {
        struct aiFace face = mesh->mFaces[i];
        for (int j = 0; j < face.mNumIndices; ++j) {
            indices[indicesIdx++] = face.mIndices[j];
        }
    }

    CeMesh finalMesh = CE_MESH_INITIALIZER;
    ceMeshCreate(&finalMesh, vertices, nVertices, indices, nIndices, textures, nTextures, diffTexIdx, normTexIdx);
    return finalMesh;
}

void ceModelProcessNode(CeModel *self, struct aiNode *node, const struct aiScene *scene) {
    for (int i = 0; i < node->mNumMeshes; ++i) {
        struct aiMesh *mesh = scene->mMeshes[node->mMeshes[i]];

        CeMesh processedMesh = ceModelProcessMesh(self, mesh, scene);
        self->meshes = realloc(self->meshes, (self->nMeshes + 1) * sizeof(CeMesh));
        self->meshes[self->nMeshes++] = processedMesh;
    }
    for (int i = 0; i < node->mNumChildren; ++i) {
        ceModelProcessNode(self, node->mChildren[i], scene);
    }
}

void ceModelCreate(CeModel *self, const char *path) {
    const struct aiScene *scene = aiImportFile(path, aiProcess_Triangulate | aiProcess_FlipUVs);

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode) {
        VULKAN_ERROR("Assimp: %s", aiGetErrorString());
    }

    self->directory = calloc(1024, 1);
    const char* slash = strrchr(path, '/');
    if (slash && slash != path) {
        size_t len = (size_t)(slash - path);
        memcpy(self->directory, path, len);
        self->directory[len] = '\0';
    } else {
        self->directory[0] = '\0';
    }

    ceModelProcessNode(self, scene->mRootNode, scene);
}

void ceModelDestroy(CeModel *self) {
    free(self->directory);
    for (int i = 0; i < self->nTexturesLoaded; ++i) {
        free(self->texturesLoaded[i].type);
        free(self->texturesLoaded[i].path);
        ceTextureDestroy(&self->texturesLoaded[i].texture);
    }
    free(self->texturesLoaded);
    for (int i = 0; i < self->nMeshes; ++i) {
        ceMeshDestroy(&self->meshes[i]);
    }
    free(self->meshes);
}

void ceModelUpdateDescriptorSet(CeModel *self, CeDescriptorSet *set, uint32_t firstBinding) {
    CeTexture *allTextures = malloc(self->nTexturesLoaded * sizeof(CeTexture));
    for (int i = 0; i < self->nTexturesLoaded; ++i) {
        allTextures[i] = self->texturesLoaded[i].texture;
    }
    ceTextureUpdateDescriptorSetDescriptorArray(allTextures, self->nTexturesLoaded, set, firstBinding);

    free(allTextures);
}

void ceModelUpdateInstanceBuffers(CeModel *self, void *data, uint32_t n) {
    for (int i = 0; i < self->nMeshes; ++i) {
        ceMeshUpdateInstanceBuf(&self->meshes[i], data, n);
    }
}

void ceModelDraw(CeModel *self, CeShader *shader, mat4s projection, mat4s view, uint32_t vertexPcSize) {
    for (int i = 0; i < self->nMeshes; ++i) {
        ceMeshDraw(&self->meshes[i], shader, projection, view, vertexPcSize);
    }
}
