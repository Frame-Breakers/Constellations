#include "UndoManager.h"
#include "editorGlobals.h"
#include "../Vendors/imgui/imgui.h"
#include "../Engine/Lib/input.h"
#include "../Engine/Lib/singleton.h"

void UndoManager::Initialize()
{
    entityStorage = Singleton::GetInstance<EntityStorage>();
    undoStack.clear();
    redoStack.clear();
}

EditorSnapshot UndoManager::CaptureCurrentState()
{
    EditorSnapshot snap;
    if (entityStorage && entityStorage->gameScene)
    {
        // Используем вашу готовую функцию сериализации всей иерархии gameScene
        snap.sceneData = entityStorage->SerializeEntity(entityStorage->gameScene);
    }
    snap.selectedEntityId = (selectedEntity && !selectedEntity->IsDeleting()) ? selectedEntity->GetId() : -1;
    return snap;
}

void UndoManager::ApplySnapshot(const EditorSnapshot& snapshot)
{
    if (!entityStorage || !entityStorage->gameScene) return;

    // Сбрасываем активные указатели редактора перед пересборкой сцены
    selectedEntity = nullptr;
    pickingParentFor = nullptr;

    // Очищаем текущих детей gameScene
    entityStorage->gameScene->ClearChildren();

    // Восстанавливаем иерархию и компоненты из снимка
    entityStorage->DeserializeEntity(entityStorage->gameScene, snapshot.sceneData);

    // Восстанавливаем выделенный объект (если сохраняете ID или ищете по имени/порядку)
    if (snapshot.selectedEntityId != -1)
    {
        selectedEntity = entityStorage->GetEntityById(snapshot.selectedEntityId);
    }
}

void UndoManager::RecordSnapshot()
{
    if (isEditingContinuous) return;

    EditorSnapshot current = CaptureCurrentState();
    // Не дублируем идентичные состояния
    if (!undoStack.empty() && undoStack.back().sceneData == current.sceneData)
        return;

    undoStack.push_back(std::move(current));
    if (undoStack.size() > maxHistorySize)
        undoStack.erase(undoStack.begin());

    redoStack.clear(); // новое действие очищает ветку Redo
}

void UndoManager::BeginContinuousEdit()
{
    if (isEditingContinuous) return;
    isEditingContinuous = true;
    pendingSnapshot = CaptureCurrentState();
}

void UndoManager::EndContinuousEdit()
{
    if (!isEditingContinuous) return;
    isEditingContinuous = false;

    EditorSnapshot afterState = CaptureCurrentState();
    // Сохраняем в историю, только если пользователь реально сдвинул объект или изменил значение
    if (pendingSnapshot.sceneData != afterState.sceneData)
    {
        undoStack.push_back(std::move(pendingSnapshot));
        if (undoStack.size() > maxHistorySize)
            undoStack.erase(undoStack.begin());

        redoStack.clear();
    }
}

void UndoManager::Undo()
{
    if (undoStack.empty()) return;

    // Текущее состояние кладем в Redo
    redoStack.push_back(CaptureCurrentState());

    // Достаем предыдущее из Undo и применяем
    EditorSnapshot prev = std::move(undoStack.back());
    undoStack.pop_back();
    ApplySnapshot(prev);
}

void UndoManager::Redo()
{
    if (redoStack.empty()) return;

    // Текущее состояние возвращаем в Undo
    undoStack.push_back(CaptureCurrentState());

    // Достаем отмененное из Redo и применяем
    EditorSnapshot next = std::move(redoStack.back());
    redoStack.pop_back();
    ApplySnapshot(next);
}

void UndoManager::UpdateHotkeys()
{
    // Не перехватываем Ctrl+Z, когда курсор внутри текстового поля (там работает стандартный Undo текста)
    if (ImGui::GetIO().WantTextInput)
        return;

    bool ctrl = input::IsKeyDown(VK_CONTROL);
    if (ctrl && input::IsKeyPressed('Z'))
    {
        if (input::IsKeyDown(VK_SHIFT))
            Redo(); // поддержка Ctrl+Shift+Z
        else
            Undo(); // Ctrl+Z
    }
    else if (ctrl && input::IsKeyPressed('Y'))
    {
        Redo(); // Ctrl+Y
    }
}
