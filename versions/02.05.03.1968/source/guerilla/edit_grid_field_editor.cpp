/* ---------- headers */

#include "stdafx.h"
#include "guerilla/GridCtrl.h"
#include "boost/bind.hpp"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "guerilla/color_grid_field_editor.h"
#include "guerilla/edit_grid_field_editor.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/function_grid_field_editor.h"
#include "guerilla/InPlaceCheckList.h"
#include "guerilla/InPlaceEdit.h"
#include "guerilla/InPlaceList.h"
#include "guerilla/number_text_validators.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_reference_grid_field_editor.h"
#include "guerilla/text_list_grid_field_editor.h"

#include <algorithm>

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "edit_grid_field_editor.cpp"

enum
{
	MAXIMUM_CELL_TEXT_LENGTH = 255
};

/* ---------- types */

class block_string_list : public CInPlaceStringList
{
public:
	block_string_list(long tag_index, const tag_block* block, bool has_none) :
		m_tag_index(tag_index),
		m_block(block),
		m_has_none(has_none)
	{
	}

	virtual long get_string_count()
	{
		return m_block->count + (m_has_none ? 1 : 0);
	}

	virtual CString get_string(long index)
	{
		CString str;

		if (m_has_none)
		{
			index--;
		}

		char* buffer = str.GetBuffer(MAXIMUM_CELL_TEXT_LENGTH + 1);

		if (!format_block_element_name(m_tag_index, m_block, index, buffer, MAXIMUM_CELL_TEXT_LENGTH))
		{
			strcpy(buffer, index == NONE ? "NONE" : "BAD");
		}
		buffer[MAXIMUM_CELL_TEXT_LENGTH] = '\0';
		str.ReleaseBuffer();

		return str;
	}

private:
	long m_tag_index;
	const tag_block* m_block;
	bool m_has_none;
};

class text_field_editor : public edit_grid_field_editor
{
public:
	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* edited_field_info, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character)
	{
		if (edited_field_info->address)
		{
			m_active = true;
			format_field_name(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), edited_field_info->field, edited_field_info->address, NULL, temporary, MAXIMUM_CELL_TEXT_LENGTH, false, ',');
			temporary[MAXIMUM_CELL_TEXT_LENGTH] = '\0';

			CRect rc(rectangle);
			CTextValidator* validator = get_text_validator(edited_field_info->field->type);

			match_assert(THIS_FILE, 63, validator);
			new CInPlaceEdit(grid, rc, 0, IDC_INPLACE_CONTROL, row, column, CString(temporary), first_character, validator);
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

class check_list_field_editor : public edit_grid_field_editor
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
			case _field_long_flags:
			case _field_word_flags:
			case _field_byte_flags:
			{
				const enum_definition* definition = (const enum_definition*)edited_field_info->field->definition;
				long count = definition->count;

				for (long index = 0; index < count; index++)
				{
					char parsed_string[260];

					edited_field_info->unpack_name_field(parsed_string, definition->strings[index], sizeof(parsed_string), NONE);
					string_list.Add(parsed_string);
				}

				unsigned long flags = 0;

				switch (edited_field_info->field->type)
				{
				case _field_long_flags:
					flags = *(unsigned long*)edited_field_info->address;
					break;
				case _field_word_flags:
					flags = *(unsigned short*)edited_field_info->address;
					break;
				case _field_byte_flags:
					flags = *(unsigned long*)edited_field_info->address;
					break;
				default:
					match_unreachable(THIS_FILE, 181);
					break;
				}
				new CInPlaceCheckList(grid, rc, 0, IDC_INPLACE_CONTROL, row, column, string_list, flags, first_character);
				break;
			}
			default:
				match_unreachable(THIS_FILE, 197);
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
			const tag_field* tag_field = edited_field_info->field;

			switch (tag_field->type)
			{
			case _field_enum:
			{
				const enum_definition* definition = (const enum_definition*)tag_field->definition;

				std::for_each(definition->strings, definition->strings + definition->count, boost::bind((int (CStringArray::*)(const char*))&CStringArray::Add, &string_list, _1));
				format_field_name(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), edited_field_info->field, edited_field_info->address, NULL, temporary, MAXIMUM_CELL_TEXT_LENGTH, false, ',');
				temporary[MAXIMUM_CELL_TEXT_LENGTH] = '\0';
				new CInPlaceList(grid, rc, CBS_SIMPLE, IDC_INPLACE_CONTROL, row, column, string_list, CString(temporary), first_character);
				break;
			}
			case _field_block:
			{
				const tag_block* block = (const tag_block*)edited_field_info->address;

				new CInPlaceList(grid, rc, CBS_SIMPLE, IDC_INPLACE_CONTROL, row, column, new block_string_list(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), block, false), ((block_information*)edited_field_info)->get_element(), first_character);
				break;
			}
			case _field_short_block_index:
			case _field_short_block_index_custom_search:
			case _field_long_block_index:
			case _field_long_block_index_custom_search:
			{
				void* address = edited_field_info->address;
				long parent_element_offset = -edited_field_info->parent_element_offset();
				const tag_block* block = tag_block_index_resolve(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), tag_field, address, (char*)address + parent_element_offset);

				if (block)
				{
					long block_index = tag_field_get_block_index(tag_field, address, false);

					new CInPlaceList(grid, rc, CBS_SIMPLE, IDC_INPLACE_CONTROL, row, column, new block_string_list(ui_state->get_tag_index_from_column(column - grid->GetFixedColumnCount()), block, true), block_index + 1, first_character);
				}
				break;
			}
			default:
				match_unreachable(THIS_FILE, 312);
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

/* ---------- globals */

static text_field_editor text_editor;
static list_field_editor list_editor;
static check_list_field_editor check_list_editor;
static color_grid_field_editor color_editor;
static text_list_field_editor text_list_editor;
static tag_reference_grid_field_editor tag_reference_editor;
static c_function_grid_field_editor function_editor;

static edit_grid_field_editor* field_editors[NUMBER_OF_TAG_FIELD_TYPES] =
{
	&text_editor, /* string */
	&text_editor, /* long string */
	&text_editor, /* string id */
	&text_editor, /* old string id */
	&text_editor, /* char integer */
	&text_editor, /* short integer */
	&text_editor, /* long integer */
	&text_editor, /* angle */
	&text_editor, /* tag */
	&list_editor, /* enum */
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
	NULL, /* enum */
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
	&function_editor
};

/* ---------- code */

template<typename t_type>
inline bool in_range(t_type const &value, t_type const &minimum, t_type const &maximum)
{
	return minimum <= value && value <= maximum;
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
	match_assert(THIS_FILE, 483, in_range((long)field->type, 0l, (long)_field_terminator));

	edit_grid_field_editor* editor = NULL;

	for (long index = 0; index < NUMBEROF(special_field_editors); index++)
	{
		if (special_field_editors[index]->can_handle_field(field, custom))
		{
			editor = special_field_editors[index];
			break;
		}
	}
	if (!editor)
	{
		if (custom)
		{
			editor = custom_field_editors[field->type];
		}
		if (!editor)
		{
			editor = field_editors[field->type];
		}
	}

	return editor;
}
