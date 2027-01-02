#include "Input.h"

#include <GLFW/glfw3.h>

#include <Core/Window.h>

bool keyStates[GLFW_KEY_LAST - GLFW_KEY_SPACE + 1] = {0};
bool prevKeyStates[GLFW_KEY_LAST - GLFW_KEY_SPACE + 1] = {0};

bool mouseStates[GLFW_MOUSE_BUTTON_LAST + 1] = {0};
bool prevMouseStates[GLFW_MOUSE_BUTTON_LAST + 1] = {0};

void ceInputUpdate() {
    for (int i = 0; i < GLFW_KEY_LAST - GLFW_KEY_SPACE; ++i) {
        prevKeyStates[i] = keyStates[i];
    }
    for (int key = GLFW_KEY_SPACE; key <= GLFW_KEY_LAST; ++key) {
        keyStates[key - GLFW_KEY_SPACE] = glfwGetKey(ceWindowHandle, key) == GLFW_PRESS;
    }

    for (int i = 0; i < GLFW_MOUSE_BUTTON_LAST - GLFW_MOUSE_BUTTON_1; i++) {
        prevMouseStates[i] = mouseStates[i];
    }
    for (int button = GLFW_MOUSE_BUTTON_1; button <= GLFW_MOUSE_BUTTON_LAST; ++button) {
        mouseStates[button - GLFW_MOUSE_BUTTON_1] = glfwGetMouseButton(ceWindowHandle, button) == GLFW_PRESS;
    }
}

bool ceInputIsKeyDown(int key) {
    return keyStates[key - GLFW_KEY_SPACE];
}

bool ceInputIsKeyUp(int key) {
    return !keyStates[key - GLFW_KEY_SPACE];
}

bool ceInputIsKeyPressed(int key) {
    return keyStates[key - GLFW_KEY_SPACE] && !prevKeyStates[key - GLFW_KEY_SPACE];
}

bool ceInputIsKeyReleased(int key) {
    return !keyStates[key - GLFW_KEY_SPACE] && prevKeyStates[key - GLFW_KEY_SPACE];
}

bool ceInputIsMouseDown(int button) {
    return mouseStates[button - GLFW_MOUSE_BUTTON_1];
}

bool ceInputIsMouseUp(int button) {
    return !mouseStates[button - GLFW_MOUSE_BUTTON_1];
}

bool ceInputIsMousePressed(int button) {
    return mouseStates[button - GLFW_MOUSE_BUTTON_1] && !prevMouseStates[button - GLFW_MOUSE_BUTTON_1];
}

bool ceInputIsMouseReleased(int button) {
    return !mouseStates[button - GLFW_MOUSE_BUTTON_1] && prevMouseStates[button - GLFW_MOUSE_BUTTON_1];
}

vec2s ceInputGetMousePos() {
    double x, y;
    glfwGetCursorPos(ceWindowHandle, &x, &y);
    return (vec2s){x, y};
}
