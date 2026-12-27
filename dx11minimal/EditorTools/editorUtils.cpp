#include "editorUtils.h"

#include "editorGlobals.h"
#include "../Engine/Lib/serializer.h"


std::string FormatComponentName(const std::string& rawName)
{
    size_t spacePos = rawName.find(' ');
    return (spacePos != std::string::npos) ? rawName.substr(spacePos + 1) : rawName;
}


// В editorUtils.cpp — общая отрисовка поиска и списка компонентов
void DrawAddComponentList(UndoManager* undoManager)
{
    if (!selectedEntity) return;

    static char searchFilter[64] = "";
    if (ImGui::IsWindowAppearing())
    {
        searchFilter[0] = '\0';
        ImGui::SetKeyboardFocusHere();
    }

    ImGui::InputTextWithHint("##SearchComp", "Search component...", searchFilter, sizeof(searchFilter));
    ImGui::Separator();

    std::string filterLower = searchFilter;
    std::transform(filterLower.begin(), filterLower.end(), filterLower.begin(), ::tolower);

    const auto& existingComponents = selectedEntity->GetComponents();

    for (const auto& [rawTypeName, createFn] : creator::components)
    {
        std::string displayName = FormatComponentName(rawTypeName);

        if (!filterLower.empty())
        {
            std::string nameLower = displayName;
            std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
            if (nameLower.find(filterLower) == std::string::npos)
                continue;
        }

        bool alreadyHas = false;
        for (const auto& [existingType, existingComp] : existingComponents)
        {
            if (existingComp && std::string(typeid(*existingComp).name()) == rawTypeName)
            {
                alreadyHas = true;
                break;
            }
        }

        if (alreadyHas) ImGui::BeginDisabled();

        if (ImGui::MenuItem(displayName.c_str()))
        {
            undoManager->RecordSnapshot();
            createFn(selectedEntity);
            ImGui::CloseCurrentPopup();
        }

        if (alreadyHas) ImGui::EndDisabled();
    }
}