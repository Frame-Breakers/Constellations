#include "Inspector.h"
#include "../editorGlobals.h"
#include "../../Engine/Lib/singleton.h"

#include "../../Engine/Lib/serializer.h"
#include "enumRegister.h"
#include "../../ecsHeaders.h"
#include <DirectXMath.h>
#include <algorithm>
#include <cctype>

#include <cstring>

using json = nlohmann::json;
using namespace DirectX;


// TODO: оформить функции почище


// Убирает "struct " или "class " из typeid().name() для красивого заголовка
static std::string FormatComponentName(const std::string& rawName)
{
    size_t spacePos = rawName.find(' ');
    return (spacePos != std::string::npos) ? rawName.substr(spacePos + 1) : rawName;
}

// Вспомогательная конвертация матрицы вращения в углы Эйлера (в градусах) и обратно
static XMFLOAT3 MatrixToEulerDeg(const json& mJson)
{
    XMFLOAT4X4 m;
    m.m[0][0] = mJson.value("m11", 1.0f); m.m[0][1] = mJson.value("m12", 0.0f); m.m[0][2] = mJson.value("m13", 0.0f);
    m.m[1][0] = mJson.value("m21", 0.0f); m.m[1][1] = mJson.value("m22", 1.0f); m.m[1][2] = mJson.value("m23", 0.0f);
    m.m[2][0] = mJson.value("m31", 0.0f); m.m[2][1] = mJson.value("m32", 0.0f); m.m[2][2] = mJson.value("m33", 1.0f);

    float pitch = asinf(std::clamp(-m.m[2][1], -1.0f, 1.0f));
    float yaw = 0.0f, roll = 0.0f;
    if (cosf(pitch) > 0.0001f) {
        yaw = atan2f(m.m[2][0], m.m[2][2]);
        roll = atan2f(m.m[0][1], m.m[1][1]);
    }
    else {
        yaw = atan2f(-m.m[0][2], m.m[0][0]);
    }
    return XMFLOAT3(XMConvertToDegrees(pitch), XMConvertToDegrees(yaw), XMConvertToDegrees(roll));
}

static void EulerDegToMatrixJson(const XMFLOAT3& deg, json& mJson)
{
    XMMATRIX rot = XMMatrixRotationRollPitchYaw(
        XMConvertToRadians(deg.x),
        XMConvertToRadians(deg.y),
        XMConvertToRadians(deg.z)
    );
    XMFLOAT4X4 m;
    XMStoreFloat4x4(&m, rot);
    mJson = {
        { "m11", m.m[0][0] },{ "m12", m.m[0][1] },{ "m13", m.m[0][2] },{ "m14", m.m[0][3] },
        { "m21", m.m[1][0] },{ "m22", m.m[1][1] },{ "m23", m.m[1][2] },{ "m24", m.m[1][3] },
        { "m31", m.m[2][0] },{ "m32", m.m[2][1] },{ "m33", m.m[2][2] },{ "m34", m.m[2][3] },
        { "m41", m.m[3][0] },{ "m42", m.m[3][1] },{ "m43", m.m[3][2] },{ "m44", m.m[3][3] }
    };
}

// Предварительное объявление для рекурсии (объект <-> массив)
static bool DrawJsonFields(json& j, UndoManager* undoManager);
static bool DrawJsonValue(const char* label, json& val, UndoManager* undoManager);

