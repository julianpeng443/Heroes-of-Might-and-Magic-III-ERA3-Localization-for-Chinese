#include "TextOut.h"
#include "H32GameFunction.h"
#include <fstream>
#include <string>
#include <cmath>
#include <algorithm>

FnChineseGetCharColor ChineseGetCharColor = nullptr;
FnChineseGotoNextChar ChineseGotoNextChar = nullptr;
FnChineseSetTextAlignmentParamPtr ChineseSetTextAlignmentParamPtr = nullptr;
FnSetChineseGraphemWidthEstimator SetChineseGraphemWidthEstimator = nullptr;
FnUpdateTextAttrsFromNextChar UpdateTextAttrsFromNextChar = nullptr;

std::vector<uint8_t> F12;
std::vector<uint8_t> F16;
std::vector<uint8_t> F24;

extern "C" {
    int DialogResult = 0;
}

namespace {
    constexpr int ALPHA_CHANNEL_MASK_32        = 0xFF000000;
    constexpr int RED_BLUE_CHANNELS_MASK_32    = 0x00FF00FF;
    constexpr int GREEN_CHANNEL_MASK_32        = 0x0000FF00;
    constexpr int ALPHA_GREEN_CHANNELS_MASK_32 = (ALPHA_CHANNEL_MASK_32 | GREEN_CHANNEL_MASK_32);
    constexpr int FULLY_OPAQUE_MASK32          = 0xFF000000;

    constexpr int Font24Width  = 28;
    constexpr int Font24Height = 25;

    constexpr int Font16Width  = 16;
    constexpr int Font16Height = 16;

    constexpr int Font11Width  = 12;
    constexpr int Font11Height = 12;

    constexpr uint16_t TEXTMODE_15BITS = 0x3E0;
    constexpr uint16_t TEXTMODE_16BITS = 0x7E0;

    int BytesPerPixel = 2;
    uint16_t* TextColorMode = reinterpret_cast<uint16_t*>(0x694DB0);

    using ColorConvertFn = int(*)(int);
    ColorConvertFn Color16To32 = nullptr;
    ColorConvertFn Color32To16 = nullptr;

    TFontItem* PrevFont = nullptr;
    int PrevFontWidth = 0;
    int PrevFontHeight = 0;

