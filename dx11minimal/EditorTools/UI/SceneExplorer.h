#ifndef _SCENE_EXPLORER_H_
#define _SCENE_EXPLORER_H_

#include "editorUI.h"
#include "../../Engine/ECS_Base/entityStorage.h"


class SceneExplorer : public EditorUI
{
public:
    void Initialize() override;
    void Update();

private:
    EntityStorage* entityStorage;
    Entity* selectedEntity;

private:
    void DrawEntityNode(Entity* entity);
};

#endif