#ifndef _SCENE_EXPLORER_H_
#define _SCENE_EXPLORER_H_

#include "editorUI.h"
#include "../../Engine/ECS_Base/entityStorage.h"


class SceneExplorer : public EditorUI
{
public:
    Entity* selectedEntity;

public:
    void Initialize() override;
    void Update();

private:
    EntityStorage* entityStorage;

private:
    void DrawEntityNode(Entity* entity);
};

#endif