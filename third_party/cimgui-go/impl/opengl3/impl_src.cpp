// moonBASIC: Dear ImGui's OpenGL 3 backend, compiled here instead of linked
// from a prebuilt cimgui.a (see third_party/cimgui-go/MOONBASIC.md).
#undef CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#define IMGUI_DISABLE_OBSOLETE_FUNCTIONS 1
#define IMGUI_IMPL_API extern "C"
#include "../../cwrappers/imgui/backends/imgui_impl_opengl3.cpp"
