#ifndef __FLAGS_DIALOG_H__
#define __FLAGS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- constants */

enum
{
	MAXIMUM_FLAGS_PER_FLAGS_DIALOG = 32
};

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

	DECLARE_MESSAGE_MAP()

	bool m_flag_can_be_modified[MAXIMUM_FLAGS_PER_FLAGS_DIALOG];
};

#endif // __FLAGS_DIALOG_H__
