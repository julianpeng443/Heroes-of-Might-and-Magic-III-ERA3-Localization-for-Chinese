#pragma once
#include <windows.h>
#include <vector>
#include <cstdint>
#include "EraApi.h"

extern std::vector<uint8_t> F10;
extern std::vector<uint8_t> F16;
extern std::vector<uint8_t> F24;

void InitFont(HMODULE hModule);
void InitTextOutHooks();

extern "C" {
    extern int DialogResult;
    void __stdcall DoMyTextOut_New(const char* str, int Surface, int x, int y, int BoxWidth, int BoxHeight, int ColorA, int Mode, int hfont, int unknow);
    void __stdcall DoMyDialog(int hfont, int MaxWidth, const char* s);
}
