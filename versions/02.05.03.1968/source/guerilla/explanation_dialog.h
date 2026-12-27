#ifndef __EXPLANATION_DIALOG_H__
#define __EXPLANATION_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/block_indent.h"
#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/transparent_static.h"

/* ---------- types */

class explanation_dialog : public field_dialog
{
	DECLARE_DYNCREATE(explanation_dialog)

public:
	explanation_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_EXPLANATION
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual int post_create_initialize(tag_view_interface* view);

	DECLARE_MESSAGE_MAP()

	transparent_static m_title;
	transparent_static m_explanation;
	block_indent m_indent;
	BOOL m_has_title;
	BOOL m_has_explanation;
};

#endif // __EXPLANATION_DIALOG_H__
