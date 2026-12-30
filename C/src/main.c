#define CGLM_FORCE_DEPTH_ZERO_TO_ONE
#include <cglm/struct.h>
#include <cglm/struct/clipspace/persp_rh_zo.h>
#include <vulkan/vulkan_core.h>

#include <Core/Camera.h>
#include <Core/Window.h>
#include <Core/VulkanEngine.h>
#include <Core/Shader.h>
#include <Core/DescriptorSet.h>
#include <Buffers/Buffers.h>
#include <Effects/Shadow.h>
#include <Environment/Skybox.h>
#include <Environment/Sun.h>
#include <Objects/Model.h>
#include <Textures/Texture.h>

#define VERTEX_SHADER_PC_SIZE   176
#define FRAGMENT_SHADER_PC_SIZE 80

typedef struct {
    alignas(16) vec3s direction;
    alignas(16) vec3s ambient;
    alignas(16) vec3s diffuse;
    alignas(16) vec3s specular;
} DirectionalLight;

typedef struct { 
    alignas(16) float v; 
} AlignedFloat;

typedef struct {
    DirectionalLight dirLight;
    alignas(16) vec3s viewPos;
    alignas(4) float specularStrength;

    alignas(16) mat4s view;
    AlignedFloat cascadePlaneDistances[16];
    alignas(4) float farPlane;
    alignas(4) int nCascades;
} ModelUBO;

typedef struct {
    alignas(16) mat4s projection;
    alignas(16) mat4s view;
    alignas(16) vec3s viewPos;
    alignas(16) vec3s lightDirection;
} HdrUBO;

mat4s perspective;
bool mouseLocked = false;
bool useMssa = true;
CeCamera camera = CE_CAMERA_INITIALIZER;
CeShader cubemapShader;
CeShader sunShader;
CeShader modelShader;
CeShader hdrShader;
CeShader depthmapShader;
// Samplers DS:
// Binding 0 -> sampler2DCube (skybox)
// Binding 1 -> sampler (hdr attachment)
// Binding 2 -> sampler2DArray (depthmap)
// Binding 3 -> sampler (occlusion attachment)
// Binding 4.. -> sampler2D[] (model)
//
// UBO DS:
// Binding 0 -> modelShader.frag UBO
// Binding 1 -> modelShader.frag, depthmapShader.geom UBO (ls matrices)
// Binding 2 -> hdrShader.frag UBO
VkDescriptorSetLayout samplersDsl, ubosDsl;
CeDescriptorSet samplersDs = CE_DESCRIPTOR_SET_INITIALIZER, ubosDs = CE_DESCRIPTOR_SET_INITIALIZER;
CeUniformBuffer modelUBO = CE_UNIFORM_BUFFER_INITIALIZER;
CeUniformBuffer hdrUBO = CE_UNIFORM_BUFFER_INITIALIZER;
CeModel model = CE_MODEL_INITIALIZER;
CeSkybox skybox = CE_SKYBOX_INITIALIZER;
CeTexture hdrColorAttachment = CE_TEXTURE_INITIALIZER, hdrDepthAttachment = CE_TEXTURE_INITIALIZER;
CeTexture occlusionColorAttachment = CE_TEXTURE_INITIALIZER;
CeTexture multisampleHdrColorAttachment = CE_TEXTURE_INITIALIZER, multisampleHdrDepthAttachment = CE_TEXTURE_INITIALIZER;
CeTexture multisampleOcclusionColorAttachment = CE_TEXTURE_INITIALIZER;
vec3s lightDirection = {
    .x = -1.0f, 
    .y = -1.0f, 
    .z = -0.25f
};
float shadowCascadeLevels[4] = {
    250.0f, 500.0f, 1000.0f, 2500.0f
};

