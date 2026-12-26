#ifndef _SCENE_EXPLORER_H_
#define _SCENE_EXPLORER_H_

#include "editorUI.h"
#include "../../Engine/ECS_Base/entityStorage.h"


class SceneExplorer : public EditorUI
{
public:
    Entity* selectedEntity;

public:
    void Initialize(Entity* PickingParentFor);
    void Update();

private:
    EntityStorage* entityStorage;
    Entity* pickingParentFor;

    Entity* pendingDragSource;
    Entity* pendingDragTarget;
    bool hasPendingReparent;

    Entity* pendingOpenEntity;

    bool showHiddenEntities;

private:
    void DrawEntityNode(Entity* entity);
    void DragNode(Entity* entity);
    void DragNodeToEmptySpace();

    void ReparentPending();
    void OpenPending(Entity* entity);
    void EmptyParentPicking();
};

#endif