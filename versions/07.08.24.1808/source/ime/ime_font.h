#ifndef __IME_FONT_H__
#define __IME_FONT_H__
#pragma once

/* ---------- headers */

#include "ime/ime_ui.h"
#include "math/integer_math.h"
#include "text/draw_string.h"

/* ---------- classes */

/* The fonts of the game for the texts of the input method editor. The name of the class is that of its type information, those of its members are ours,
   but for the virtual ones, which are those of the SDK (DrawText is a macro of Windows). */
class ime_font :
	public CImeUiFont_Base
{
public:
	virtual void SetHeight(unsigned int height);
	virtual void SetColor(unsigned long color);
	virtual void SetPosition(int x, int y);
	virtual void GetTextExtent(wchar_t const *string, unsigned long *width, unsigned long *height);
	virtual void DrawTextW(wchar_t const *string);

	void set_font(e_font_id font);
	void set_format(e_text_style style, e_text_justification justification, unsigned long flags);
	void set_window_bounds(rectangle2d const *window_bounds);
	void set_depth(real depth);
	void set_scale(real scale);

private:
	unsigned int m_height;
	unsigned long m_color;
	int m_x;
	int m_y;
	e_font_id m_font;
	e_text_style m_style;
	e_text_justification m_justification;
	unsigned long m_flags;
	rectangle2d m_window_bounds;
	real m_depth;
	real m_scale;
};

/* until user_interface_widget_text_entry.cpp and virtual_keyboard.cpp use the right name */
typedef ime_font c_ime_font;

#endif // __IME_FONT_H__