    bool LoadFileToVector(const std::string& filePath, std::vector<uint8_t>& buffer) {
        std::ifstream file(filePath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return false;
        std::streamsize size = file.tellg();
        if (size <= 0) return false;
        file.seekg(0, std::ios::beg);
        buffer.resize(static_cast<size_t>(size));
        return file.read(reinterpret_cast<char*>(buffer.data()), size).good();
    }

    void UpdateBytesPerPixel() {
        BytesPerPixel = *reinterpret_cast<uint8_t*>(0x5FA228 + 3);
    }

    int Color32To15Func(int Color32) {
        return ((Color32 & 0x0000F8) >> 3) |
               ((Color32 & 0x00F800) >> 6) |
               ((Color32 & 0xF80000) >> 9);
    }

    int Color32To16Func(int Color32) {
        return ((Color32 & 0x0000F8) >> 3) |
               ((Color32 & 0x00FC00) >> 5) |
               ((Color32 & 0xF80000) >> 8);
    }

    int Color16To32Func(int Color16) {
        return ((((Color16 & 0x1F) << 3) |
                 ((Color16 & 0x7E0) << 5) |
                 ((Color16 & 0xF800) << 8) |
                 FULLY_OPAQUE_MASK32) & 0xFFF8FCF8);
    }

    int Color15To32Func(int Color15) {
        return ((((Color15 & 0x1F) << 3) |
                 ((Color15 & 0x3E0) << 6) |
                 ((Color15 & 0xF800) << 9) |
                 FULLY_OPAQUE_MASK32) & 0xFFF8F8F8);
    }

    int PremultiplyColorChannelsByAlpha(int Color32) {
        uint32_t uColor = static_cast<uint32_t>(Color32);
        uint32_t AlphaChannel = uColor & ALPHA_CHANNEL_MASK_32;
        uint32_t ColorOpacity = AlphaChannel >> 24;
        uint32_t rb = ((ColorOpacity * (uColor & RED_BLUE_CHANNELS_MASK_32)) >> 8) & RED_BLUE_CHANNELS_MASK_32;
        uint32_t g  = ((ColorOpacity * (uColor & GREEN_CHANNEL_MASK_32)) >> 8) & GREEN_CHANNEL_MASK_32;
        return static_cast<int>(rb | g | AlphaChannel);
    }

    int AlphaBlendWithPremultiplied32(int FirstColor32, int SecondColor32Premultiplied) {
        uint32_t c1 = static_cast<uint32_t>(FirstColor32);
        uint32_t c2 = static_cast<uint32_t>(SecondColor32Premultiplied);
        uint32_t SecondColorOpacity = 255 - ((c2 & ALPHA_CHANNEL_MASK_32) >> 24);

        uint32_t rb = ((SecondColorOpacity * (c1 & RED_BLUE_CHANNELS_MASK_32)) >> 8) & RED_BLUE_CHANNELS_MASK_32;
        uint32_t ag = (SecondColorOpacity * ((c1 & ALPHA_GREEN_CHANNELS_MASK_32) >> 8)) & ALPHA_GREEN_CHANNELS_MASK_32;
        return static_cast<int>((rb | ag) + c2);
    }

    void GetQWCode(const char* HZ, uint16_t& Q, uint16_t& W) {
        uint8_t b0 = static_cast<uint8_t>(HZ[0]);
        uint8_t b1 = static_cast<uint8_t>(HZ[1]);
        Q = b0 - 160;
        W = (b1 > 160) ? (b1 - 160) : 1;
    }

    inline void DrawPixel(int Surface, int drawX, int drawY, int ScanlineSize, int Color) {
        int xy = drawY * ScanlineSize + drawX * BytesPerPixel;
        uintptr_t baseAddr = *reinterpret_cast<uintptr_t*>(Surface + 0x30);
        uint8_t* OutPixelPtr = reinterpret_cast<uint8_t*>(baseAddr + xy);

        if (BytesPerPixel == sizeof(int)) {
            int* pPix = reinterpret_cast<int*>(OutPixelPtr);
            *pPix = AlphaBlendWithPremultiplied32(*pPix, Color);
        } else {
            uint16_t* pPix = reinterpret_cast<uint16_t*>(OutPixelPtr);
            *pPix = static_cast<uint16_t>(Color32To16(AlphaBlendWithPremultiplied32(Color16To32(*pPix), Color)));
        }
    }

    void MakeChar16(int StartY, int StartX, int Surface, const char* HZ, int Color) {
        if (F16.empty()) return;
        int ScanlineSize = *reinterpret_cast<int*>(Surface + 0x2C);
        uint16_t Q, W;
        GetQWCode(HZ, Q, W);
        size_t OffSet = static_cast<size_t>((94 * (Q - 1) + (W - 1)) * 32);
        if (OffSet + 32 > F16.size()) return;

        int x = 0, y = 0;
        for (int i = 0; i < 32; ++i) {
            uint8_t temp = F16[OffSet + i];
            for (int j = 0; j < 8; ++j) {
                if ((temp & 0x80) != 0) {
                    DrawPixel(Surface, StartX + x, StartY + y, ScanlineSize, Color);
                }
                ++x;
                if (x > 15) {
                    x = 0;
                    ++y;
                }
                temp <<= 1;
            }
        }
    }

    void MakeChar10(int StartY, int StartX, int Surface, const char* HZ, int Color) {
        if (F12.empty()) return;
        int ScanlineSize = *reinterpret_cast<int*>(Surface + 0x2C);
        uint16_t Q, W;
        GetQWCode(HZ, Q, W);
        size_t OffSet = static_cast<size_t>((94 * (Q - 1) + (W - 1)) * 24);
        if (OffSet + 24 > F12.size()) return;

        int x = 0, y = 0;
        for (int i = 0; i < 24; ++i) {
            uint8_t temp = F12[OffSet + i];
            for (int j = 0; j < 8; ++j) {
                if ((temp & 0x80) != 0) {
                    DrawPixel(Surface, StartX + x, StartY + y, ScanlineSize, Color);
                }
                ++x;
                if (x > 15) {
                    x = 0;
                    ++y;
                }
                temp <<= 1;
            }
        }
    }

    void MakeChar24(int StartY, int StartX, int Surface, const char* HZ, int Color) {
        if (F24.empty()) return;
        int ScanlineSize = *reinterpret_cast<int*>(Surface + 0x2C);
        uint16_t Q, W;
        GetQWCode(HZ, Q, W);
        size_t OffSet = static_cast<size_t>((94 * (Q - 1) + (W - 1)) * 72);
        if (OffSet + 72 > F24.size()) return;

        int x = 0, y = 0;
        for (int i = 0; i < 72; ++i) {
            uint8_t temp = F24[OffSet + i];
            for (int j = 0; j < 8; ++j) {
                if ((temp & 0x80) != 0) {
                    DrawPixel(Surface, StartX + x, StartY + y, ScanlineSize, Color);
                }
                ++x;
                if (x > 23) {
                    x = 0;
                    ++y;
                }
                temp <<= 1;
            }
        }
    }

    int GetEngCharWidth(uint8_t Assic, uint32_t hfont) {
        uintptr_t temp = Assic * 0x0C + 0x3C + hfont;
        int* p = reinterpret_cast<int*>(temp);
        return p[0] + p[1] + p[2];
    }

    uint16_t GetColor(int ColorA) {
        return static_cast<uint16_t>((ColorA < 256) ? (ColorA + 9) : (ColorA - 256));
    }

    void __stdcall SetFont(TFontItem* Font, int& Width, int& Height) {
        if (Font == PrevFont) {
            Width = PrevFontWidth;
            Height = PrevFontHeight;
            return;
        }

        int fHeight = (Font->Height > 0) ? Font->Height : 16;
        int Font24Diff = std::abs(fHeight - Font24Height) * 1000 / fHeight;
        int Font16Diff = std::abs(fHeight - Font16Height) * 1000 / fHeight;
        int Font11Diff = std::abs(fHeight - Font11Height) * 1000 / fHeight;

        if ((Font24Diff <= Font16Diff) && (Font24Diff <= Font11Diff)) {
            Width = Font24Width;
            Height = Font24Height;
        } else if (Font16Diff <= Font11Diff) {
            Width = Font16Width;
            Height = Font16Height;
        } else {
            Width = Font11Width;
            Height = Font11Height;
        }

        PrevFont = Font;
        PrevFontWidth = Width;
        PrevFontHeight = Height;
    }

    int GetStrRowCount(const char* str, int hfont, int RowWidth) {
        if (!str || str[0] == '\0') return 0;

        int FontWidth = 0, FontHeight = 0;
        SetFont(reinterpret_cast<TFontItem*>(hfont), FontWidth, FontHeight);

        int i = 0;
        int Length = 0;
        int Row = 1;

        while (str[i] != '\0') {
            uint8_t c0 = static_cast<uint8_t>(str[i]);
            if (c0 == '{' || c0 == '}') {
                ++i;
            } else if (c0 == '\n') {
                ++i;
                Length = 0;
                if (str[i] != '\0') ++Row;
            } else if (c0 > 160 && static_cast<uint8_t>(str[i + 1]) > 160) {
                Length += FontWidth;
                i += 2;
                if (Length > RowWidth) {
                    Length = 0;
                    if (str[i] != '\0') ++Row;
                }
            } else {
                Length += GetEngCharWidth(c0, hfont);
                ++i;
                if (Length > RowWidth) {
                    Length = 0;
                    if (str[i] != '\0') ++Row;
                }
            }
        }
        return Row;
    }

    void DrawLineToPcx16(const char* str, int StrLen, int ColorA, int hfont, int y, int x, int Surface) {
        constexpr int DEF_COLOR = 0;
        int FontWidth = 0, FontHeight = 0;
        SetFont(reinterpret_cast<TFontItem*>(hfont), FontWidth, FontHeight);

        int i = 0;
        int cy = y;
        int cx = x;
        uint16_t ColorB = GetColor(ColorA);
        uint16_t ColorSel = 0;

        while (i < StrLen && str[i] != '\0' && str[i] != '\n') {
            if (str[i] != '\n' && str[i] != ' ') {
                if (ChineseGotoNextChar) ChineseGotoNextChar();
            }

            if (str[i] == '{') {
                ColorSel = 1;
            } else if (str[i] == '}') {
                ColorSel = 0;
            } else {
                uint8_t c0 = static_cast<uint8_t>(str[i]);
                uint8_t c1 = static_cast<uint8_t>(str[i + 1]);
                if (c0 > 160 && c1 > 160) {
                    int Color = ChineseGetCharColor ? ChineseGetCharColor() : DEF_COLOR;
                    if (Color == DEF_COLOR) {
                        uint16_t palColor = *reinterpret_cast<uint16_t*>(hfont + (ColorB + ColorSel) * 2 + 0x1058);
                        Color = Color16To32(palColor);
                    } else {
                        Color = PremultiplyColorChannelsByAlpha(Color);
                    }

                    if (FontWidth == Font16Width) MakeChar16(cy, cx, Surface, &str[i], Color);
                    else if (FontWidth == Font11Width) MakeChar10(cy, cx, Surface, &str[i], Color);
                    else if (FontWidth == Font24Width) MakeChar24(cy, cx, Surface, &str[i], Color);

                    cx += FontWidth;
                    ++i;
                } else {
                    EngTextOut(hfont, c0, Surface, cx, cy, ColorB);
                    cx += GetEngCharWidth(c0, hfont);
                }
            }
            ++i;
        }
    }

    int __stdcall GraphemWidthEstimator(TFontItem* Font) {
        int Height = 0;
        if (Font == PrevFont) {
            return PrevFontWidth;
        } else {
            int Width = 0;
            SetFont(Font, Width, Height);
            return Width;
        }
    }
}

bool InitEraApi() {
    HMODULE hEra = GetModuleHandleA("era.dll");
    if (!hEra) hEra = LoadLibraryA("era.dll");
    if (!hEra) return false;

    ChineseGetCharColor = reinterpret_cast<FnChineseGetCharColor>(GetProcAddress(hEra, "ChineseGetCharColor"));
    ChineseGotoNextChar = reinterpret_cast<FnChineseGotoNextChar>(GetProcAddress(hEra, "ChineseGotoNextChar"));
    ChineseSetTextAlignmentParamPtr = reinterpret_cast<FnChineseSetTextAlignmentParamPtr>(GetProcAddress(hEra, "ChineseSetTextAlignmentParamPtr"));
    SetChineseGraphemWidthEstimator = reinterpret_cast<FnSetChineseGraphemWidthEstimator>(GetProcAddress(hEra, "SetChineseGraphemWidthEstimator"));
    UpdateTextAttrsFromNextChar = reinterpret_cast<FnUpdateTextAttrsFromNextChar>(GetProcAddress(hEra, "UpdateTextAttrsFromNextChar"));

    return (ChineseGetCharColor && ChineseGotoNextChar && ChineseSetTextAlignmentParamPtr &&
            SetChineseGraphemWidthEstimator && UpdateTextAttrsFromNextChar);
}

void InitFont(HMODULE hModule) {
    char path[MAX_PATH] = { 0 };
    GetModuleFileNameA(hModule, path, MAX_PATH);
    std::string dir(path);
    size_t pos = dir.find_last_of("\\/");
    if (pos != std::string::npos) {
        dir = dir.substr(0, pos + 1);
    }
    if (!LoadFileToVector(dir + "HZK12", F12)) {
        MessageBoxA(nullptr, "没有找到字体文件 HZK12", "WoGCN", MB_OK | MB_ICONERROR);
        return;
    }
    if (!LoadFileToVector(dir + "HZK16", F16)) {
        MessageBoxA(nullptr, "没有找到字体文件 HZK16", "WoGCN", MB_OK | MB_ICONERROR);
        return;
    }
    if (!LoadFileToVector(dir + "HZK24", F24)) {
        MessageBoxA(nullptr, "没有找到字体文件 HZK24", "WoGCN", MB_OK | MB_ICONERROR);
        return;
    }
    LoadFileToVector(dir + "HZK12", F12);
}

void InitTextOutHooks() {
    if (SetChineseGraphemWidthEstimator) {
        SetChineseGraphemWidthEstimator(GraphemWidthEstimator);
    }
}

extern "C" void __stdcall DoMyTextOut_New(const char* str, int Surface, int x, int y, int BoxWidth, int BoxHeight, int ColorA, int Mode, int hfont, int unknow) {
    if (ChineseSetTextAlignmentParamPtr) {
        ChineseSetTextAlignmentParamPtr(&Mode);
    }
    UpdateBytesPerPixel();

    if (*TextColorMode == TEXTMODE_15BITS) {
        Color32To16 = Color32To15Func;
        Color16To32 = Color15To32Func;
    } else if (*TextColorMode == TEXTMODE_16BITS) {
        Color32To16 = Color32To16Func;
        Color16To32 = Color16To32Func;
    } else {
        return;
    }

    int MaxRow = GetStrRowCount(str, hfont, BoxWidth);
    int FontWidth = 0, FontHeight = 0;
    SetFont(reinterpret_cast<TFontItem*>(hfont), FontWidth, FontHeight);

    int PosStart = 0;
    int PosEnd = 0;
    int Row = -1;
    int SpaceRow = -1;
    int Space = -1;

    while (str[PosEnd] != '\0') {
        ++Row;
        PosStart = PosEnd;
        int i = PosEnd;
        int l = 0;

        while (str[i] != '\0') {
            uint8_t c0 = static_cast<uint8_t>(str[i]);
            if (c0 == '\n') {
                ++i;
                break;
            } else if (c0 == '{' || c0 == '}') {
                ++i;
            } else if (c0 > 160 && static_cast<uint8_t>(str[i + 1]) > 160) {
                Space = i + 2;
                SpaceRow = Row;
                l += FontWidth;
                i += 2;

                if (l > BoxWidth) {
                    i -= 2;
                    l -= FontWidth;
                    break;
                }
            } else {
                if (c0 == ' ') {
                    Space = i + 1;
                    SpaceRow = Row;
                }
                l += GetEngCharWidth(c0, hfont);
                ++i;

                if (l > BoxWidth) {
                    if ((SpaceRow == Row) && (Space > -1)) {
                        for (int j = Space; j <= i - 1; ++j) {
                            l -= GetEngCharWidth(static_cast<uint8_t>(str[j]), hfont);
                        }
                        i = Space;
                        break;
                    } else {
                        l -= GetEngCharWidth(static_cast<uint8_t>(str[i]), hfont);
                        --i;
                        break;
                    }
                }
            }
        }

        PosEnd = i;
        int startX = x;
        int startY = y + FontHeight * Row;

        if (UpdateTextAttrsFromNextChar) {
            UpdateTextAttrsFromNextChar();
        }

        switch (Mode) {
            case 0: case 4: case 8:  startX = x; break;
            case 1: case 5: case 9:  startX = x + ((BoxWidth - l) / 2); break;
            case 2: case 6: case 10: startX = x + BoxWidth - l; break;
        }

        switch (Mode) {
            case 0: case 1: case 2: case 3:
                startY = y + FontHeight * Row;
                break;
            case 4: case 5: case 6: case 7:
                if (BoxHeight < MaxRow * FontHeight) {
                    if (BoxHeight < (FontHeight + FontHeight))
                        startY = y + (FontHeight * Row) + (BoxHeight - FontHeight) / 2;
                    else
                        startY = y + FontHeight * Row;
                } else {
                    startY = y + (FontHeight * Row) + (BoxHeight - MaxRow * FontHeight) / 2;
                }
                break;
            case 8: case 9: case 10: case 11:
                if (BoxHeight < MaxRow * FontHeight) {
                    if (BoxHeight < (FontHeight + FontHeight))
                        startY = y + (FontHeight * Row) + (BoxHeight - FontHeight) / 2;
                    else
                        startY = y + FontHeight * Row;
                } else {
                    startY = y + (FontHeight * Row) + BoxHeight - MaxRow * FontHeight;
                }
                break;
        }

        if ((startY + FontHeight > y + BoxHeight) && (Row > 0)) {
            return;
        }

        if (PosEnd - PosStart > 0) {
            DrawLineToPcx16(&str[PosStart], PosEnd - PosStart, ColorA, hfont, startY, startX, Surface);
        }
    }
}

extern "C" void __stdcall DoMyDialog(int hfont, int MaxWidth, const char* s) {
    DialogResult = GetStrRowCount(s, hfont, MaxWidth);
}
