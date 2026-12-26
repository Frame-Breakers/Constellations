#include "Inspector.h"
#include <cstring>


void Inspector::Initialize() {}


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

	ImGui::BeginDisabled();
	float worldTimeScale = selectedEntity->GetTimeScale();
	ImGui::DragFloat("Global Time Scale", &worldTimeScale, 0.0f, 0.0f, 0.0f, "%.2f");
	ImGui::EndDisabled();

	ImGui::Separator();

	ImGui::End();
}