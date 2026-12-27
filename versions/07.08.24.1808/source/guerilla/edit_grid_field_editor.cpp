/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/GridCtrl.h"
#include "cseries/cseries.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "guerilla/color_grid_field_editor.h"
#include "guerilla/edit_grid_field_editor.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/edit_grid_visual_state.h"
#include "guerilla/function_grid_field_editor.h"
#include "guerilla/InPlaceCheckList.h"
#include "guerilla/InPlaceEdit.h"
#include "guerilla/InPlaceList.h"
#include "guerilla/number_text_validators.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_reference_grid_field_editor.h"
#include "guerilla/tag_string_context_menu.h"
#include "guerilla/text_list_grid_field_editor.h"

#include <algorithm>
#include <functional>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\edit_grid_field_editor.cpp";

#define SOURCE_FILE ".\\edit_grid_field_editor.cpp"

enum
{
	/* the first character is not a character but the number of the mouse button or of the flag that was clicked */
	_first_character_is_click_bit = 31
};

/* ---------- prototypes */

CString block_index_text(CString text, int selected_index);

/* ---------- types */

class text_field_editor : public edit_grid_field_editor
{
public:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* edited_field_info, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
	{
		if (edited_field_info->address)
		{
			m_active = true;

			CString field_text;

			ui_state->format_cell_data(visual_state->physical_row_to_logical_row(row), visual_state->physical_column_to_logical_column(column), field_text, false, edited_field_info->address, ',');

			CRect rc(rectangle);
			CTextValidator* validator = get_text_validator(edited_field_info->field->type);

			match_assert(SOURCE_FILE, 87, validator);
			match_debug_new(89) CInPlaceEdit(grid, rc, 0, IDC_INPLACE_CONTROL, row, column, field_text, first_character, validator);
		}
	}

	virtual bool active() const
	{
		return m_active;
	}

	virtual void end_editing(bool cancel)
	{
		m_active = false;
	}

private:
	bool m_active;
};

class c_tag_string_field_editor : public text_field_editor
{
public:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* edited_field_info, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
	{
		if (TEST_FLAG(first_character, _first_character_is_click_bit) && (first_character & ~FLAG(_first_character_is_click_bit)) == 1 && edited_field_info->field->definition)
		{
			c_string_editor_definition* string_editor = (c_string_editor_definition*)edited_field_info->field->definition;
			CPoint message_point(GetMessagePos());

			grid->ScreenToClient(&message_point);

			c_string_context_menu string_menu(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), grid, message_point, string_editor);

			string_menu.track();

			CString selected_text(string_menu.get_string());

			if (!selected_text.IsEmpty())
			{
				grid->SetItemText(row, column, selected_text);
			}
		}
		else
		{
			text_field_editor::start_editing(grid, rectangle, row, column, edited_field_info, ui_state, visual_state, first_character);
		}
	}

};

class check_list_field_editor : public edit_grid_field_editor
{
public:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* edited_field_info, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
	{
		if (edited_field_info->address)
		{
			unsigned long flags = tag_field_get_flags(edited_field_info->field, edited_field_info->address);

			if (TEST_FLAG(first_character, _first_character_is_click_bit))
			{
				long bit = first_character & ~FLAG(_first_character_is_click_bit);

				SET_FLAG(flags, bit, !TEST_FLAG(flags, bit));

				CString str;

				str.Format(_T("%d"), flags);
				grid->SetItemText(row, column, str);
			}
			else
			{
				m_active = true;
				temporary[0] = '\0';

				CRect rc(rectangle);
				CStringArray string_list;

				switch (edited_field_info->field->type)
				{
				case _field_long_flags:
				case _field_word_flags:
				case _field_byte_flags:
				{
					const enum_definition* definition = (const enum_definition*)edited_field_info->field->definition;
					long count = definition->count;

					for (long index = 0; index < count; index++)
					{
						wchar_t parsed_string[260];

						edited_field_info->unpack_name_field(parsed_string, definition->strings[index], NUMBEROF(parsed_string), NONE);
						string_list.Add(parsed_string);
					}

					match_debug_new(210) CInPlaceCheckList(grid, rc, 0, IDC_INPLACE_CONTROL, row, column, string_list, flags, first_character);
					break;
				}
				default:
					match_unreachable(SOURCE_FILE, 223);
					break;
				}
			}
		}
	}

	virtual bool active() const
	{
		return m_active;
	}

	virtual void end_editing(bool cancel)
	{
		m_active = false;
	}

private:
	bool m_active;
};

