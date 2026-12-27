#ifndef __FIELD_DIALOG_NAMED_H__
#define __FIELD_DIALOG_NAMED_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"

/* ---------- types */

class field_dialog_named : public field_dialog
{
	DECLARE_DYNAMIC(field_dialog_named)

public:
	field_dialog_named();

protected:
	virtual int create(CWnd* parent, UINT template_id, field_information* field_info, short field_type);
	virtual void DoDataExchange(CDataExchange* data_exchange);

	CStatic m_name;
};

#endif // __FIELD_DIALOG_NAMED_H__
