#ifndef __ABOUT_DIALOG_H__
#define __ABOUT_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

/* ---------- types */

class about_dialog : public CDialog
{
public:
	about_dialog(CWnd* parent = NULL);

	enum
	{
		IDD = IDD_ABOUT
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __ABOUT_DIALOG_H__