class list_field_editor : public edit_grid_field_editor
{
public:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* edited_field_info, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
	{
		if (edited_field_info->address)
		{
			m_active = true;
			temporary[0] = '\0';

			CRect rc(rectangle);
			CStringArray string_list;

			switch (edited_field_info->field->type)
			{
			case _field_char_enum:
			case _field_enum:
			case _field_long_enum:
			{
				const enum_definition* definition = (const enum_definition*)edited_field_info->field->definition;
				wchar_t** strings = match_debug_new(272) wchar_t*[definition->count];

				for (long index = 0; index < definition->count; index++)
				{
					c_string_resource string_from_table(definition->strings[index]);
					long length = csstrnlen(string_from_table.c_str(), k_maximum_string_resource_length) + 1;

					strings[index] = match_debug_new(277) wchar_t[length];
					wcsncpy_s(strings[index], length, string_from_table.c_str(), length);
				}

				std::for_each(strings, strings + definition->count, std::bind1st(std::mem_fun((int (CStringArray::*)(const wchar_t*))&CStringArray::Add), &string_list));

				for (long string_index = 0; string_index < definition->count; string_index++)
				{
					delete[] strings[string_index];
				}

				delete[] strings;

				CString field_text;

				ui_state->format_cell_data(visual_state->physical_row_to_logical_row(row), visual_state->physical_column_to_logical_column(column), field_text, false, edited_field_info->address, ',');
				match_debug_new(302) CInPlaceList(grid, rc, CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, string_list, temporary, first_character);
				break;
			}
			case _field_block:
			{
				const tag_block* block = (const tag_block*)edited_field_info->address;

				match_debug_new(318) CInPlaceList(grid, rc, CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, match_debug_new(325) block_string_list(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), block, false), ((block_information*)edited_field_info)->get_element(), first_character);
				break;
			}
			case _field_char_block_index:
			case _field_char_block_index_custom_search:
			case _field_short_block_index:
			case _field_short_block_index_custom_search:
			case _field_long_block_index:
			case _field_long_block_index_custom_search:
			{
				const tag_field* tag_field = edited_field_info->field;
				void* address = edited_field_info->address;
				const tag_block* block = tag_block_index_resolve(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), tag_field, address, offset_pointer(address, -edited_field_info->parent_element_offset()));

				if (block)
				{
					long block_index = tag_field_get_block_index(tag_field, address);

					match_debug_new(350) CInPlaceList(grid, rc, CBS_DROPDOWNLIST, IDC_INPLACE_CONTROL, row, column, match_debug_new(357) block_string_list(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), block, true), block_index + 1, first_character, block_index_text);
				}
				break;
			}
			default:
				match_unreachable(SOURCE_FILE, 366);
				break;
			}
		}
	}


	virtual bool active() const
	{
		return m_active;
	}

	virtual void end_editing(bool cancel)
	{
		m_active = false;
	}

private:
	bool m_active;
};

/* strings that are chosen from a list or typed */
class c_string_list_field_editor : public edit_grid_field_editor
{
public:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* edited_field_info, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
	{
		if (edited_field_info->address)
		{
			m_active = true;

			char field_string[MAXIMUM_CELL_TEXT_LENGTH];
			CRect rc(rectangle);
			CStringArray string_list;

			match_assert(SOURCE_FILE, 411, tag_field_get_base_type(edited_field_info->field)==_tag_field_type_string);
			tag_field_get_string(edited_field_info->field, edited_field_info->address, field_string, sizeof(field_string));

			const enum_definition* definition = (const enum_definition*)edited_field_info->field->definition;

			wchar_t** strings = match_debug_new(417) wchar_t*[definition->count];

			for (long index = 0; index < definition->count; index++)
			{
				c_string_resource string_from_table(definition->strings[index]);
				long length = csstrnlen(string_from_table.c_str(), k_maximum_string_resource_length) + 1;

				strings[index] = match_debug_new(422) wchar_t[length];
				wcsncpy_s(strings[index], length, string_from_table.c_str(), length);
			}

			std::for_each(strings, strings + definition->count, std::bind1st(std::mem_fun((int (CStringArray::*)(const wchar_t*))&CStringArray::Add), &string_list));

			for (long string_index = 0; string_index < definition->count; string_index++)
			{
				delete[] strings[string_index];
			}

			delete[] strings;

			CString field_text;

			ui_state->format_cell_data(visual_state->physical_row_to_logical_row(row), visual_state->physical_column_to_logical_column(column), field_text, false, edited_field_info->address, ',');
			match_debug_new(446) CInPlaceList(grid, rc, CBS_DROPDOWN, IDC_INPLACE_CONTROL, row, column, string_list, field_string, first_character);
		}
	}

	virtual bool can_handle_field(const tag_field* field, bool custom) const
	{
		return tag_field_get_base_type(field) == _tag_field_type_string && field->definition && field->id != 'sted';
	}

	virtual bool active() const
	{
		return m_active;
	}

	virtual void end_editing(bool cancel)
	{
		m_active = false;
	}

private:
	bool m_active;
};

/* ---------- globals */