void onResize(uint32_t width, uint32_t height) {
    ceReqSwapchainRecreate = true;

    perspective = glms_perspective_rh_zo(glm_rad(camera.fov), (float)width / height, CAMERA_NEAR, CAMERA_FAR);
    perspective.raw[1][1] *= -1.0f;

    ceTextureDestroy(&hdrColorAttachment);
    ceTextureDestroy(&hdrDepthAttachment);
    hdrColorAttachment = ceTextureCreateColorAttachment(width, height, VK_FORMAT_R16G16B16A16_SFLOAT);
    hdrDepthAttachment = ceTextureCreateDepthAttachment(width, height, 1, VK_FORMAT_D32_SFLOAT, false, VK_FILTER_NEAREST, VK_FALSE, VK_COMPARE_OP_ALWAYS);
    ceTextureUpdateDescriptorSet(&hdrColorAttachment, &samplersDs, 1);

    ceTextureDestroy(&multisampleHdrColorAttachment);
    ceTextureDestroy(&multisampleHdrDepthAttachment);
    multisampleHdrColorAttachment = ceTextureCreateColorAttachmentMultisample4(width, height, VK_FORMAT_R16G16B16A16_SFLOAT, false);
    multisampleHdrDepthAttachment = ceTextureCreateDepthAttachmentMultisample4(width, height, 1, VK_FORMAT_D32_SFLOAT, false, VK_FILTER_NEAREST, VK_FALSE, VK_COMPARE_OP_ALWAYS);

    ceTextureDestroy(&occlusionColorAttachment);
    occlusionColorAttachment = ceTextureCreateColorAttachment(width, height, VK_FORMAT_R8G8B8A8_UNORM);
    ceTextureUpdateDescriptorSet(&occlusionColorAttachment, &samplersDs, 3);

    ceTextureDestroy(&multisampleOcclusionColorAttachment);
    multisampleOcclusionColorAttachment = ceTextureCreateColorAttachmentMultisample4(width, height, VK_FORMAT_R8G8B8A8_UNORM, false);
}

void cursorPosCallback(GLFWwindow *window, double xPosIn, double yPosIn) {
    if (mouseLocked) return;

    float xPos = (float)xPosIn;
    float yPos = (float)yPosIn;

    if (camera.firstMouse) {
        camera.lastX = xPos;
        camera.lastY = yPos;
        camera.firstMouse = false;
    }

    float xOff = (xPos - camera.lastX) * camera.sensitivity;
    float yOff = (camera.lastY - yPos) * camera.sensitivity;

    camera.lastX = xPos;
    camera.lastY = yPos;

    camera.yaw += xOff;
    camera.pitch += yOff;

    camera.pitch = fmin(camera.pitch, 89.0f);
    camera.pitch = fmax(camera.pitch, -89.0f);

    camera.front.x = cosf(glm_rad(camera.yaw)) * cosf(glm_rad(camera.pitch));
    camera.front.y = sinf(glm_rad(camera.pitch));
    camera.front.z = sinf(glm_rad(camera.yaw)) * cosf(glm_rad(camera.pitch));
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_T && action == GLFW_PRESS) {
        mouseLocked = !mouseLocked;
    }
    if (key == GLFW_KEY_M && action == GLFW_PRESS) {
        useMssa = !useMssa;
    }
}

void InitWindow() {
    ceWindowCursorPosCallback = cursorPosCallback;
    ceWindowKeyCallback = keyCallback;
    ceWindowInit(800, 600, "Hello Vulkan", CE_WINDOW_VSYNC_OFF);
}

#define SLS_SIZE 2
void InitShaders(VkPushConstantRange *pcRanges, uint32_t nPcRanges, VkDescriptorSetLayout *sls);

void InitEngine() {
    ceInit(VK_API_VERSION_1_4, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU);
    VkPushConstantRange pcRanges[2];
    pcRanges[0] = (VkPushConstantRange) {
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = VERTEX_SHADER_PC_SIZE
    };
    pcRanges[1] = (VkPushConstantRange) {
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .offset = VERTEX_SHADER_PC_SIZE,
        .size = FRAGMENT_SHADER_PC_SIZE
    };

    samplersDsl = ceDescriptorSetCreateSamplerLayout((uint32_t[5]){1, 1, 1, 1, 60}, 5, true);
    ubosDsl = ceDescriptorSetCreateUBOLayout(1, 3, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_GEOMETRY_BIT);

    VkDescriptorSetLayout sls[SLS_SIZE] = {
        samplersDsl, ubosDsl
    };

    ceInitPipelineLayout(pcRanges, 2, sls, SLS_SIZE);
    ceCreateDescriptorPool(100, 3, 2);

    ceDescriptorSetInit(&samplersDs, &samplersDsl, 60);
    ceDescriptorSetInit(&ubosDs, &ubosDsl, 0);

    InitShaders(pcRanges, 2, sls);
}

