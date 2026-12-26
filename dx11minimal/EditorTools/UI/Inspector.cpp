#include "Inspector.h"
#include <cstring>


void Inspector::Initialize(Entity* PickingParentFor)
{
	pickingParentFor = PickingParentFor;
}


void Inspector::Update(Entity* selectedEntity)
{
	ImGui::Begin("Inspector");

	if (selectedEntity == nullptr || selectedEntity->IsDeleting())
	{
		ImGui::TextDisabled("No entity selected");
		ImGui::End();
		return;
	}

	// 1. Чекбокс активности (локальный флаг + визуальная индикация, если выключен родитель)
	bool isLocalActive = selectedEntity->IsLocalActive();
	if (ImGui::Checkbox("##Active", &isLocalActive))
	{
		selectedEntity->SetActive(isLocalActive);
	}
	ImGui::SameLine();

	// 2. Поле редактирования имени сущности
	char nameBuffer[256];
	strncpy_s(nameBuffer, selectedEntity->name.c_str(), sizeof(nameBuffer) - 1);
	nameBuffer[sizeof(nameBuffer) - 1] = '\0';

	ImGui::SetNextItemWidth(-1.0f); // растягиваем поле ввода на всю оставшуюся ширину
	if (ImGui::InputText("##Name", nameBuffer, sizeof(nameBuffer)))
	{
		selectedEntity->name = nameBuffer;
	}

	// Если объект активен локально, но выключен из-за родителя — подсказываем об этом
	if (isLocalActive && !selectedEntity->IsActive())
	{
		ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1.0f), "Inactive in hierarchy (parent disabled)");
	}

	ImGui::Separator();

	// 3. Временная шкала (Local Time Scale, итоговый Time Scale и текущее localTime)
	float localTimeScale = selectedEntity->GetLocalTimeScale();
	if (ImGui::DragFloat("Time Scale", &localTimeScale, 0.05f, 0.0f, 100.0f, "%.2f"))
	{
		selectedEntity->SetTimeScale(localTimeScale);
	}

    DrawParentField(selectedEntity);

	ImGui::BeginDisabled();
	float worldTimeScale = selectedEntity->GetTimeScale();
	ImGui::DragFloat("Global Time Scale", &worldTimeScale, 0.0f, 0.0f, 0.0f, "%.2f");
	ImGui::EndDisabled();

	ImGui::Separator();

	ImGui::End();
}


void Inspector::DrawParentField(Entity* selectedEntity)
{
    // Если во время выбора родителя выделенный объект сменился или удалился — сбрасываем режим
    if (pickingParentFor != selectedEntity)
        pickingParentFor = nullptr;

    // 4. Поле Parent
    Entity* currentParent = selectedEntity->GetParent();
    const char* parentName = currentParent ? currentParent->name.c_str() : "None (Root)";

    ImGui::AlignTextToFramePadding();
    ImGui::Text("Parent");
    ImGui::SameLine();

    // Подсвечиваем кнопку, если активен режим выбора пипеткой
    bool isPicking = (pickingParentFor == selectedEntity);
    if (isPicking)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.55f, 0.9f, 1.0f));
    }

    // Кнопка-поле во всю оставшуюся ширину (оставляем немного места под кнопку сброса "X", если родитель есть)
    float clearBtnWidth = currentParent ? 28.0f : 0.0f;
    if (ImGui::Button(parentName, ImVec2(ImGui::GetContentRegionAvail().x - clearBtnWidth, 0.0f)))
    {
        // Способ 1: Клик по полю включает/выключает режим выбора из Explorer
        pickingParentFor = isPicking ? nullptr : selectedEntity;
    }

    if (isPicking)
    {
        ImGui::PopStyleColor();
    }

    // Способ 2: Перетаскивание (Drag & Drop) сущности из Scene Explorer прямо на поле Parent
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("SCENE_ENTITY_DND"))
        {
            Entity* droppedEntity = *(Entity**)payload->Data;
            if (droppedEntity &&
                droppedEntity != selectedEntity &&
                !droppedEntity->IsDescendantOf(selectedEntity))
            {
                selectedEntity->SetParent(droppedEntity);
                pickingParentFor = nullptr;
            }
        }
        ImGui::EndDragDropTarget();
    }

    // Кнопка быстрого сброса родителя (опционально)
    /*if (currentParent)
    {
        ImGui::SameLine();
        if (ImGui::Button("X", ImVec2(24.0f, 0.0f)))
        {
            Entity* defaultRoot = showHiddenEntities ? nullptr : entityStorage->gameScene;
            selectedEntity->SetParent(defaultRoot);
            pickingParentFor = nullptr;
        }
    }*/

    // Индикатор выбора возле курсора мыши (когда активен Способ 1)
    if (pickingParentFor != nullptr)
    {
        ImGui::BeginTooltip();
        ImGui::Text("Select parent in Scene Explorer for '%s'", pickingParentFor->name.c_str());
        ImGui::EndTooltip();

        // Отмена по Esc или ПКМ
        if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            pickingParentFor = nullptr;
        }
    }
}