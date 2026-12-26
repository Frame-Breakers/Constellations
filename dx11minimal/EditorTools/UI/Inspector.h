#pragma once

#include "editorUI.h"
#include "../../Engine/ECS_Base/entity.h"


class Inspector : public EditorUI
{
public:
    void Initialize(Entity* PickingParentFor);
    void Update(Entity* selectedEntity);

private:
    Entity* pickingParentFor;

private:
    void DrawParentField(Entity* selectedEntity);
};