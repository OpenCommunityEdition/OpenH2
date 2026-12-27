#ifndef __FLAGS_DIALOG_H__
#define __FLAGS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class flags_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(flags_dialog)

public:
	flags_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_FLAGS
	};

	CCheckListBox m_flags_list;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();

	bool can_flag_be_modified(long flag_index);

	DECLARE_MESSAGE_MAP()
};

#endif // __FLAGS_DIALOG_H__
