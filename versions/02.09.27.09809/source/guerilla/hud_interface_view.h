#ifndef __HUD_INTERFACE_VIEW_H__
#define __HUD_INTERFACE_VIEW_H__
#pragma once

/* ---------- headers */

#include "guerilla/hud_interface_view_doc.h"

/* ---------- types */

class hud_interface_view : public CView
{
	DECLARE_DYNCREATE(hud_interface_view)

public:
	virtual void OnInitialUpdate();

protected:
	hud_interface_view();
	virtual ~hud_interface_view();

	virtual void OnDraw(CDC* dc);

	afx_msg void OnSetFocus(CWnd* old_window);

	DECLARE_MESSAGE_MAP()

	CDC m_bitmap_dc;
};

#endif // __HUD_INTERFACE_VIEW_H__
