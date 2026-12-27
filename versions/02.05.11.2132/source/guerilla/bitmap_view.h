#ifndef __BITMAP_VIEW_H__
#define __BITMAP_VIEW_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

/* ---------- types */

class bitmap_view_doc;

class bitmap_view : public CFormView
{
	DECLARE_DYNCREATE(bitmap_view)

protected:
	bitmap_view();
	virtual ~bitmap_view();

public:
	enum
	{
		IDD = IDD_BITMAP_VIEW
	};

	bitmap_view_doc* GetDocument() { return (bitmap_view_doc*)m_pDocument; }

	virtual void OnInitialUpdate();
	virtual BOOL PreTranslateMessage(MSG* message);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual void OnDraw(CDC* dc);

	afx_msg void OnSelchangeBitmapBox();
	afx_msg void OnSelchangeMipmapBox();
	afx_msg void OnSelchangeZoomBox();
	afx_msg void OnMouseMove(UINT flags, CPoint point);

	DECLARE_MESSAGE_MAP()

private:
	void ResetBitmapBoxes();

	CDC m_bitmap_dc;
	BITMAP m_bitmap;
	CToolTipCtrl m_tool_tip;
	CComboBox m_zoom_box;
	CComboBox m_mipmap_box;
	CComboBox m_bitmap_box;
	CStatic m_bitmap_window;
	int m_bitmap_index;
	int m_alpha_index;
	int m_zoom_index;
	CEdit unknown_274;
};

#endif // __BITMAP_VIEW_H__