static text_field_editor text_editor;
static c_string_list_field_editor string_list_editor;
static c_tag_string_field_editor tag_string_editor;
static list_field_editor list_editor;
static check_list_field_editor check_list_editor;
static color_grid_field_editor color_editor;
static text_list_field_editor text_list_editor;
static tag_reference_grid_field_editor tag_reference_editor;
static c_function_grid_field_editor function_editor;

static edit_grid_field_editor* field_editors[NUMBER_OF_TAG_FIELD_TYPES] =
{
	&tag_string_editor, /* string */
	&tag_string_editor, /* long string */
	&tag_string_editor, /* string id */
	&tag_string_editor, /* old string id */
	&text_editor, /* char integer */
	&text_editor, /* short integer */
	&text_editor, /* long integer */
	&text_editor, /* angle */
	&text_editor, /* tag */
	&list_editor, /* char enum */
	&list_editor, /* enum */
	&list_editor, /* long enum */
	&check_list_editor, /* long flags */
	&check_list_editor, /* word flags */
	&check_list_editor, /* byte flags */
	&text_list_editor, /* point 2d */
	&text_list_editor, /* rectangle 2d */
	NULL, /* rgb color */
	NULL, /* argb color */
	&text_editor, /* real */
	&text_editor, /* real fraction */
	&text_list_editor, /* real point 2d */
	&text_list_editor, /* real point 3d */
	&text_list_editor, /* real vector 2d */
	&text_list_editor, /* real vector 3d */
	&text_list_editor, /* real quaternion */
	&text_list_editor, /* real euler angles 2d */
	&text_list_editor, /* real euler angles 3d */
	&text_list_editor, /* real plane 2d */
	&text_list_editor, /* real plane 3d */
	&text_list_editor, /* real rgb color */
	&text_list_editor, /* real argb color */
	&text_list_editor, /* real hsv color */
	&text_list_editor, /* real ahsv color */
	&text_list_editor, /* short integer bounds */
	&text_list_editor, /* angle bounds */
	&text_list_editor, /* real bounds */
	&text_list_editor, /* real fraction bounds */
	&tag_reference_editor, /* tag reference */
	&list_editor, /* block */
	NULL, /* long block flags */
	NULL, /* word block flags */
	NULL, /* byte block flags */
	&list_editor, /* char block index */
	&list_editor, /* custom char block index */
	&list_editor, /* short block index */
	&list_editor, /* custom short block index */
	&list_editor, /* long block index */
	&list_editor /* custom long block index */
};

static edit_grid_field_editor* custom_field_editors[NUMBER_OF_TAG_FIELD_TYPES] =
{
	NULL, /* string */
	NULL, /* long string */
	NULL, /* string id */
	NULL, /* old string id */
	NULL, /* char integer */
	NULL, /* short integer */
	NULL, /* long integer */
	NULL, /* angle */
	NULL, /* tag */
	NULL, /* char enum */
	NULL, /* enum */
	NULL, /* long enum */
	NULL, /* long flags */
	NULL, /* word flags */
	NULL, /* byte flags */
	NULL, /* point 2d */
	NULL, /* rectangle 2d */
	&color_editor, /* rgb color */
	&color_editor, /* argb color */
	NULL, /* real */
	NULL, /* real fraction */
	NULL, /* real point 2d */
	NULL, /* real point 3d */
	NULL, /* real vector 2d */
	NULL, /* real vector 3d */
	NULL, /* real quaternion */
	NULL, /* real euler angles 2d */
	NULL, /* real euler angles 3d */
	NULL, /* real plane 2d */
	NULL, /* real plane 3d */
	&color_editor, /* real rgb color */
	&color_editor, /* real argb color */
	&color_editor, /* real hsv color */
	&color_editor /* real ahsv color */
};

static edit_grid_field_editor* special_field_editors[] =
{
	&string_list_editor,
	&function_editor
};

/* ---------- code */

/* the text of a block index: the name of the element and its index */
CString block_index_text(CString text, int selected_index)
{
	CString selection_string;

	selection_string.Format(_T("%c%d"), ',', selected_index - 1);

	return text + selection_string;
}

bool edit_grid_field_editor::can_edit_cell(bool read_only, unsigned int character) const
{
	return !read_only;
}

bool edit_grid_field_editor::can_handle_field(const tag_field* field, bool custom) const
{
	return false;
}

edit_grid_field_editor* get_grid_field_editor(const tag_field* field, bool custom)
{
	match_assert(SOURCE_FILE, 642, in_range((long)field->type, 0l, (long)_field_terminator));

	edit_grid_field_editor* editor = NULL;

	for (unsigned long index = 0; index < NUMBEROF(special_field_editors); index++)
	{
		if (special_field_editors[index]->can_handle_field(field, custom))
		{
			editor = special_field_editors[index];
			break;
		}
	}

	return editor ? editor : (custom && custom_field_editors[field->type] ? custom_field_editors[field->type] : field_editors[field->type]);
}
