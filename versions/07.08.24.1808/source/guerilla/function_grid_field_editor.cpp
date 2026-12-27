/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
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

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\function_grid_field_editor.cpp";

#define SOURCE_FILE ".\\function_grid_field_editor.cpp"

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

		wchar_t name_wide[MAX_PATH];

		if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(tag_index), -1, name_wide, NUMBEROF(name_wide)))
		{
			match_assert(SOURCE_FILE, 89, false);
		}
		m_tag_info.tag_open(tag_get_group_tag(tag_index), name_wide, m_tag_info.root_directory);
		m_tag_info.document = this;
		match_assert(SOURCE_FILE, 93, m_tag_info.tag_index==m_tag_index);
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
		CDialog::OnInitDialog();

		CRect window_rect;
		CRect client_rect;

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
		SetWindowPos(NULL, 0, 0, field_size.cx + non_client_size.cx, non_client_size.cy + field_size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
		SetWindowText(c_string_converter(m_field->name).get_wide());
		return TRUE;
	}

protected:
	virtual void resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size);

public:
	bool m_modified;

private:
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

void get_function_cell_layout(long tag_index, c_function_editor_definition* editor_definition, c_function_definition* function, const CRect& cell_rect, unsigned long flags, s_function_cell_layout* layout)
{
	csmemset(layout, 0, sizeof(*layout));

	CRect render_rect = cell_rect;

	layout->part_rects[_function_cell_part_dialog_button] = CRect(CPoint(cell_rect.right - cell_rect.Height(), cell_rect.top), CPoint(cell_rect.right, cell_rect.bottom));

	if (function)
	{
		long color_count = function->get_color_count();
		bool has_range = function && editor_definition && editor_definition->function_parameter_valid(tag_index, function, _function_parameter_range) &&
			(!TEST_FLAG(flags, _function_cell_layout_read_only_bit) || function->get_graph_count() == 2);
		real graph_fraction = has_range ? 0.5f : 1.0f;
		real color_fraction = 0.33333334f;

		layout->part_rects[_function_cell_part_graph] = render_rect;
		layout->part_rects[_function_cell_part_graph].right = layout->part_rects[_function_cell_part_graph].left + render_rect.Width() * graph_fraction;

		if (color_count > 0)
		{
			for (long i = 0; i < color_count; i++)
			{
				layout->part_rects[_function_cell_part_first_color + i] = render_rect;
				layout->part_rects[_function_cell_part_first_color + i].right -= render_rect.Width() * (1.0f - color_fraction);
				layout->part_rects[_function_cell_part_first_color + i].top += i * render_rect.Height() / color_count;
				layout->part_rects[_function_cell_part_first_color + i].bottom -= (color_count - i - 1) * render_rect.Height() / color_count;
			}
		}

		render_rect.left += render_rect.Width() / 2;
		render_rect.right -= render_rect.Height();

		if (has_range)
		{
			long range_left = render_rect.left;
			long row_count = function->get_color_count() == 0 ? function->get_graph_count() : function->get_color_count();
			long row_height = render_rect.Height() / row_count;

			layout->part_rects[_function_cell_part_ranged_button] = CRect(CPoint(range_left, render_rect.top + 1), CSize(row_height - 1, row_height - 1));
			layout->part_rects[_function_cell_part_range_input] = CRect(CPoint(range_left + row_height + 2, render_rect.top), CPoint(render_rect.right, render_rect.top + row_height));
		}
	}
}

static CString range_block_command(CString text, int index)
{
	CString formatted_string;
	char tag_buffer[5];

	formatted_string.Format(L"%s%c%d%c%s%c%d", c_string_converter(tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer)).get_wide(), ',', _function_cell_part_range_input, ',', text, ',', index - 1);

	return formatted_string;
}

static CString range_string_command(CString text, int index)
{
	CString formatted_string;
	char tag_buffer[5];

	formatted_string.Format(L"%s%c%d%c%s%c%d", c_string_converter(tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer)).get_wide(), ',', _function_cell_part_range_input, ',', text, ',', index);

	return formatted_string;
}

static CString one_value_command(CString text)
{
	CString formatted_string;
	char tag_buffer[5];

	formatted_string.Format(L"%s%c%d%c%d%c", c_string_converter(tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer)).get_wide(), ',', _function_cell_part_graph, ',', 1, ',');
	formatted_string += text;

	return formatted_string;
}

