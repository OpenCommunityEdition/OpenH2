#ifndef __EDIT_GRID_FIELD_EDITOR_H__
#define __EDIT_GRID_FIELD_EDITOR_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "guerilla/InPlaceList.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"

/* ---------- constants */

enum
{
	MAXIMUM_CELL_TEXT_LENGTH = 256
};

/* ---------- types */

class CGridCtrl;
class field_information;
class edit_grid_ui_state;
class edit_grid_visual_state;

class edit_grid_field_editor
{
public:
	virtual ~edit_grid_field_editor()
	{
	}

	virtual void start_editing(CGridCtrl* grid, const RECT& rectangle, long row, long column, field_information* field, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state, unsigned int first_character) = 0;
	virtual bool active() const = 0;
	virtual void end_editing(bool cancel) = 0;
	virtual bool can_edit_cell(bool read_only, unsigned int character) const;
	virtual bool can_handle_field(const tag_field* field, bool custom) const;
};

/* the names of the elements of a tag block */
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
		long element_index = m_has_none ? index - 1 : index;
		wchar_t* name = format_block_element_name(m_tag_index, m_block, element_index, str.GetBuffer(MAXIMUM_CELL_TEXT_LENGTH), MAXIMUM_CELL_TEXT_LENGTH);

		str.ReleaseBuffer();
		if (!name)
		{
			str = (element_index == NONE ? c_string_resource(21) : c_string_resource(582)).c_str();
		}

		return str;
	}

private:
	long m_tag_index;
	const tag_block* m_block;
	bool m_has_none;
};

/* ---------- prototypes */

edit_grid_field_editor* get_grid_field_editor(const tag_field* field, bool custom);

#endif // __EDIT_GRID_FIELD_EDITOR_H__
