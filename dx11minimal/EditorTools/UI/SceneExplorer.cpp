#include "SceneExplorer.h"
#include "../../Engine/Lib/singleton.h"

using namespace std;


void SceneExplorer::Initialize()
{
    entityStorage = Singleton::GetInstance<EntityStorage>();
    selectedEntity = nullptr;
}


void SceneExplorer::Update()
{
    if (!entityStorage) return;

    ImGui::Begin("Scene Explorer");

    for (Entity* entity : entityStorage->entities)
    {
        if (entity && entity->GetParent() == nullptr)
        {
            DrawEntityNode(entity);
        }
    }

    if (ImGui::IsMouseDown(0) && ImGui::IsWindowHovered())
    {
        selectedEntity = nullptr;
    }

    ImGui::End();
}



void SceneExplorer::DrawEntityNode(Entity* entity)
{
    if (!entity) return;

    // 1. Настраиваем флаги узла дерева
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (selectedEntity == entity)
        flags |= ImGuiTreeNodeFlags_Selected;

    // TODO: Подставьте ваш способ проверки, есть ли у entity дочерние объекты
    // Например: entity->children.empty() или entity->GetChildren().empty()
    bool hasChildren = !entity->GetChildren().empty();
    if (!hasChildren)
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

    // 2. Рисуем узел (используем указатель (void*)entity как уникальный ID, чтобы объекты с одинаковым именем вроде "arrow" не конфликтовали!)
    // TODO: Подставьте ваше поле имени, например entity->name.c_str()
    bool opened = ImGui::TreeNodeEx((void*)entity, flags, "%s", entity->name.c_str());

    // 3. Обработка клика для выбора объекта
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
    {
        selectedEntity = entity;
    }

    // 4. Если узел раскрыт и у него есть дети — рисуем их рекурсивно
    if (opened && hasChildren)
    {
        for (Entity* child : entity->GetChildren()) // TODO: ваш цикл по детям
        {
            DrawEntityNode(child);
        }
        ImGui::TreePop();
    }
}