void Cleanup() {
    ceShaderDestroy(&cubemapShader);
    ceShaderDestroy(&sunShader);
    ceShaderDestroy(&modelShader);
    ceShaderDestroy(&hdrShader);
    ceShaderDestroy(&depthmapShader);
    ceSkyboxDestroy(&skybox);
    ceModelDestroy(&model);
    ceShadowDestroy();
    ceUniformBufferDestroy(&modelUBO);
    ceUniformBufferDestroy(&hdrUBO);
    ceTextureDestroy(&hdrColorAttachment);
    ceTextureDestroy(&hdrDepthAttachment);
    ceTextureDestroy(&occlusionColorAttachment);
    ceTextureDestroy(&multisampleHdrColorAttachment);
    ceTextureDestroy(&multisampleHdrDepthAttachment);
    ceTextureDestroy(&multisampleOcclusionColorAttachment);
    ceDescriptorSetLayoutDestroy(samplersDsl);
    ceDescriptorSetLayoutDestroy(ubosDsl);
    ceDescriptorSetDestroy(&samplersDs);
    ceDescriptorSetDestroy(&ubosDs);

    ceDestroy();
    ceWindowDestroy();
}

#define SHADER_PATH(s) "shaders/" #s ".vert", "shaders/" #s ".frag"
#define SHADER_GEOM_PATH(s) "shaders/" #s ".vert", "shaders/" #s ".frag", "shaders/" #s ".geom"
void InitShaders(VkPushConstantRange *pcRanges, uint32_t nPcRanges, VkDescriptorSetLayout *sls) {
    ceShaderCreate(&cubemapShader,  SHADER_PATH(cubemapShader),     pcRanges, 2, sls, SLS_SIZE);
    ceShaderCreate(&sunShader,      SHADER_PATH(sunShader),         pcRanges, 2, sls, SLS_SIZE);
    ceShaderCreate(&modelShader,    SHADER_PATH(modelShader),       pcRanges, 2, sls, SLS_SIZE);
    ceShaderCreate(&hdrShader,      SHADER_PATH(hdrShader),         pcRanges, 2, sls, SLS_SIZE);

    ceShaderCreateGeom(&depthmapShader, SHADER_GEOM_PATH(depthmapShader), pcRanges, 2, sls, SLS_SIZE);
}

void HandleInputs() {
    if (ceWindowGetKeyPressed(GLFW_KEY_ESCAPE)) {
        ceCleanup = true;
        ceWindowClose();
    }

    float speed = 1000.0f * ceWindowDt;
    if (ceWindowGetKeyPressed(GLFW_KEY_W)) {
        camera.pos = glms_vec3_add(camera.pos, glms_vec3_scale(camera.front, speed));
    }
    if (ceWindowGetKeyPressed(GLFW_KEY_S)) {
        camera.pos = glms_vec3_sub(camera.pos, glms_vec3_scale(camera.front, speed));
    }
    if (ceWindowGetKeyPressed(GLFW_KEY_A)) {
        camera.pos = glms_vec3_sub(camera.pos, glms_vec3_scale(glms_normalize(glms_cross(camera.front, camera.up)), speed));
    }
    if (ceWindowGetKeyPressed(GLFW_KEY_D)) {
        camera.pos = glms_vec3_add(camera.pos, glms_vec3_scale(glms_normalize(glms_cross(camera.front, camera.up)), speed));
    }
    if (ceWindowGetKeyPressed(GLFW_KEY_LEFT_SHIFT)) {
        camera.pos.y -= speed;
    }
    if (ceWindowGetKeyPressed(GLFW_KEY_SPACE)) {
        camera.pos.y += speed;
    }
}

