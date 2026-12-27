#ifndef __DIALOG_UTILITIES_H__
#define __DIALOG_UTILITIES_H__
#pragma once

/* ---------- types */

class c_dialog_control_list
{
public:
	void enable(CWnd* dialog) const;
	void disable(CWnd* dialog) const;
	void show(CWnd* dialog) const;
	void hide(CWnd* dialog) const;

	/* public and without a constructor, because the lists are constants in .rdata */
	const long* m_control_ids;
	long m_control_count;
};

/* ---------- prototypes */

void draw_combo_box_item(DRAWITEMSTRUCT* draw_item, const wchar_t* text);

#endif // __DIALOG_UTILITIES_H__
