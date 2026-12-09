#pragma once
#include <windows.h>
#include <cstdint>

#pragma pack(push, 1)
struct TBinaryTreeItem {
    void** VTable;
    char Name[12];
    int32_t NameEnd;
    int32_t ItemType;
    int32_t RefCount;
};

struct TFontCharInfo {
    int32_t SpaceBefore;
    int32_t Width;
    int32_t SpaceAfter;
};

struct TFontItem : public TBinaryTreeItem {
    char FirstChar;
    char LastChar;
    uint8_t BppDepth;
    uint8_t XSpace;
    uint8_t YSpace;
    uint8_t Height;
    uint8_t Unk1[26];
    TFontCharInfo CharInfos[256];
    int32_t CharDataOffsets[256];
    uint8_t Unk2[28];
    uint16_t Color16Table[256];
    int8_t* CharsDataPtr;
};
#pragma pack(pop)

typedef int(__stdcall* TGraphemWidthEstimator)(TFontItem* Font);

typedef int(__stdcall* FnChineseGetCharColor)();
typedef void(__stdcall* FnChineseGotoNextChar)();
typedef void(__stdcall* FnChineseSetTextAlignmentParamPtr)(int* NewParamPtr);
typedef void(__stdcall* FnSetChineseGraphemWidthEstimator)(TGraphemWidthEstimator Estimator);
typedef void(__stdcall* FnUpdateTextAttrsFromNextChar)();

extern FnChineseGetCharColor ChineseGetCharColor;
extern FnChineseGotoNextChar ChineseGotoNextChar;
extern FnChineseSetTextAlignmentParamPtr ChineseSetTextAlignmentParamPtr;
extern FnSetChineseGraphemWidthEstimator SetChineseGraphemWidthEstimator;
extern FnUpdateTextAttrsFromNextChar UpdateTextAttrsFromNextChar;

bool InitEraApi();
