#include <windows.h>
#include <cstdint>
#include <cstring>
#include "EraApi.h"
#include "TextOut.h"
#include "H32GameFunction.h"

namespace {
    int GetH3Version() {
        uint8_t buf[8] = { 0 };
        SIZE_T bytesRead = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(0x004F8701), buf, 8, &bytesRead)) {
            return 0;
        }
        const uint8_t expected[8] = { 0x2D, 0x49, 0x9C, 0x00, 0x00, 0x74, 0x7C, 0x83 };
        if (std::memcmp(buf, expected, 8) == 0) {
            return 32;
        }
        return 0;
    }

    void WritePatch(uintptr_t address, const void* data, size_t size) {
        SIZE_T bytesWritten = 0;
        WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<LPVOID>(address), data, size, &bytesWritten);
    }

    void InstallJmp(uintptr_t srcAddr, void* dstFunc, size_t nopCount) {
        uint8_t jmpOpcode = 0xE9;
        int32_t relAddr = reinterpret_cast<intptr_t>(dstFunc) - static_cast<intptr_t>(srcAddr + 5);
        WritePatch(srcAddr, &jmpOpcode, 1);
        WritePatch(srcAddr + 1, &relAddr, 4);

        uint8_t nop = 0x90;
        for (size_t i = 0; i < nopCount; ++i) {
            WritePatch(srcAddr + 5 + i, &nop, 1);
        }
    }

    void BeginWork1(HMODULE hModule) {
        if (GetH3Version() != 32) return;

        InitEraApi();
        InitTextOutHooks();
        InitFont(hModule);

        InstallJmp(0x004B5A32, reinterpret_cast<void*>(&MyCutWidth), 3);
        InstallJmp(0x004B5202, reinterpret_cast<void*>(&MyTextOut_New), 1);

        const uint8_t data4[8] = { 0xB8, 0x80, 0x01, 0x00, 0x00, 0x90, 0x90, 0x90 };
        WritePatch(0x004F6569, data4, 8);
        WritePatch(0x004F6599, data4, 8);

        InstallJmp(0x004B57AB, reinterpret_cast<void*>(&MyWordWarp), 4);
        InstallJmp(0x004B5580, reinterpret_cast<void*>(&MyDialog), 1);
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        BeginWork1(hModule);
    }
    return TRUE;
}
