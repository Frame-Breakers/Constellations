#include "logging.h"
#include <windows.h>
#include <debugapi.h>

void Log(const char* message)
{
	OutputDebugStringA(message);
}

void Log(const std::string& message)
{
	OutputDebugStringA(message.c_str());
}

void Log(const bool flag)
{
	OutputDebugStringA(flag ? "True" : "False");
	OutputDebugStringA("\n");
}
