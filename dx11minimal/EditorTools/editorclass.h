#ifndef _EDITOR_CLASS_H_
#define _EDITOR_CLASS_H_

#include "EditCameraController.h"
#include "DragController.h"

#include "UI/SceneExplorer.h"
#include "UI/Inspector.h"

#include "UndoManager.h"
#include "editorGlobals.h"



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
	UndoManager* undoManager;

	EditCameraController* editCameraController;
	DragController* dragController;

	SceneExplorer sceneExplorer;
	Inspector inspector;
};

#endif
