#pragma once

extern "C" {
    void __stdcall MyTextOut_New();
    void __stdcall MyCutWidth();
    void __stdcall MyWordWarp();
    void __stdcall MyDialog();
    void __stdcall EngTextOut(int hfont, int assic, int surface, int x, int y, int color);
}
