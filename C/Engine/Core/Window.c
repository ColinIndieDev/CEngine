#include "Window.h"
#include "Core/VulkanCore.h"

#include <stdlib.h>
#include <stdio.h>

const char *ceWindowTitle   = "Empty";
uint32_t    ceWindowWidth   = 0;
uint32_t    ceWindowHeight  = 0;
bool        ceWindowVsync   = true;
GLFWwindow *ceWindowHandle  = NULL;

uint32_t    ceWindowNFrames     = 0;
float       ceWindowLastTime    = 0.0f;
float       ceWindowLastFrame   = 0.0f;
float       ceWindowFirstFrame  = 0.0f;
float       ceWindowDt          = 0.0f;
uint32_t    ceWindowFps         = 0;

void (*ceWindowFramebufferSizeCallback) (GLFWwindow *, int, int)            = NULL;
void (*ceWindowCursorPosCallback)       (GLFWwindow *, double, double)      = NULL;
void (*ceWindowKeyCallback)             (GLFWwindow *, int, int, int, int)  = NULL;
void (*ceWindowMouseButtonCallback)     (GLFWwindow *, int, int, int)       = NULL;

void ceWindowInit(uint32_t width, uint32_t height, const char *title, bool vsync) {
    ceWindowTitle = title;
    ceWindowVsync = vsync;

#ifdef __linux__
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WAYLAND);
#elif defined(_WIN32)
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WIN32);
#endif
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    ceWindowHandle = glfwCreateWindow(width, height, title, NULL, NULL);
    if (!ceWindowHandle) {
        glfwTerminate();
        VULKAN_ERROR("Failed to create GLFW window");
    }
    glfwMakeContextCurrent(ceWindowHandle);
    glfwSwapInterval(vsync);

    glfwSetFramebufferSizeCallback(ceWindowHandle, ceWindowFramebufferSizeCallback);
    glfwSetCursorPosCallback(ceWindowHandle, ceWindowCursorPosCallback);
    glfwSetKeyCallback(ceWindowHandle, ceWindowKeyCallback);
    glfwSetMouseButtonCallback(ceWindowHandle, ceWindowMouseButtonCallback);

    glfwSetInputMode(ceWindowHandle, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    int w, h;
    glfwGetFramebufferSize(ceWindowHandle, &w, &h);
    ceWindowWidth = w;
    ceWindowHeight = h;
}

void ceWindowUpdate() {
    glfwGetWindowSize(ceWindowHandle, (int *)&ceWindowWidth, (int *)&ceWindowHeight);
    float curTime = glfwGetTime();
    ceWindowNFrames++;
    if (curTime - ceWindowLastTime >= 1.0) {
        ceWindowFps = ceWindowNFrames;
        ceWindowNFrames = 0;
        ceWindowLastTime += 1.0f;
    }
    ceWindowDt = curTime - ceWindowLastFrame;
    ceWindowLastFrame = curTime;
}

bool ceWindowShouldClose() {
    return glfwWindowShouldClose(ceWindowHandle);
}

void ceWindowEnd() {
    glfwPollEvents();
}

void ceWindowClose() {
    glfwSetWindowShouldClose(ceWindowHandle, true);
}

void ceWindowDestroy() {
    glfwTerminate();
}