static CString two_values_command(CString text)
{
	CString formatted_string;
	char tag_buffer[5];

	formatted_string.Format(L"%s%c%d%c%d%c", c_string_converter(tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer)).get_wide(), ',', _function_cell_part_graph, ',', 2, ',');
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
			s_function_cell_layout edit_bounds;
			c_function_definition* function = (c_function_definition*)field->address;

			editor_definition->initialize();
			get_function_cell_layout(tag_index, editor_definition, function, rectangle, 0, &edit_bounds);

			long part = NONE;

			if (!TEST_FLAG(character, 31))
			{
				if (character == VK_LBUTTON)
				{
					CPoint edit_point(GetMessagePos());

					grid->ScreenToClient(&edit_point);

					for (part = 0; part < k_function_cell_part_count; part++)
					{
						if (edit_bounds.part_rects[part].PtInRect(edit_point))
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

					switch (function->get_graph_count())
					{
					case 1:
					case 2:
					{
						CRect rc(edit_bounds.part_rects[_function_cell_part_graph]);
						CStringArray string_list;
						CStringArray headers;

						switch (function->get_graph_count())
						{
						case 1:
							headers.Add(c_string_resource(64).c_str());
							break;
						case 2:
							headers.Add(c_string_resource(65).c_str());
							headers.Add(c_string_resource(66).c_str());
							break;
						}

						CString value;

						value.Format(L"%f", function->get_clamp_range_min());
						string_list.Add(value);
						if (function->get_graph_count() == 2)
						{
							value.Format(L"%f", function->get_clamp_range_max());
							string_list.Add(value);
						}

						CTextValidator* validator = get_text_validator(_field_real);

						match_assert(SOURCE_FILE, 288, validator);
						match_debug_new(290) CInPlaceEditList(grid, rc, CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, headers, string_list, character, ',', validator, function->get_graph_count() == 1 ? one_value_command : two_values_command);
						break;
					}
					default:
						m_active = false;
						break;
					}
				}
				break;

			case _function_cell_part_first_color:
			case _function_cell_part_first_color + 1:
			case _function_cell_part_first_color + 2:
			case _function_cell_part_last_color:
				if (function->get_function_type() == c_function_definition::_function_type_constant && function->get_color_graph_type() != c_function_definition::_function_color_graph_type_scalar)
				{
					pixel32 color = function->get_color(part - _function_cell_part_first_color);
					CColorDialog picker;

					picker.m_cc.Flags |= CC_RGBINIT | CC_FULLOPEN;
					picker.m_cc.rgbResult = RGB((color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff);

					if (picker.DoModal() == IDOK)
					{
						color = 0xff000000 | (GetRValue(picker.m_cc.rgbResult) << 16) | (GetGValue(picker.m_cc.rgbResult) << 8) | GetBValue(picker.m_cc.rgbResult);

						CString color_string;
						char tag_buffer[5];

						color_string.Format(L"%s%c%d%c%d", c_string_resource(tag_to_string(FUNCTION_GRID_COMMAND_ID, tag_buffer)), ',', part, ',', color);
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
				wchar_t range_string[255];
				long range_index;

				if (editor_definition->get_parameter_definition(tag_index, function, _function_parameter_range, &value_definition) &&
					editor_definition->get_function_parameter_value_index(tag_index, function, _function_parameter_range, range_string, NUMBEROF(range_string), &range_index))
				{
					switch (value_definition.type)
					{
					case _function_value_block_index:
					{
						const tag_block* block = (const tag_block*)value_definition.definition;

						if (block)
						{
							match_debug_new(386) CInPlaceList(grid, edit_bounds.part_rects[_function_cell_part_range_input], CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, match_debug_new(393) block_string_list(tag_index, block, true), range_index + 1, character, range_block_command);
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
							match_vwarn(SOURCE_FILE, 435, false, NULL);
							break;
						}

						match_debug_new(439) CInPlaceList(grid, edit_bounds.part_rects[_function_cell_part_range_input], value_definition.type == _function_value_string ? CBS_DROPDOWN : CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, string_list, range_string, character, range_string_command);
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
				modified = dlg.m_modified;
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
