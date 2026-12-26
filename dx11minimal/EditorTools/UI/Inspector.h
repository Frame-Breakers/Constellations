#pragma once

#include "editorUI.h"
#include "../../Engine/ECS_Base/entityStorage.h"
#include "../UndoManager.h"


class Inspector : public EditorUI
{
public:
    void Initialize() override;
    void Update();

private:
    EntityStorage* entityStorage;
    UndoManager* undoManager;

private:
    void DrawParentField(Entity* selectedEntity);
    void DrawComponents(Entity* selectedEntity);
};