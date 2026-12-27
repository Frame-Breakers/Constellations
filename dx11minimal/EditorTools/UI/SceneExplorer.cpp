#include "SceneExplorer.h"
#include "../editorGlobals.h"
#include "../editorUtils.h"
#include "../../Engine/Lib/singleton.h"

using namespace std;


void SceneExplorer::Initialize()
{
    entityStorage = Singleton::GetInstance<EntityStorage>();
    undoManager = Singleton::GetInstance<UndoManager>();

    pendingDragSource = nullptr;
    pendingDragTarget = nullptr;
    hasPendingReparent = false;

    pendingOpenEntity = nullptr;
}


void SceneExplorer::Update()
{
    if (!entityStorage) return;

    ImGui::Begin("Scene Explorer");

    // Обработка ПКМ по шапке окна (заголовку "Scene Explorer")
    if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
    {
        ImGui::OpenPopup("SceneExplorerContextMenu");
    }

    // Отрисовка дерева сущностей в зависимости от флага
    if (showHiddenEntities) {
        for (Entity* entity : entityStorage->entities)
        {
            if (entity && entity->GetParent() == nullptr)
            {
                DrawEntityNode(entity);
            }
        }
    }
    else {
        if (entityStorage->gameScene) {
            for (Entity* entity : entityStorage->gameScene->GetChildren()) {
                DrawEntityNode(entity);
            }
        }
    }
    DragNodeToEmptySpace();

    // Снятие выделения при ЛКМ на пустое место (не затрагивая клики по самим элементам)
    if (ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered())
    {
        selectedEntity = nullptr;
    }

    // Открытие того же контекстного меню по ПКМ на пустом пространстве окна
    if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
    {
        ImGui::OpenPopup("SceneExplorerContextMenu");
    }

    // Само всплывающее меню
    if (ImGui::BeginPopup("SceneExplorerContextMenu"))
    {
        if (ImGui::MenuItem("Add entity"))
        {
            undoManager->RecordSnapshot();
            Entity* parent = showHiddenEntities ? nullptr : entityStorage->gameScene;
            Entity* newEntity = entityStorage->CreateEntity("Unnamed", parent);
            selectedEntity = newEntity; // сразу выделяем созданный объект
        }

        ImGui::Separator();
        ImGui::MenuItem("Show hidden entities", nullptr, &showHiddenEntities);

        ImGui::EndPopup();
    }

    ProcessHotkeys();

    ImGui::End();

    EmptyParentPicking();
    ReparentPending();
}



void SceneExplorer::DrawEntityNode(Entity* entity)
{
    if (!entity || entity->IsDeleting()) return;

    // 1. Настраиваем флаги узла дерева
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (selectedEntity == entity)
        flags |= ImGuiTreeNodeFlags_Selected;

    bool hasChildren = !entity->GetChildren().empty();
    if (!hasChildren)
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

    // Рисуем узел (используем указатель (void*)entity как уникальный ID, чтобы объекты с одинаковым именем вроде "arrow" не конфликтовали!)
    OpenPending(entity);
    bool opened = ImGui::TreeNodeEx((void*)entity, flags, "%s", entity->name.c_str());

    //Log(pickingParentFor != nullptr); // TODO: Тут в 3 класса указатели pickingParentFor. Только присваивая значение одному указателю, другой указатель не изменится...
    // Левый клик — выделяем объект
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen())
    {
        if (pickingParentFor != nullptr)
        {
            // Мы в режиме выбора родителя: назначаем родителя, но НЕ меняем selectedEntity!
            if (entity != pickingParentFor && !entity->IsDescendantOf(pickingParentFor))
            {
                undoManager->RecordSnapshot();
                pickingParentFor->SetParent(entity);
                pendingOpenEntity = entity;
            }
            pickingParentFor = nullptr;
        }
        else
        {
            // Обычный режим: выделяем объект
            selectedEntity = entity;
        }
    }

    // Контекстное меню при ПКМ конкретно по этому entity
    if (ImGui::BeginPopupContextItem())
    {
        selectedEntity = entity; // удобно сразу выделять объект, по которому нажали ПКМ

        if (ImGui::MenuItem("Add child"))
        {
            undoManager->RecordSnapshot();
            Entity* newEntity = entityStorage->CreateEntity("Unnamed", entity);
            selectedEntity = newEntity;
            // Раскрываем родительский узел, чтобы сразу увидеть созданного ребенка
            pendingOpenEntity = entity;
        }

        if (ImGui::BeginMenu("Add component"))
        {
            DrawAddComponentList(undoManager);
            ImGui::EndMenu();
        }

        ImGui::Separator();

        if (ImGui::MenuItem("Clear children"))
        {
            undoManager->RecordSnapshot();
            selectedEntity->ClearChildren();
        }

        if (ImGui::MenuItem("Clear components"))
        {
            undoManager->RecordSnapshot();
            selectedEntity->ClearComponents();
        }

        if (ImGui::MenuItem("Delete", "Del"))
        {
            undoManager->RecordSnapshot();
            if (selectedEntity == entity)
                selectedEntity = nullptr;
            entity->Destroy();
        }

        ImGui::EndPopup();
    }

    DragNode(entity);

    // Если узел раскрыт и у него есть дети — рисуем их рекурсивно
    if (opened && hasChildren)
    {
        for (Entity* child : entity->GetChildren())
        {
            DrawEntityNode(child);
        }
        ImGui::TreePop();
    }
}


