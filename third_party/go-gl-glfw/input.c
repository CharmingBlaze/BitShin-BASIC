#include "_cgo_export.h"

void gogl_glfwSetJoystickCallbackCB() {
  gogl_glfwSetJoystickCallback((GLFWjoystickfun)gogl_goJoystickCB);
}

void gogl_glfwSetKeyCallbackCB(GLFWwindow *window) {
  gogl_glfwSetKeyCallback(window, (GLFWkeyfun)gogl_goKeyCB);
}

void gogl_glfwSetCharCallbackCB(GLFWwindow *window) {
  gogl_glfwSetCharCallback(window, (GLFWcharfun)gogl_goCharCB);
}

void gogl_glfwSetCharModsCallbackCB(GLFWwindow *window) {
  gogl_glfwSetCharModsCallback(window, (GLFWcharmodsfun)gogl_goCharModsCB);
}

void gogl_glfwSetMouseButtonCallbackCB(GLFWwindow *window) {
  gogl_glfwSetMouseButtonCallback(window, (GLFWmousebuttonfun)gogl_goMouseButtonCB);
}

void gogl_glfwSetCursorPosCallbackCB(GLFWwindow *window) {
  gogl_glfwSetCursorPosCallback(window, (GLFWcursorposfun)gogl_goCursorPosCB);
}

void gogl_glfwSetCursorEnterCallbackCB(GLFWwindow *window) {
  gogl_glfwSetCursorEnterCallback(window, (GLFWcursorenterfun)gogl_goCursorEnterCB);
}

void gogl_glfwSetScrollCallbackCB(GLFWwindow *window) {
  gogl_glfwSetScrollCallback(window, (GLFWscrollfun)gogl_goScrollCB);
}

void gogl_glfwSetDropCallbackCB(GLFWwindow *window) {
  gogl_glfwSetDropCallback(window, (GLFWdropfun)gogl_goDropCB);
}

float GetAxisAtIndex(float *axis, int i) { return axis[i]; }

unsigned char GetButtonsAtIndex(unsigned char *buttons, int i) {
  return buttons[i];
}

unsigned char GetGamepadButtonAtIndex(GLFWgamepadstate *gp, int i) {
  return gp->buttons[i];
}

float GetGamepadAxisAtIndex(GLFWgamepadstate *gp, int i) { return gp->axes[i]; }
