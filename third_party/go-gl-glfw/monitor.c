#include "_cgo_export.h"

GLFWmonitor *GetMonitorAtIndex(GLFWmonitor **monitors, int index) {
  return monitors[index];
}

GLFWvidmode GetVidmodeAtIndex(GLFWvidmode *vidmodes, int index) {
  return vidmodes[index];
}

void gogl_glfwSetMonitorCallbackCB() {
  gogl_glfwSetMonitorCallback((GLFWmonitorfun)gogl_goMonitorCB);
}

unsigned int GetGammaAtIndex(unsigned short *color, int i) { return color[i]; }

void SetGammaAtIndex(unsigned short *color, int i, unsigned short value) {
  color[i] = value;
}
