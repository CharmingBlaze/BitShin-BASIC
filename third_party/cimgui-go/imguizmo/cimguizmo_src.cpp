// moonBASIC: ImGuizmo and cimguizmo, compiled here instead of linked from a
// prebuilt cimgui.a (see third_party/cimgui-go/MOONBASIC.md).
#undef CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#define IMGUI_DISABLE_OBSOLETE_FUNCTIONS 1
#include "../cwrappers/ImGuizmo/src/ImGuizmo.cpp"
#include "../cwrappers/cimguizmo.cpp"
