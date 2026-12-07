package imguizmo

// #cgo CPPFLAGS: -DCIMGUI_DEFINE_ENUMS_AND_STRUCTS -DIMGUI_USE_WCHAR32 -DCIMGUI_VARGS0
// #cgo CXXFLAGS: --std=c++11
// #cgo CPPFLAGS: -I${SRCDIR}/../cwrappers/imgui
// #cgo CXXFLAGS: -Wno-deprecated-declarations
// #cgo linux CXXFLAGS: -Wno-changes-meaning -Wno-invalid-conversion -fpermissive
import "C"