// Отрисовка массива с возможностью добавления и удаления элементов
static bool DrawJsonArray(const char* label, json& arr, UndoManager* undoManager)
{
    bool modified = false;

    std::string headerLabel = std::string(label) + " [" + std::to_string(arr.size()) + "]";
    ImGui::PushID(label);

    if (ImGui::TreeNode(headerLabel.c_str()))
    {
        // Кнопка "+" для добавления элемента (копирует шаблон последнего элемента, если массив не пуст)
        if (!arr.empty())
        {
            ImGui::SameLine();
            if (ImGui::SmallButton("+"))
            {
                arr.push_back(arr.back());
                modified = true;
            }
        }

        int indexToRemove = -1;
        for (int i = 0; i < static_cast<int>(arr.size()); i++)
        {
            ImGui::PushID(i);

            // Кнопка удаления конкретного элемента массива
            if (ImGui::SmallButton("X"))
            {
                indexToRemove = i;
            }
            ImGui::SameLine();

            std::string itemLabel = "[" + std::to_string(i) + "]";
            if (DrawJsonValue(itemLabel.c_str(), arr[i], undoManager))
            {
                modified = true;
            }

            ImGui::PopID();
        }

        if (indexToRemove >= 0)
        {
            arr.erase(arr.begin() + indexToRemove);
            modified = true;
        }

        ImGui::TreePop();
    }

    ImGui::PopID();
    return modified;
}

