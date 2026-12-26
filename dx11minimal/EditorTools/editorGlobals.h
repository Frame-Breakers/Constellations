#pragma once

#include "../Engine/ECS_Base/entity.h"

// Connecting imgui
#include "../Vendors/imgui/imgui.h"
#include "../Vendors/imgui/imgui_internal.h"
#include "../Vendors/imgui/imgui_impl_win32.h"
#include "../Vendors/imgui/imgui_impl_dx11.h"
#include "../Vendors/imguizmo/ImGuizmo.h"

struct EditorViewportRect
{
	float x = 0.0f;
	float y = 0.0f;
	float width = 1920.0f;
	float height = 1080.0f;
};

inline bool showHiddenEntities = false;

inline Entity* selectedEntity = nullptr;
inline Entity* pickingParentFor = nullptr;

// Режимы гизмо: TRANSLATE (стрелки), ROTATE (кольца), SCALE (масштаб), UNIVERSAL (всё вместе)
inline ImGuizmo::OPERATION gizmoOperation = ImGuizmo::TRANSLATE;
inline ImGuizmo::MODE gizmoMode = ImGuizmo::WORLD;
inline bool allowPivotDrag = true; // свободное перетаскивание за сам объект (pivot)