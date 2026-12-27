#ifndef __TAG_DIALOG_H__
#define __TAG_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog_named.h"

/* ---------- types */

class tag_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(tag_dialog)

public:
	tag_dialog();

	virtual BOOL create(CWnd* parent, field_information* field);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

	CEdit m_edit;
};

#endif // __TAG_DIALOG_H__
