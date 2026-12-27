#ifndef __IME_UI_H__
#define __IME_UI_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct HWND__;
struct tagRECT;

/* The user interface for input method editors that comes with the samples of the DirectX SDK, as far as this program uses it. The SDK's own
   header is not part of this source: these declarations are written after the code that calls it, only the names are those of the SDK. */

/* ---------- types */

class CImeUiFont_Base
{
public:
	virtual void SetHeight(unsigned int height) {}
	virtual void SetColor(unsigned long color) = 0;
	virtual void SetPosition(int x, int y) = 0;
	virtual void GetTextExtent(wchar_t const *string, unsigned long *width, unsigned long *height) = 0;
	virtual void DrawTextW(wchar_t const *string) = 0;
};

struct IMEUI_APPEARANCE
{
	unsigned long symbolColor;
	unsigned long symbolColorOff;
	unsigned long symbolColorText;
	byte symbolHeight;
	byte symbolTranslucence;
	byte symbolPlacement;
	CImeUiFont_Base *symbolFont;
	unsigned long candColorBase;
	unsigned long candColorBorder;
	unsigned long candColorText;
	unsigned long compColorInput;
	unsigned long compColorTargetConv;
	unsigned long compColorConverted;
	unsigned long compColorTargetNotConv;
	unsigned long compColorInputErr;
	byte compTranslucence;
	unsigned long compColorText;
	byte caretWidth;
	byte caretYMargin;
};

struct IMEUI_VERTEX
{
	real sx;
	real sy;
	real sz;
	real rhw;
	unsigned long color;
	unsigned long specular;
	real tu;
	real tv;
};

/* ---------- prototypes */

bool ImeUi_Initialize(HWND__ *window, bool disable);
void ImeUi_Uninitialize(void);
void ImeUi_SetAppearance(IMEUI_APPEARANCE const *appearance);
void ImeUi_SetScreenDimension(unsigned int width, unsigned int height);
void ImeUi_EnableIme(bool enable);
void ImeUi_FinalizeString(bool send);
void ImeUi_ToggleLanguageBar(int restore);
bool ImeUi_GetCaretStatus(void);
void ImeUi_SetCaretPosition(unsigned int x, unsigned int y);
void ImeUi_SetCompStringAppearance(CImeUiFont_Base *font, unsigned long color, tagRECT const *bounds);

/* ---------- globals */

extern void (*ImeUiCallback_DrawRect)(int x1, int y1, int x2, int y2, unsigned long color);
extern void *(__cdecl *ImeUiCallback_Malloc)(size_t size);
extern void (__cdecl *ImeUiCallback_Free)(void *pointer);
extern void (*ImeUiCallback_DrawFans)(IMEUI_VERTEX const *vertices, unsigned int vertex_count);

#endif // __IME_UI_H__