void SceneExplorer::DragNode(Entity* entity)
{
    // ImGui сам ждет небольшого смещения мыши при зажатой ЛКМ перед активацией
    if (ImGui::BeginDragDropSource())
    {
        selectedEntity = entity; // выделяем перетаскиваемый объект
        ImGui::SetDragDropPayload("SCENE_ENTITY_DND", &entity, sizeof(Entity*));

        // Полупрозрачная копия кнопки рядом с курсором
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.6f);
        ImGui::Button(entity->name.c_str());
        ImGui::PopStyleVar();

        ImGui::EndDragDropSource();
    }

    // --- СБРОС НА ДРУГОЙ ENTITY (Drop Target) ---
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_ENTITY_DND"))
        {
            pendingDragSource = *(Entity**)payload->Data;
            pendingDragTarget = entity;
            hasPendingReparent = true;
        }
        ImGui::EndDragDropTarget();
    }
}


void SceneExplorer::DragNodeToEmptySpace()
{
    // Заполняем оставшееся пустое пространство окна невидимой зоной для сброса (Drop Target)
    ImVec2 availSize = ImGui::GetContentRegionAvail();
    if (availSize.y < 30.0f) availSize.y = 30.0f; // минимальная зона снизу, даже если список длинный
    ImGui::Dummy(ImVec2(max(1.0f, availSize.x), availSize.y));

    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_ENTITY_DND"))
        {
            pendingDragSource = *(Entity**)payload->Data;
            pendingDragTarget = showHiddenEntities ? nullptr : entityStorage->gameScene;
            hasPendingReparent = true;
        }
        ImGui::EndDragDropTarget();
    }
}


void SceneExplorer::ReparentPending()
{
    if (hasPendingReparent)
    {
        hasPendingReparent = false;
        if (pendingDragSource &&
            pendingDragSource != pendingDragTarget &&
            pendingDragSource->GetParent() != pendingDragTarget &&
            !pendingDragTarget->IsDescendantOf(pendingDragSource))
        {
            undoManager->RecordSnapshot();
            pendingDragSource->SetParent(pendingDragTarget);
            if (pendingDragTarget != nullptr)
            {
                // Принудительно открываем ветку нового родителя в памяти ImGui
                ImGui::TreeNodeSetOpen(ImGui::GetID((void*)pendingDragTarget), true);
            }
        }
        pendingDragSource = nullptr;
        pendingDragTarget = nullptr;
    }
}


void SceneExplorer::OpenPending(Entity* entity)
{
    if (pendingOpenEntity == entity)
    {
        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
        pendingOpenEntity = nullptr;
    }
}


void SceneExplorer::EmptyParentPicking()
{
    if (pickingParentFor != nullptr)
    {
        // Если нажали ЛКМ по пустому пространству внутри Scene Explorer -> ставим gameScene или nullptr
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered())
        {
            Entity* newParent = showHiddenEntities ? nullptr : entityStorage->gameScene;
            if (pickingParentFor != newParent && (!newParent || !newParent->IsDescendantOf(pickingParentFor)))
            {
                undoManager->RecordSnapshot();
                pickingParentFor->SetParent(newParent);
            }
            pickingParentFor = nullptr;
        }
        // Если нажали ЛКМ где-то за пределами окна Scene Explorer -> отменяем выбор
        // (игнорируем самый первый кадр клика по самой кнопке Parent в Inspector через !ImGui::IsAnyItemActive())
        else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsWindowHovered() && !ImGui::IsAnyItemActive())
        {
            pickingParentFor = nullptr;
        }
    }
}


void SceneExplorer::ProcessHotkeys()
{
    DeleteKey();
    EscCancel();
}


void SceneExplorer::DeleteKey()
{
    // Удаление выделенного entity по клавише Delete
    if (selectedEntity != nullptr &&
        !ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyPressed(ImGuiKey_Delete, false))
    {
        undoManager->RecordSnapshot();
        selectedEntity->Destroy();
        selectedEntity = nullptr;
    }
}


void SceneExplorer::EscCancel()
{
    // Отмена по клавише Escape
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::GetIO().WantTextInput)
    {
        // Если сейчас активна пипетка выбора Parent — сначала отменяем только её
        if (pickingParentFor != nullptr)
        {
            pickingParentFor = nullptr;
        }
        // Иначе снимаем выделение с выбранного объекта
        else if (selectedEntity != nullptr)
        {
            selectedEntity = nullptr;
        }
    }

}