#include "_cgo_export.h"

void gogl_glfwSetWindowPosCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowPosCallback(window, (GLFWwindowposfun)gogl_goWindowPosCB);
}

void gogl_glfwSetWindowSizeCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowSizeCallback(window, (GLFWwindowsizefun)gogl_goWindowSizeCB);
}

void gogl_glfwSetWindowCloseCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowCloseCallback(window, (GLFWwindowclosefun)gogl_goWindowCloseCB);
}

void gogl_glfwSetWindowRefreshCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowRefreshCallback(window, (GLFWwindowrefreshfun)gogl_goWindowRefreshCB);
}

void gogl_glfwSetWindowFocusCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowFocusCallback(window, (GLFWwindowfocusfun)gogl_goWindowFocusCB);
}

void gogl_glfwSetWindowIconifyCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowIconifyCallback(window, (GLFWwindowiconifyfun)gogl_goWindowIconifyCB);
}

void gogl_glfwSetFramebufferSizeCallbackCB(GLFWwindow *window) {
  gogl_glfwSetFramebufferSizeCallback(window,
                                 (GLFWframebuffersizefun)gogl_goFramebufferSizeCB);
}

void gogl_glfwSetWindowMaximizeCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowMaximizeCallback(window,
                                (GLFWwindowmaximizefun)gogl_goWindowMaximizeCB);
}

void gogl_glfwSetWindowContentScaleCallbackCB(GLFWwindow *window) {
  gogl_glfwSetWindowContentScaleCallback(
      window, (GLFWwindowcontentscalefun)gogl_goWindowContentScaleCB);
}
