#ifndef __BLOCK_INDENT_H__
#define __BLOCK_INDENT_H__
#pragma once

/* ---------- types */

class block_indent : public CStatic
{
	DECLARE_DYNCREATE(block_indent)

public:
	block_indent();
	virtual ~block_indent();

	void set_colors(COLORREF fill_color, COLORREF top_left_color, COLORREF bottom_right_color);
	void set_draw_top_line(BOOL draw_top_line);

	virtual WNDPROC* GetSuperWndProcAddr();

private:
	afx_msg void OnNcDestroy();
	afx_msg BOOL OnEraseBkgnd(CDC* dc);
	afx_msg void OnPaint();
	afx_msg void OnEnable(BOOL enable);

	static BOOL Register();

	BOOL m_draw_top_line;
	COLORREF m_fill_color;
	COLORREF m_top_left_color;
	COLORREF m_bottom_right_color;

protected:
	static BOOL m_bRegistered;

	DECLARE_MESSAGE_MAP()
};

#endif // __BLOCK_INDENT_H__
