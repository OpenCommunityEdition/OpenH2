#ifndef __TRANSPARENT_STATIC_H__
#define __TRANSPARENT_STATIC_H__
#pragma once

/* ---------- types */

class transparent_static : public CStatic
{
	DECLARE_DYNCREATE(transparent_static)

public:
	transparent_static();
	virtual ~transparent_static();

	void set_single_line(BOOL single_line);
	int get_preferred_height();

	virtual WNDPROC* GetSuperWndProcAddr();

private:
	afx_msg void OnNcDestroy();
	afx_msg BOOL OnEraseBkgnd(CDC* dc);
	afx_msg void OnPaint();
	afx_msg void OnEnable(BOOL enable);

	static BOOL Register();

	CFont* m_font;
	BOOL m_single_line;

protected:
	static BOOL m_bRegistered;

	DECLARE_MESSAGE_MAP()
};

#endif // __TRANSPARENT_STATIC_H__
