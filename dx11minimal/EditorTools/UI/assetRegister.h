#pragma once

#include <unordered_map>
#include <string>

namespace assetRegister
{
    using AssetDict = std::unordered_map<std::string, int>;

    // Карта: имя поля в JSON -> список вариантов
    extern std::unordered_map<std::string, const AssetDict*> assetMap;

    void InitAssetRegister();
}