void DethmapRender() {
    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_DEPTH_BIT, ceShadowDepthMaps.img);

    ceShadowUploadLSMatrices(shadowCascadeLevels, 4, perspective, ceCameraGetViewMat(&camera), glms_normalize(glms_vec3_scale(lightDirection, -1)), 
                             CAMERA_NEAR, CAMERA_FAR, (float)ceWindowWidth / ceWindowHeight, camera.fov);

    ceBeginRenderingCustom(NULL, 0, &ceShadowDepthMaps, (vec4s){0, 0, 0, 1});

    ceShaderBind(&depthmapShader);
    ceCullMode(VK_CULL_MODE_NONE);
    ceDepthClamp(VK_TRUE);

    ceModelUpdateInstanceBuffers(&model, NULL, 0);
    ceModelDraw(&model, &depthmapShader, perspective, ceCameraGetViewMat(&camera), VERTEX_SHADER_PC_SIZE);

    ceEndRenderingCustom();
    ceTransitionLayout(VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                       VK_IMAGE_ASPECT_DEPTH_BIT, ceShadowDepthMaps.img);
}

void OffRender() {
    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_COLOR_BIT, hdrColorAttachment.img);
    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_DEPTH_BIT, hdrDepthAttachment.img);

    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_COLOR_BIT, multisampleHdrColorAttachment.img);
    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_DEPTH_BIT, multisampleHdrDepthAttachment.img);

    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_COLOR_BIT, occlusionColorAttachment.img);

    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_COLOR_BIT, multisampleOcclusionColorAttachment.img);
    {
        ModelUBO data = {
            .dirLight =  {
                .direction = lightDirection,
                .ambient = {0.25f, 0.25f, 0.25f},
                .diffuse = {0.9f, 0.9f, 0.9f},
                .specular = {0.8f, 0.8f, 0.8f},
            },
            .viewPos = camera.pos,
            .specularStrength = 128.0f,

            .view = ceCameraGetViewMat(&camera),
            .farPlane = CAMERA_FAR,
            .nCascades = 4
        };
        for (int i = 0; i < 4; ++i) {
            data.cascadePlaneDistances[i].v = shadowCascadeLevels[i];
        }
        ceUniformBufferUploadData(&modelUBO, &data, sizeof(ModelUBO));
    }

    CeTexture colorAttachments[2] = {
        hdrColorAttachment,
        occlusionColorAttachment
    };
    CeTexture multisampleColorAttachments[2] = {
        multisampleHdrColorAttachment,
        multisampleOcclusionColorAttachment
    };
    if (useMssa) {
        ceBeginRenderingCustomMultisample4(colorAttachments, multisampleColorAttachments, 2, &hdrDepthAttachment, &multisampleHdrDepthAttachment, (vec4s){0, 0, 0, 1});
    } else {
        ceBeginRenderingCustom(colorAttachments, 2, &hdrDepthAttachment, (vec4s){0, 0, 0, 1});
    }

    ceShaderBind(&modelShader);
    ceModelDraw(&model, &modelShader, perspective, ceCameraGetViewMat(&camera), VERTEX_SHADER_PC_SIZE);

    ceSkyboxDraw(&skybox, &cubemapShader, &camera, perspective, VERTEX_SHADER_PC_SIZE);
    ceSunDraw(&sunShader, &camera, perspective, lightDirection, (vec4s){1, 1, 0.3f, 1}, VERTEX_SHADER_PC_SIZE, FRAGMENT_SHADER_PC_SIZE, 2);

    ceEndRenderingCustom();
    ceTransitionLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                       VK_IMAGE_ASPECT_COLOR_BIT, hdrColorAttachment.img);

    ceTransitionLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                       VK_IMAGE_ASPECT_COLOR_BIT, occlusionColorAttachment.img);
}

void HDRRender() {
    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_COLOR_BIT, ceCoreSwapchain.imgs[ceCoreCurImgIdx]);
    ceTransitionLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                       VK_IMAGE_ASPECT_DEPTH_BIT, ceCoreSwapchainDepth.img);

    {
        HdrUBO data = {
            .projection = perspective,
            .view = ceCameraGetViewMat(&camera),
            .viewPos = camera.pos,
            .lightDirection = lightDirection
        };
        ceUniformBufferUploadData(&hdrUBO, &data, sizeof(HdrUBO));
    }

    ceBeginRenderingSwapchain((vec4s){0, 0, 0, 1});

    ceShaderBind(&hdrShader);
    ceCullMode(VK_CULL_MODE_NONE);
    ceDraw(6, 1);

    ceEndRenderingSwapchain();
    ceTransitionLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                       VK_IMAGE_ASPECT_COLOR_BIT, ceCoreSwapchain.imgs[ceCoreCurImgIdx]);
}

