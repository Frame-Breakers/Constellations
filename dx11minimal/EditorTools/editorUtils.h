#pragma once

#include "UndoManager.h"
#include <string>


std::string FormatComponentName(const std::string& rawName); // Убирает "struct " или "class " из typeid().name() для красивого заголовка
void DrawAddComponentList(UndoManager* undoManager); // Обрабатывает всплывающее окно со списком компонентов для добавления