// Отрисовка одного произвольного JSON-значения (примитив, вектор, матрица, структура или массив)
static bool DrawJsonValue(const char* label, json& val, UndoManager* undoManager)
{
    bool modified = false;

    if (val.is_boolean())
    {
        bool b = val.get<bool>();
        if (ImGui::Checkbox(label, &b)) { val = b; modified = true; }
    }
    else if (val.is_number_integer())
    {
        int currentVal = val.get<int>();

        // Проверяем, зарегистрировано ли это поле как enum
        auto enumIt = enumRegister::enumMap.find(label);
        if (enumIt != enumRegister::enumMap.end())
        {
            const auto& options = enumIt->second;

            // Находим текстовое имя текущего значения
            const char* previewName = "Unknown";
            for (const auto& opt : options)
            {
                if (opt.value == currentVal)
                {
                    previewName = opt.name;
                    break;
                }
            }

            // Рисуем выпадающий список ImGui::Combo
            if (ImGui::BeginCombo(label, previewName))
            {
                for (const auto& opt : options)
                {
                    bool isSelected = (opt.value == currentVal);
                    if (ImGui::Selectable(opt.name, isSelected))
                    {
                        val = opt.value;
                        modified = true;
                    }
                    if (isSelected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
        }
        else
        {
            // Обычное целое число (vShader, index, instances и т.д.)
            if (ImGui::DragInt(label, &currentVal, 1.0f))
            {
                val = currentVal;
                modified = true;
            }
        }
    }
    else if (val.is_number_float())
    {
        float f = val.get<float>();
        if (ImGui::DragFloat(label, &f, 0.05f)) { val = f; modified = true; }
    }
    else if (val.is_string())
    {
        std::string s = val.get<std::string>();
        char buf[256];
        strncpy_s(buf, s.c_str(), sizeof(buf) - 1);
        if (ImGui::InputText(label, buf, sizeof(buf))) { val = std::string(buf); modified = true; }
    }
    else if (val.is_array())
    {
        // Пара чисел [a, b] (например, Constellation::links или blobsRadius) — рисуем компактно в одну строку
        if (val.size() == 2 && val[0].is_number_integer() && val[1].is_number_integer())
        {
            int pairVal[2] = { val[0].get<int>(), val[1].get<int>() };
            if (ImGui::DragInt2(label, pairVal, 1.0f))
            {
                val[0] = pairVal[0]; val[1] = pairVal[1];
                modified = true;
            }
        }
        else if (val.size() == 2 && val[0].is_number() && val[1].is_number())
        {
            float pairVal[2] = { val[0].get<float>(), val[1].get<float>() };
            if (ImGui::DragFloat2(label, pairVal, 0.05f))
            {
                val[0] = pairVal[0]; val[1] = pairVal[1];
                modified = true;
            }
        }
        else
        {
            if (DrawJsonArray(label, val, undoManager)) modified = true;
        }
    }
    else if (val.is_object())
    {
        // point3d / цвет {x, y, z}
        if (val.contains("x") && val.contains("y") && val.contains("z") && val.size() == 3)
        {
            float vec[3] = { val["x"].get<float>(), val["y"].get<float>(), val["z"].get<float>() };
            std::string lowerKey = label;
            std::transform(lowerKey.begin(), lowerKey.end(), lowerKey.begin(), ::tolower);

            bool changed = (lowerKey.find("color") != std::string::npos)
                ? ImGui::ColorEdit3(label, vec)
                : ImGui::DragFloat3(label, vec, 0.05f);

            if (changed)
            {
                val["x"] = vec[0]; val["y"] = vec[1]; val["z"] = vec[2];
                modified = true;
            }
        }
        // Матрица вращения {m11..m44}
        else if (val.contains("m11") && val.contains("m22") && val.contains("m33"))
        {
            XMFLOAT3 euler = MatrixToEulerDeg(val);
            if (ImGui::DragFloat3("rotation", &euler.x, 0.5f))
            {
                EulerDegToMatrixJson(euler, val);
                modified = true;
            }
        }
        // Вложенная структура (например, CollisionInfo внутри массива collisions)
        else
        {
            if (ImGui::TreeNode(label))
            {
                if (DrawJsonFields(val, undoManager)) modified = true;
                ImGui::TreePop();
            }
        }
    }

    // Фиксируем начало и конец изменения любого поля компонента (слайдеры, цвета, текст, чекбоксы)
    if (ImGui::IsItemActivated())
    {
        undoManager->BeginContinuousEdit();
    }
    if (ImGui::IsItemDeactivatedAfterEdit())
    {
        undoManager->EndContinuousEdit();
    }

    return modified;
}

static bool DrawJsonFields(json& j, UndoManager* undoManager)
{
    bool modified = false;
    for (auto& [key, val] : j.items())
    {
        if (key == "type" || key == "active") continue;
        if (DrawJsonValue(key.c_str(), val, undoManager))
        {
            modified = true;
        }
    }
    return modified;
}


void Inspector::Initialize()
{
    entityStorage = Singleton::GetInstance<EntityStorage>();
    undoManager = Singleton::GetInstance<UndoManager>();
}


void Inspector::Update()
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
        undoManager->RecordSnapshot();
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
    // Фиксируем изменение имени только после завершения ввода текста
    if (ImGui::IsItemActivated()) undoManager->BeginContinuousEdit();
    if (ImGui::IsItemDeactivatedAfterEdit()) undoManager->EndContinuousEdit();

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
    if (ImGui::IsItemActivated()) undoManager->BeginContinuousEdit();
    if (ImGui::IsItemDeactivatedAfterEdit()) undoManager->EndContinuousEdit();

    DrawParentField(selectedEntity);

	ImGui::BeginDisabled();
	float worldTimeScale = selectedEntity->GetTimeScale();
	ImGui::DragFloat("Global Time Scale", &worldTimeScale, 0.0f, 0.0f, 0.0f, "%.2f");
	ImGui::EndDisabled();

    DrawComponents(selectedEntity);

	ImGui::Separator();

	ImGui::End();
}


void Inspector::DrawParentField(Entity* selectedEntity)
{
    // Если во время выбора родителя выделенный объект сменился или удалился — сбрасываем режим
    if (pickingParentFor != selectedEntity)
        pickingParentFor = nullptr;

    // Поле Parent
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
        // Клик по полю включает/выключает режим выбора из Explorer
        pickingParentFor = isPicking ? nullptr : selectedEntity;
    }

    if (isPicking)
    {
        ImGui::PopStyleColor();
    }

    // Кнопка быстрого сброса родителя (опционально)
    if (currentParent)
    {
        ImGui::SameLine();
        if (ImGui::Button("X", ImVec2(24.0f, 0.0f)))
        {
            undoManager->RecordSnapshot();
            Entity* defaultRoot = showHiddenEntities ? nullptr : entityStorage->gameScene;
            selectedEntity->SetParent(defaultRoot);
            pickingParentFor = nullptr;
        }
    }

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


void Inspector::DrawComponents(Entity* selectedEntity) // TODO: Сделать защиту технических полей, чтоб они не отображались и не изменялись
{
    ImGui::Separator();

    // Отложенное удаление компонента (чтобы не сломать итератор unordered_map)
    std::type_index componentToRemove = typeid(void);
    bool hasComponentToRemove = false;

    for (const auto& [typeIdx, comp] : selectedEntity->GetComponents())
    {
        if (!comp) continue;

        std::string rawTypeName = typeid(*comp).name();
        std::string displayName = FormatComponentName(rawTypeName);

        ImGui::PushID(comp); // уникальный ID для каждого компонента

        // Чекбокс активности компонента
        bool compActive = comp->active;
        if (ImGui::Checkbox("##CompActive", &compActive))
        {
            undoManager->RecordSnapshot(); // <-- ДОБАВИТЬ ДО ИЗМЕНЕНИЯ
            comp->active = compActive;
        }
        ImGui::SameLine();

        // Кнопка удаления компонента справа
        float removeBtnWidth = 24.0f;
        bool open = ImGui::CollapsingHeader(displayName.c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);

        ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - removeBtnWidth);
        if (ImGui::Button("X", ImVec2(removeBtnWidth, 0.0f)))
        {
            componentToRemove = typeIdx;
            hasComponentToRemove = true;
        }

        if (open)
        {
            auto serIt = serializer::components.find(rawTypeName);
            auto updIt = updater::components.find(rawTypeName);

            if (serIt != serializer::components.end() && updIt != updater::components.end())
            {
                json compJson = serIt->second(comp);
                if (DrawJsonFields(compJson, undoManager))
                {
                    updIt->second(comp, compJson);
                }
            }
            else
            {
                ImGui::TextDisabled("No serializer registered for this component");
            }
        }

        ImGui::PopID();
        ImGui::Separator();
    }

    if (hasComponentToRemove)
    {
        undoManager->RecordSnapshot();
        selectedEntity->RemoveComponentByType(componentToRemove);
    }

    // Кнопка добавления нового компонента из списка serializer::components
    ImGui::Spacing();
    if (ImGui::Button("+ Add Component", ImVec2(-1.0f, 0.0f)))
    {
        ImGui::OpenPopup("AddComponentPopup");
    }

    if (ImGui::BeginPopup("AddComponentPopup"))
    {
        static char searchFilter[64] = "";
        if (ImGui::IsWindowAppearing())
        {
            searchFilter[0] = '\0';
            ImGui::SetKeyboardFocusHere(); // сразу ставим курсор в поиск при открытии
        }

        ImGui::InputTextWithHint("##SearchComp", "Search component...", searchFilter, sizeof(searchFilter));
        ImGui::Separator();

        std::string filterLower = searchFilter;
        std::transform(filterLower.begin(), filterLower.end(), filterLower.begin(), ::tolower);

        // Собираем список уже установленных типов компонентов на текущей сущности
        const auto& existingComponents = selectedEntity->GetComponents();

        for (const auto& [rawTypeName, createFn] : creator::components)
        {
            std::string displayName = FormatComponentName(rawTypeName);

            // Фильтр по строке поиска
            if (!filterLower.empty())
            {
                std::string nameLower = displayName;
                std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
                if (nameLower.find(filterLower) == std::string::npos)
                    continue;
            }

            // Проверяем, есть ли уже такой компонент у entity
            bool alreadyHas = false;
            for (const auto& [existingType, existingComp] : existingComponents)
            {
                if (existingComp && std::string(typeid(*existingComp).name()) == rawTypeName)
                {
                    alreadyHas = true;
                    break;
                }
            }

            // Если компонент уже добавлен — делаем пункт неактивным (серым)
            if (alreadyHas) ImGui::BeginDisabled();

            if (ImGui::MenuItem(displayName.c_str()))
            {
                undoManager->RecordSnapshot();
                createFn(selectedEntity);
                ImGui::CloseCurrentPopup();
            }

            if (alreadyHas) ImGui::EndDisabled();
        }

        ImGui::EndPopup();
    }
}