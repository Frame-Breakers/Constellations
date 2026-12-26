#pragma once

#include <unordered_map>
#include <string>

namespace enumRegister
{
    struct EnumOption
    {
        int value;
        const char* name;
    };

    // Карта: имя поля в JSON (например, "compress" или "collisionGroup") -> список вариантов
    extern std::unordered_map<std::string, std::vector<EnumOption>> enumMap;

    void InitEnumRegistry();
}