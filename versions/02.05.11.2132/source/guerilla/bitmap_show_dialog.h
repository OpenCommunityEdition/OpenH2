#ifndef __BITMAP_SHOW_DIALOG_H__
#define __BITMAP_SHOW_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCButton.h"
#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

class bitmap_show_dialog : public field_dialog
{
	DECLARE_DYNCREATE(bitmap_show_dialog)

public:
	bitmap_show_dialog();

	enum
	{
		IDD = IDD_BITMAP_SHOW
	};

	virtual int create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnShowBitmap();

	DECLARE_MESSAGE_MAP()

	FieldCButton m_show_bitmap;
};

#endif // __BITMAP_SHOW_DIALOG_H__
