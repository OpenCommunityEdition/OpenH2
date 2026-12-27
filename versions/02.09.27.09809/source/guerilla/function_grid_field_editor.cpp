/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/function_grid_field_editor.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/edit_grid_visual_state.h"
#include "guerilla/function_dialog.h"
#include "guerilla/function_tag_information.h"
#include "guerilla/InPlaceEditList.h"
#include "guerilla/InPlaceList.h"
#include "guerilla/number_text_validators.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_view.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\function_grid_field_editor.cpp"

#define FUNCTION_EDITOR_FIELD_ID 'fned'

/* ---------- types */

/* Inferred: the dialog for a color takes 4 bytes more on the stack of start_editing than a CColorDialog, nothing there touches them, and no other vtable
	is stored. What the member was is not known. */
class AFX_NOVTABLE c_function_color_dialog : public CColorDialog
{
public:
	long m_unknown;
};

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
		match_assert(THIS_FILE, 84, m_tag_info.tag_index==m_tag_index);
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

	virtual void on_block_element_modified(tag_block* block, long element_index)
	{
	}

	virtual void save_undo_state()
	{
	}

	virtual CPoint get_scroll_offset()
	{
		return CPoint(0, 0);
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

void get_function_cell_layout(long tag_index, c_function_editor_definition* editor_definition, c_function_definition* function, const CRect& cell_rect, unsigned char flags, CRect* part_rects)
{
	csmemset(part_rects, 0, k_function_cell_part_count * sizeof(CRect));

	CRect render_rect(cell_rect);

	part_rects[_function_cell_part_dialog_button] = CRect(CPoint(cell_rect.right - cell_rect.Height(), cell_rect.top), CPoint(cell_rect.right, cell_rect.bottom));

	if (function)
	{
		long color_count = function->get_color_count();
		real graph_fraction;
		bool has_range;

		if (editor_definition && editor_definition->function_parameter_valid(tag_index, function, _function_parameter_range) &&
			(!TEST_FLAG(flags, _function_cell_layout_read_only_bit) || function->get_graph_count() == 2))
		{
			graph_fraction = 0.5f;
			has_range = true;
		}
		else
		{
			graph_fraction = 1.0f;
			has_range = false;
		}

		part_rects[_function_cell_part_graph] = render_rect;

		real width = (real)render_rect.Width();

		part_rects[_function_cell_part_graph].right = part_rects[_function_cell_part_graph].left + width * graph_fraction;

		if (color_count > 0)
		{
			for (long i = 0; i < color_count; i++)
			{
				part_rects[_function_cell_part_first_color + i] = render_rect;
				part_rects[_function_cell_part_first_color + i].right -= width * 0.6666666f;
				part_rects[_function_cell_part_first_color + i].top += i * render_rect.Height() / color_count;
				part_rects[_function_cell_part_first_color + i].bottom -= (color_count - i - 1) * render_rect.Height() / color_count;
			}
		}

		render_rect.left += render_rect.Width() / 2;
		render_rect.right -= render_rect.Height();

		if (has_range)
		{
			unsigned char row_count = function->get_color_count() == 0 ? function->get_graph_count() : function->get_color_count();
			long row_height = render_rect.Height() / row_count;

			part_rects[_function_cell_part_ranged_button] = CRect(CPoint(render_rect.left, render_rect.top + 1), CSize(row_height - 1, row_height - 1));
			part_rects[_function_cell_part_range_input] = CRect(CPoint(render_rect.left + row_height + 2, render_rect.top), CPoint(render_rect.right, render_rect.top + row_height));
		}
	}
}

static CString range_block_command(CString text, int index)
{
	char tag_buffer[5];
	CString formatted_string;

	formatted_string.Format("%s%c%d%c%s%c%d", tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer), ',', _function_cell_part_range_input, ',', (LPCTSTR)text, ',', index - 1);

	return formatted_string;
}

static CString range_string_command(CString text, int index)
{
	char tag_buffer[5];
	CString formatted_string;

	formatted_string.Format("%s%c%d%c%s%c%d", tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer), ',', _function_cell_part_range_input, ',', (LPCTSTR)text, ',', index);

	return formatted_string;
}

static CString one_value_command(CString text)
{
	char tag_buffer[5];
	CString formatted_string;

	formatted_string.Format("%s%c%d%c%d%c", tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer), ',', _function_cell_part_graph, ',', 1, ',');
	formatted_string += text;

	return formatted_string;
}

static CString two_values_command(CString text)
{
	char tag_buffer[5];
	CString formatted_string;

	formatted_string.Format("%s%c%d%c%d%c", tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer), ',', _function_cell_part_graph, ',', 2, ',');
	formatted_string += text;

	return formatted_string;
}

c_function_grid_field_editor::c_function_grid_field_editor() :
	m_active(false)
{
}

