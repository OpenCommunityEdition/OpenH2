#ifndef __FIELD_FUNCTION_DIALOG_H__
#define __FIELD_FUNCTION_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/function_dialog.h"

/* ---------- types */

class c_field_function_dialog : public field_dialog, public c_function_dialog_parent
{
	DECLARE_DYNCREATE(c_field_function_dialog)

public:
	c_field_function_dialog();

	virtual int create(CWnd* parent, field_information* field_info);
	virtual bool reset_field_info(field_information* field_info);

	virtual void on_child_size_change(CWnd* child, const CSize& old_size, const CSize& new_size);
	virtual void set_modified(bool modified);

	virtual BOOL OnInitDialog();

protected:
	virtual int size_recursive(tag_view_interface* view, CPoint* position);

	DECLARE_MESSAGE_MAP()

private:
	c_function_dialog m_function_dialog;
};

#endif // __FIELD_FUNCTION_DIALOG_H__
