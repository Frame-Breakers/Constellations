#pragma once

#include "editorUI.h"
#include "../../Engine/ECS_Base/entity.h"


class Inspector : public EditorUI
{
public:
    void Initialize() override;
    void Update(Entity* selectedEntity);
};