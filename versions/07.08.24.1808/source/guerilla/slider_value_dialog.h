#ifndef __SLIDER_VALUE_DIALOG_H__
#define __SLIDER_VALUE_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class slider_value_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(slider_value_dialog)

public:
	slider_value_dialog();

	enum
	{
		IDD = IDD_SLIDER_VALUE
	};

	virtual int create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()
};

#endif // __SLIDER_VALUE_DIALOG_H__