int main(void) {
    InitWindow();
    InitEngine();

    perspective = glms_perspective_rh_zo(glm_rad(camera.fov), (float)ceWindowWidth / ceWindowHeight, CAMERA_NEAR, CAMERA_FAR);
    perspective.raw[1][1] *= -1.0f;

    hdrColorAttachment = ceTextureCreateColorAttachment(ceWindowWidth, ceWindowHeight, VK_FORMAT_R16G16B16A16_SFLOAT);
    hdrDepthAttachment = ceTextureCreateDepthAttachment(ceWindowWidth, ceWindowHeight, 1, VK_FORMAT_D32_SFLOAT, false, VK_FILTER_NEAREST, VK_FALSE, VK_COMPARE_OP_ALWAYS);
    ceTextureUpdateDescriptorSet(&hdrColorAttachment, &samplersDs, 1);

    multisampleHdrColorAttachment = ceTextureCreateColorAttachmentMultisample4(ceWindowWidth, ceWindowHeight, VK_FORMAT_R16G16B16A16_SFLOAT, false);
    multisampleHdrDepthAttachment = ceTextureCreateDepthAttachmentMultisample4(ceWindowWidth, ceWindowHeight, 1, VK_FORMAT_D32_SFLOAT, false, VK_FILTER_NEAREST, VK_FALSE, VK_COMPARE_OP_ALWAYS);

    occlusionColorAttachment = ceTextureCreateColorAttachment(ceWindowWidth, ceWindowHeight, VK_FORMAT_R8G8B8A8_UNORM);
    ceTextureUpdateDescriptorSet(&occlusionColorAttachment, &samplersDs, 3);

    multisampleOcclusionColorAttachment = ceTextureCreateColorAttachmentMultisample4(ceWindowWidth, ceWindowHeight, VK_FORMAT_R8G8B8A8_UNORM, false);

    ceUniformBufferInit(&modelUBO, sizeof(ModelUBO));
    ceUniformBufferUpdateDescriptorSet(&modelUBO, &ubosDs, 0);

    ceUniformBufferInit(&hdrUBO, sizeof(HdrUBO));
    ceUniformBufferUpdateDescriptorSet(&hdrUBO, &ubosDs, 2);

    ceSkyboxCreate(&skybox, (const char *[6]) {
                                "assets/ThickCloudsWater/ThickCloudsWaterFront2048.png",
                                "assets/ThickCloudsWater/ThickCloudsWaterBack2048.png",
                                "assets/ThickCloudsWater/ThickCloudsWaterUp2048.png",
                                "assets/ThickCloudsWater/ThickCloudsWaterDown2048.png",
                                "assets/ThickCloudsWater/ThickCloudsWaterLeft2048.png",
                                "assets/ThickCloudsWater/ThickCloudsWaterRight2048.png",
                            }, VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
    ceSkyboxUpdateDescriptorSet(&skybox, &samplersDs, 0);

    ceModelCreate(&model, "assets/Sponza/Sponza.gltf");
    ceModelUpdateDescriptorSet(&model, &samplersDs, 4);

    ceShadowInit(2048, 4 + 1, &ubosDs, 1, &samplersDs, 2);

    while (!ceWindowShouldClose()) {
        ceWindowUpdate();

        HandleInputs();

        if (ceUpdate(onResize)) {
            continue;
        }
        ceBeginCmdSwapchain();

        ceDescriptorSetBind((CeDescriptorSet[2]){samplersDs, ubosDs}, 2);

        DethmapRender();
        OffRender();
        HDRRender();

        ceEndCmdSwapchain();
        ceSubmitAndDraw();

        ceWindowEnd();

        // fprintf(stderr, "Frames per second: %u\n", ceWindowFps);
    }
    Cleanup();
}
