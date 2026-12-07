// moonBASIC: Dear ImGui and cimgui, compiled here instead of linked from a
// prebuilt cimgui.a (see third_party/cimgui-go/MOONBASIC.md). The Go wrappers
// in this package see cimgui's C structs; these sources need imgui's own.
#undef CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#define IMGUI_DISABLE_OBSOLETE_FUNCTIONS 1
#include "../cwrappers/imgui/imgui.cpp"
#include "../cwrappers/imgui/imgui_demo.cpp"
#include "../cwrappers/imgui/imgui_draw.cpp"
#include "../cwrappers/imgui/imgui_tables.cpp"
#include "../cwrappers/imgui/imgui_widgets.cpp"
#include "../cwrappers/cimgui.cpp"
