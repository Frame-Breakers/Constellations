#pragma once

#include <vector>
#include <string>
#include <nlohmann/json.hpp>
#include "../Engine/ECS_Base/entityStorage.h"

struct EditorSnapshot
{
    nlohmann::json sceneData;
    int selectedEntityId = -1;
};

class UndoManager : public ISingleton
{
public:
    void Initialize() override;

    // Сохранить мгновенное действие (вызывать ПЕРЕД изменением: удалением, созданием, сменой родителя)
    void RecordSnapshot();

    // Для непрерывных действий (перетаскивание гизмо, слайдеры в инспекторе)
    void BeginContinuousEdit(); // вызвать в начале перетаскивания
    void EndContinuousEdit();   // вызвать при отпускании мыши

    void Undo();
    void Redo();

    void UpdateHotkeys(); // проверка Ctrl+Z и Ctrl+Y

    bool CanUndo() const { return !undoStack.empty(); }
    bool CanRedo() const { return !redoStack.empty(); }

private:
    EntityStorage* entityStorage = nullptr;
    std::vector<EditorSnapshot> undoStack;
    std::vector<EditorSnapshot> redoStack;

    bool isEditingContinuous = false;
    EditorSnapshot pendingSnapshot;

    const size_t maxHistorySize = 50;

    EditorSnapshot CaptureCurrentState();
    void ApplySnapshot(const EditorSnapshot& snapshot);
};