void c_function_grid_field_editor::start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, UINT character)
{
	if (field->address)
	{
		bool modified = false;
		long logical_row = visual_state->physical_row_to_logical_row(row);
		long logical_column = visual_state->physical_column_to_logical_column(column);

		{
			long tag_index = ui_state->get_tag_index_from_column(logical_column);
			c_function_editor_definition* editor_definition = (c_function_editor_definition*)field->field->definition;
			c_function_definition* function = (c_function_definition*)field->address;
			CRect edit_bounds[k_function_cell_part_count];

			editor_definition->initialize();
			get_function_cell_layout(tag_index, editor_definition, function, CRect(rectangle), 0, edit_bounds);

			long part = NONE;

			if (!TEST_FLAG(character, 31))
			{
				if (character == VK_LBUTTON)
				{
					CPoint edit_point(GetMessagePos());

					grid->ScreenToClient(&edit_point);

					for (part = 0; part < k_function_cell_part_count; part++)
					{
						if (edit_bounds[part].PtInRect(edit_point))
						{
							break;
						}
					}

					if (part == k_function_cell_part_count)
					{
						part = NONE;
					}
				}
				else if (function->get_function_type() == c_function_definition::_function_type_constant)
				{
					part = _function_cell_part_graph;
				}
			}
			else
			{
				part = character & 0x7FFFFFFF;
			}

			switch (part)
			{
			case _function_cell_part_graph:
				if (function->get_function_type() == c_function_definition::_function_type_constant && function->get_color_graph_type() == c_function_definition::_function_color_graph_type_scalar)
				{
					m_active = true;

					unsigned char graph_count = function->get_graph_count();

					if (graph_count > 0 && graph_count <= c_function_definition::k_maximum_graph_count)
					{
						CRect rc(edit_bounds[_function_cell_part_graph]);
						CStringArray string_list;
						CStringArray headers;

						switch (function->get_graph_count())
						{
						case 1:
							headers.Add("value:  ");
							break;
						case 2:
							headers.Add("low:  ");
							headers.Add("high: ");
							break;
						}

						CString value;

						value.Format("%f", function->get_clamp_range_min());
						string_list.Add(value);
						if (function->get_graph_count() == 2)
						{
							value.Format("%f", function->get_clamp_range_max());
							string_list.Add(value);
						}

						CTextValidator* validator = get_text_validator(_field_real);

						match_assert(THIS_FILE, 279, validator);
						new CInPlaceEditList(grid, rc, CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, headers, string_list, character, ',', validator, function->get_graph_count() == 1 ? one_value_command : two_values_command);
					}
					else
					{
						m_active = false;
					}
				}
				break;

			case _function_cell_part_first_color:
			case _function_cell_part_first_color + 1:
			case _function_cell_part_first_color + 2:
			case _function_cell_part_last_color:
				if (function->get_function_type() == c_function_definition::_function_type_constant && function->get_color_graph_type() != c_function_definition::_function_color_graph_type_scalar)
				{
					pixel32 color = function->get_color((unsigned char)part - _function_cell_part_first_color);
					c_function_color_dialog picker;

					picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
					picker.m_cc.rgbResult = RGB((color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff);

					if (picker.DoModal() == IDOK)
					{
						COLORREF result = picker.GetColor();
						pixel32 new_color = ((((0xffffff00 | GetRValue(result)) << 8) | GetGValue(result)) << 8) | GetBValue(result);
						char tag_buffer[5];
						CString color_string;

						color_string.Format("%s%c%d%c%d", tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer), ',', part, ',', new_color);
						grid->SetItemText(row, column, color_string);
					}
					modified = true;
				}
				break;

			case _function_cell_part_ranged_button:
				function->set_ranged(!function->get_ranged());
				modified = true;
				break;

			case _function_cell_part_range_input:
			{
				s_function_value_definition value_definition;
				char range_string[256];
				long range_index;

				if (editor_definition->get_parameter_definition(tag_index, function, _function_parameter_range, &value_definition) &&
					editor_definition->get_function_parameter_value_index(tag_index, function, _function_parameter_range, range_string, sizeof(range_string) - 1, &range_index))
				{
					switch (value_definition.type)
					{
					case _function_value_block_index:
					{
						const tag_block* block = (const tag_block*)value_definition.definition;

						if (block)
						{
							new CInPlaceList(grid, edit_bounds[_function_cell_part_range_input], CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, new block_string_list(tag_index, block, true), range_index + 1, character, range_block_command);
						}
						break;
					}
					case _function_value_enum:
					case _function_value_string - 1:
					case _function_value_string:
					{
						m_active = true;

						CStringArray string_list;

						switch (value_definition.type)
						{
						case _function_value_enum:
						{
							const enum_definition* definition = (const enum_definition*)value_definition.definition;

							for (long i = 0; i < definition->count; i++)
							{
								string_list.Add(definition->strings[i]);
							}
							break;
						}
						case _function_value_string - 1:
						case _function_value_string:
							if (value_definition.definition)
							{
								const enum_definition* definition = (const enum_definition*)value_definition.definition;

								for (long i = 0; i < definition->count; i++)
								{
									string_list.Add(definition->strings[i]);
								}
							}
							break;
						default:
							match_vwarn(THIS_FILE, 426, false, NULL);
							break;
						}

						new CInPlaceList(grid, edit_bounds[_function_cell_part_range_input], value_definition.type == _function_value_string ? CBS_DROPDOWN : CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, string_list, range_string, character, range_string_command);
						break;
					}
					}
				}
				break;
			}
			}
		}

		if (!m_active)
		{
			if (!modified)
			{
				c_function_box_dialog dlg(grid, ui_state->get_tag_index_from_column(logical_column), field->address, field->field);

				dlg.DoModal();
				modified = dlg.get_modified();
			}
		}

		if (modified)
		{
			ui_state->set_cell_modified(logical_row, logical_column, true);
		}
		m_active = false;
	}
}

bool c_function_grid_field_editor::active() const
{
	return m_active;
}

void c_function_grid_field_editor::end_editing(bool cancel)
{
	m_active = false;
}

bool c_function_grid_field_editor::can_handle_field(const tag_field* field, bool custom) const
{
	return field->id == FUNCTION_EDITOR_FIELD_ID;
}
