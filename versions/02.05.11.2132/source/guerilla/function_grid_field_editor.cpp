/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/function_grid_field_editor.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/edit_grid_visual_state.h"
#include "guerilla/function_dialog.h"
#include "guerilla/function_tag_information.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_view.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "function_grid_field_editor.cpp"

#define FUNCTION_EDITOR_FIELD_ID 'fned'

/* ---------- types */

class c_function_box_dialog :
	public CDialog,
	public c_function_dialog_parent,
	public tag_view_interface,
	public tag_doc_interface
{
public:
	enum
	{
		IDD = IDD_FUNCTION_BOX
	};

	c_function_box_dialog(CWnd* parent, long tag_index, void* function, const tag_field* field) :
		CDialog(IDD, parent),
		m_modified(false),
		m_tag_info((c_function_editor_definition*)field->definition, (c_function_definition*)function),
		m_function_dialog(this)
	{
		m_tag_index = tag_index;
		m_function = function;
		m_field = field;
		m_tag_info.tag_open(tag_get_group_tag(tag_index), tag_get_name(tag_index));
		m_tag_info.set_document(this);
		match_assert(THIS_FILE, 32, m_tag_info.tag_index==m_tag_index);
	}

	virtual ~c_function_box_dialog()
	{
		m_tag_info.tag_close();
	}

	virtual void set_modified()
	{
		m_modified = true;
	}

	virtual void set_modified(bool modified)
	{
		m_modified = modified;
	}

	bool get_modified() const
	{
		return m_modified;
	}

	virtual void on_child_size_change(CWnd* child, const CSize& old_size, const CSize& new_size)
	{
	}

	virtual BOOL OnInitDialog()
	{
		CRect window_rect;
		CRect client_rect;

		CDialog::OnInitDialog();
		GetWindowRect(window_rect);
		ScreenToClient(window_rect);
		GetClientRect(client_rect);

		CSize non_client_size = window_rect.Size() - client_rect.Size();
		CSize field_size(0, 0);

		if (m_tag_info.get_first_field())
		{
			CPoint next_position(0, 0);
			field_dialog* first_child;

			create_children_recursive(m_tag_info.get_first_field(), this, &field_size, &next_position, &first_child);
		}
		SetWindowPos(NULL, 0, 0, non_client_size.cx + field_size.cx, non_client_size.cy + field_size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		SetWindowText(m_field->name);
		return TRUE;
	}

protected:
	virtual void resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size);

private:
	bool m_modified;
	c_function_tag_information m_tag_info;
	c_function_dialog m_function_dialog;
	long m_tag_index;
	void* m_function;
	const tag_field* m_field;
};

/* ---------- code */

void c_function_box_dialog::resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size)
{
}

void c_function_grid_field_editor::start_editing(CGridCtrl* grid, const RECT& rect, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, UINT character)
{
	if (field->address)
	{
		long logical_row = visual_state->physical_row_to_logical_row(row);
		long logical_column = visual_state->physical_column_to_logical_column(column);
		c_function_box_dialog dlg(grid, ui_state->get_tag_index_from_cell(logical_row, logical_column), field->address, field->field);

		dlg.DoModal();
		if (dlg.get_modified())
		{
			ui_state->set_cell_modified(logical_row, logical_column, true);
		}
	}
}

bool c_function_grid_field_editor::active() const
{
	return false;
}

void c_function_grid_field_editor::end_editing(bool cancel)
{
}

bool c_function_grid_field_editor::can_handle_field(const tag_field* field, bool custom) const
{
	return field->id == FUNCTION_EDITOR_FIELD_ID;
}
