#ifndef __BITMAP_VIEW_H__
#define __BITMAP_VIEW_H__
#pragma once

/* ---------- headers */

#include <afxtempl.h>
#include "guerilla/resource.h"

/* ---------- types */

class bitmap_view_doc;

class c_bitmap_view_plate
{
public:
	c_bitmap_view_plate();

	void set_bitmap(bitmap_view_doc *document, int plate_index, int mipmap_index, int bitmap_index);
	void draw(CDC *destination, CPoint position, CRect const &clip_rect, int zoom);

	CBitmap *m_default_bitmap;
	CDC m_dc;
	BITMAP m_bitmap;
	bool m_valid;
};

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

	bitmap_view_doc* GetDocument() const;

	virtual void OnInitialUpdate();
	virtual BOOL PreTranslateMessage(MSG* message);
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dump_context) const;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual void OnDraw(CDC* dc);
	virtual void OnUpdate(CView* sender, LPARAM hint, CObject* hint_object);

	afx_msg void OnSelchangeBitmapBox();
	afx_msg void OnSelchangeMipmapBox();
	afx_msg void OnSelchangeZoomBox();
	afx_msg void OnMouseMove(UINT flags, CPoint point);

	DECLARE_MESSAGE_MAP()

private:
	void ResetBitmapBoxes();

	CArray<c_bitmap_view_plate, c_bitmap_view_plate const&> m_plates;
	CToolTipCtrl m_tool_tip;
	CComboBox m_zoom_box;
	CComboBox m_mipmap_box;
	CComboBox m_bitmap_box;
	CStatic m_bitmap_window;
	int m_bitmap_index;
	int m_alpha_index;
	int m_zoom_index;
	CEdit unknown_260;
};

#endif // __BITMAP_VIEW_H__
