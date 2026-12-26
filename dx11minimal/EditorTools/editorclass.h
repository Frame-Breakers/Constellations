#ifndef _EDITOR_CLASS_H_
#define _EDITOR_CLASS_H_

#include "EditCameraController.h"
#include "DragController.h"

#include "UI/SceneExplorer.h"
#include "UI/Inspector.h"

// Connecting imgui
#include "../Vendors/imgui/imgui.h"
#include "../Vendors/imgui/imgui_internal.h"
#include "../Vendors/imgui/imgui_impl_win32.h"
#include "../Vendors/imgui/imgui_impl_dx11.h"


struct EditorViewportRect
{
	float x = 0.0f;
	float y = 0.0f;
	float width = 1920.0f;
	float height = 1080.0f;
};


class EditorClass : public ISingleton
{
public:
	EditorViewportRect viewportRect;
	ID3D11ShaderResourceView* sceneSRV;

public:
	void Initialize() override;
	void Shutdown();
	void Update();

private:
	EditCameraController* editCameraController;
	DragController* dragController;

	SceneExplorer sceneExplorer;
	Inspector inspector;

	Entity* pickingParentFor;
};

#endif
