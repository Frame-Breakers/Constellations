#ifndef _SCENE_EXPLORER_H_
#define _SCENE_EXPLORER_H_

#include "editorUI.h"
#include "../../Engine/ECS_Base/entityStorage.h"
#include "../UndoManager.h"


class SceneExplorer : public EditorUI
{
public:
    void Initialize() override;
    void Update();

private:
    EntityStorage* entityStorage;
    UndoManager* undoManager;

    Entity* pendingDragSource;
    Entity* pendingDragTarget;
    bool hasPendingReparent;

    Entity* pendingOpenEntity;

private:
    void DrawEntityNode(Entity* entity);
    void DragNode(Entity* entity);
    void DragNodeToEmptySpace();

    void ReparentPending();
    void OpenPending(Entity* entity);
    void EmptyParentPicking();

    void ProcessHotkeys();
    void DeleteKey();
    void EscCancel();
};

#endif