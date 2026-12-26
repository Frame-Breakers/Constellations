#ifndef _DRAG_CONTROLLER_H_
#define _DRAG_CONTROLLER_H_

#include "../Engine/Camera/cameraclass.h"
#include "../Engine/Mouse/mouseclass.h"
#include "../Engine/Window/windowclass.h"

#include "../Engine/Physic/Collision/CollisionManagerClass.h"
#include "../Engine/ECS_Base/entityStorage.h"

#include "UndoManager.h"
#include "editorGlobals.h"


#define SELECT_DISTANCE 10000.0f



class DragController : public ISingleton
{
public:
	void Initialize() override;
	void Shutdown();
	void Update(const EditorViewportRect& viewportRect);

private:
	CameraClass* camera;
	MouseClass* mouse;
	CollisionManagerClass* collisionManager;
	EntityStorage* entityStorage;
	UndoManager* undoManager;

	Entity* dragEntity;
	Transform* dragTransform;

	float dragDistance;
	point3d dragOffset;

private:
	void ProcessHotkeys();
	void DrawGizmo(const EditorViewportRect& viewportRect);
	void ProcessSelectionAndPivotDrag();
	void DragByPivot();

	void ProcessSave();
};

#endif
