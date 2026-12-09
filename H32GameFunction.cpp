#include "H32GameFunction.h"
#include "TextOut.h"

extern "C" {

extern int32_t DialogResult;

__attribute__((naked)) void __stdcall MyTextOut_New() {
    __asm__ __volatile__ (
        ".intel_syntax noprefix\n\t"
        "pushad\n\t"
        "push dword ptr [ebp + 0x28]\n\t" // 通常為 -1
        "push ecx\n\t"                     // hfont
        "push dword ptr [ebp + 0x24]\n\t" // 對齊方式，5 為置中
        "push dword ptr [ebp + 0x20]\n\t" // ColorA
        "push dword ptr [ebp + 0x1C]\n\t" // height
        "push dword ptr [ebp + 0x18]\n\t" // width
        "push dword ptr [ebp + 0x14]\n\t" // y
        "push dword ptr [ebp + 0x10]\n\t" // x
        "push dword ptr [ebp + 0x0C]\n\t" // surface
        "push dword ptr [ebp + 0x08]\n\t" // pansichar
        "call _DoMyTextOut_New@40\n\t"
        "popad\n\t"
        "mov esi, 0x004B54EF\n\t"
        "jmp esi\n\t"
        ".att_syntax prefix\n\t"
    );
}

__attribute__((naked)) void __stdcall MyCutWidth() {
    __asm__ __volatile__ (
        ".intel_syntax noprefix\n\t"
        "cmp al, 160\n\t"
        "jbe 1f\n\t"
        "cmp byte ptr [ecx + 1], 160\n\t"
        "jbe 1f\n\t"
        "jmp 2f\n\t"
        "1:\n\t"
        "mov edx, dword ptr [ebp - 0x20]\n\t"
        "and eax, 0x0FF\n\t"
        "mov edi, 0x004B5A3A\n\t"
        "jmp edi\n\t"
        "2:\n\t"
        "mov edx, dword ptr [ebp - 0x20]\n\t"
        "mov eax, 0x10\n\t"
        "add esi, eax\n\t"
        "add ecx, 2\n\t"
        "mov dword ptr [ebp - 0x14], esi\n\t"
        "mov dword ptr [ebp - 0x18], ecx\n\t"
        "mov edi, 0x004B5A5B\n\t"
        "jmp edi\n\t"
        ".att_syntax prefix\n\t"
    );
}

__attribute__((naked)) void __stdcall MyWordWarp() {
    __asm__ __volatile__ (
        ".intel_syntax noprefix\n\t"
        "cmp dl, 0xA0\n\t"
        "jbe 1f\n\t"
        "cmp byte ptr [esi + 1], 0xA0\n\t"
        "jbe 1f\n\t"
        "jmp 2f\n\t"
        "1:\n\t"
        "and edx, 0x0FF\n\t"
        "add edx, 5\n\t"
        "mov edi, 0x004B57B4\n\t"
        "jmp edi\n\t"
        "2:\n\t"
        "add esi, 2\n\t"
        "mov edi, 0x004B57CD\n\t"
        "jmp edi\n\t"
        ".att_syntax prefix\n\t"
    );
}

__attribute__((naked)) void __stdcall MyDialog() {
    __asm__ __volatile__ (
        ".intel_syntax noprefix\n\t"
        "pushad\n\t"
        "mov ebp, esp\n\t"
        "push dword ptr [ebp + 0x24]\n\t"
        "push dword ptr [ebp + 0x28]\n\t"
        "push ecx\n\t"
        "call _DoMyDialog@12\n\t"
        "mov esp, ebp\n\t"
        "popad\n\t"
        "mov eax, dword ptr [_DialogResult]\n\t"
        "ret 8\n\t"
        ".att_syntax prefix\n\t"
    );
}

__attribute__((naked)) void __stdcall EngTextOut(int32_t hfont, int32_t assic, int32_t surface, int32_t x, int32_t y, int32_t color) {
    __asm__ __volatile__ (
        ".intel_syntax noprefix\n\t"
        "push ebp\n\t"
        "mov ebp, esp\n\t"
        "push dword ptr [ebp + 0x1C]\n\t"
        "push dword ptr [ebp + 0x18]\n\t"
        "push dword ptr [ebp + 0x14]\n\t"
        "push dword ptr [ebp + 0x10]\n\t"
        "push dword ptr [ebp + 0x0C]\n\t"
        "mov ecx, dword ptr [ebp + 0x08]\n\t"
        "mov eax, 0x004B4F00\n\t"
        "call eax\n\t"
        "pop ebp\n\t"
        "ret 0x18\n\t"
        ".att_syntax prefix\n\t"
    );
}

} // extern "C"
