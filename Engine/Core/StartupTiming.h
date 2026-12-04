#pragma once
#include <Windows.h>
#include <cstdio>

namespace Engine::StartupTiming {
bool Enabled();
double ProcessSeconds();
void Mark(const char* stage);
} // namespace Engine::StartupTiming
