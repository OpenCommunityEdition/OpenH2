/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "guerilla/field_dialog.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_document_undo_state.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

#include <vector>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_document_undo_state.cpp";

#define SOURCE_FILE ".\\tag_document_undo_state.cpp"

enum
{
	k_maximum_block_states = 256
};

/* ---------- types */

/* The names of the classes with "undo_state" are in the programs, those of their members and of c_field_value are not. */

/* which element of each block is shown */
class block_state_undo_state : public tag_document_undo_state
{
public:
	block_state_undo_state(long* block_states, short block_state_count) :
		m_block_states(block_states, block_states + block_state_count)
	{
	}

	virtual tag_document_undo_state* revert(tag_document* document)
	{
		long new_block_states[k_maximum_block_states];
		short block_state_count = document->m_tag_information.get_first_field()->save_block_states(new_block_states, k_maximum_block_states);
		tag_document_undo_state* redo_state = match_debug_new(31) block_state_undo_state(new_block_states, block_state_count);

		document->m_tag_information.get_first_field()->restore_block_states(&m_block_states[0], m_block_states.size());
		document->synchronize_block_states(FALSE);

		return redo_state;
	}

	virtual bool is_complete()
	{
		return false;
	}

private:
	std::vector<long> m_block_states;
};

/* the value of a field, away from its tag */
class c_field_value
{
public:
	c_field_value(tag_field const* field) :
		m_field(field)
	{
		m_data = match_malloc(SOURCE_FILE, 58, tag_field_size(m_field));

		switch (m_field->type)
		{
		case _field_tag_reference:
			{
				tag_reference* reference = (tag_reference*)m_data;

				reference->name = tag_name_new("");
				reference->name_length = 0;
			}
			break;
		}
	}

	~c_field_value()
	{
		switch (m_field->type)
		{
		case _field_tag_reference:
			{
				tag_reference* reference = (tag_reference*)m_data;

				tag_name_delete(reference->name);
				reference->name = NULL;
			}
			break;
		}

		match_free(SOURCE_FILE, 91, m_data);
		m_data = NULL;
	}

	void* get_data()
	{
		return m_data;
	}

private:
	void* m_data;
	tag_field const* m_field;
};

/* the value of a field before it was edited, and what was selected in its edit control */
class edit_undo_state : public tag_document_undo_state
{
public:
	edit_undo_state(tag_document* document, field_dialog* dialog, field_information* field) :
		m_dialog(dialog),
		m_field(field),
		m_value(m_field->field)
	{
		m_modified = document->IsModified();
		m_field->copy_to_address(m_value.get_data());
		m_focus = GetFocus();

		CWnd* window = CWnd::FromHandlePermanent(m_focus);

		if (window->IsKindOf(RUNTIME_CLASS(CEdit)))
		{
			m_selection = ((CEdit*)window)->GetSel();
		}
	}

	virtual tag_document_undo_state* revert(tag_document* document)
	{
		tag_document_undo_state* redo_state = match_debug_new(127) edit_undo_state(document, m_dialog, m_field);

		document->SetModifiedFlag(m_modified);
		m_field->copy_from_address(m_value.get_data());
		m_dialog->update(FALSE);
		SetFocus(m_focus);

		CWnd* window = CWnd::FromHandlePermanent(m_focus);

		if (window->IsKindOf(RUNTIME_CLASS(CEdit)))
		{
			((CEdit*)window)->SetSel(m_selection);
		}

		return redo_state;
	}

private:
	field_dialog* m_dialog;
	field_information* m_field;
	BOOL m_modified;
	c_field_value m_value;
	HWND m_focus;
	DWORD m_selection;
};

class block_action_undo_state : public tag_document_undo_state
{
protected:
	block_action_undo_state(block_information* block) :
		m_block(block)
	{
		m_focus = GetFocus();
	}

	block_information* m_block;
	HWND m_focus;
};

/* an element that was deleted */
class block_delete_undo_state : public block_action_undo_state
{
public:
	block_delete_undo_state(block_information* block, long element_index, bool with_data) :
		block_action_undo_state(block),
		m_element_index(element_index)
	{
		m_element.offset_from_base_address = NONE;
		m_element.count = 0;
		m_element.definition = block->get_block()->definition;

		if (with_data)
		{
			tag_block_add_element(&m_element);
			duplicate_recursive_tag_block(block->get_block(), m_element_index, &m_element, 0);
		}

		m_next_element_index = MIN(m_element_index, block->get_block()->count - 2);
	}

	virtual ~block_delete_undo_state()
	{
		tag_block_delete_all_elements(&m_element);
	}

	virtual tag_document_undo_state* revert(tag_document* document);

private:
	long m_element_index;
	long m_next_element_index;
	tag_block m_element;
};

/* an element that was added, inserted or duplicated */
class block_insert_undo_state : public block_action_undo_state
{
public:
	block_insert_undo_state(block_information* block, long element_index, long previous_index, bool with_data) :
		block_action_undo_state(block),
		m_with_data(with_data)
	{
		m_previous_index = previous_index;
		m_element_index = element_index;
	}

	virtual tag_document_undo_state* revert(tag_document* document)
	{
		tag_document_undo_state* redo_state = match_debug_new(217) block_delete_undo_state(m_block, m_element_index, m_with_data);

		m_block->set_element(m_element_index);
		m_block->delete_element();
		m_block->set_element(m_previous_index);
		document->synchronize_block_states(FALSE);
		SetFocus(m_focus);

		return redo_state;
	}

private:
	long m_previous_index;
	long m_element_index;
	bool m_with_data;
};

/* all elements that a block had */
class block_delete_all_undo_state : public block_action_undo_state
{
public:
	block_delete_all_undo_state(block_information* block) :
		block_action_undo_state(block)
	{
		m_element_index = block->get_element();
		m_elements.count = 0;
		m_elements.offset_from_base_address = NONE;
		m_elements.definition = block->get_block()->definition;
		duplicate_recursive_tag_block_elements(block->get_block(), &m_elements);
	}

	virtual ~block_delete_all_undo_state()
	{
		tag_block_delete_all_elements(&m_elements);
	}

	virtual tag_document_undo_state* revert(tag_document* document);

private:
	long m_element_index;
	tag_block m_elements;
};

class block_add_all_undo_state : public block_action_undo_state
{
public:
	block_add_all_undo_state(block_information* block) :
		block_action_undo_state(block)
	{
	}

	virtual tag_document_undo_state* revert(tag_document* document)
	{
		tag_document_undo_state* redo_state = match_debug_new(290) block_delete_all_undo_state(m_block);

		m_block->delete_all_elements();
		document->synchronize_block_states(FALSE);
		SetFocus(m_focus);

		return redo_state;
	}
};

/* ---------- code */

tag_document_undo_state* block_delete_undo_state::revert(tag_document* document)
{
	tag_document_undo_state* redo_state = match_debug_new(239) block_insert_undo_state(m_block, m_element_index, m_next_element_index, m_element.count != 0);

	tag_block_insert_element(m_block->get_block(), m_element_index);

	if (m_element.count)
	{
		duplicate_recursive_tag_block(&m_element, 0, m_block->get_block(), m_element_index);
	}

	m_block->set_element(m_element_index);
	document->synchronize_block_states(FALSE);
	SetFocus(m_focus);

	return redo_state;
}

tag_document_undo_state* block_delete_all_undo_state::revert(tag_document* document)
{
	tag_document_undo_state* redo_state = match_debug_new(302) block_add_all_undo_state(m_block);

	duplicate_recursive_tag_block_elements(&m_elements, m_block->get_block());
	m_block->set_element(m_element_index);
	document->synchronize_block_states(FALSE);
	SetFocus(m_focus);

	return redo_state;
}

tag_document_undo_state* block_state_undo_state_new(tag_information* tag_info)
{
	long current_block_states[k_maximum_block_states];
	long block_state_count = tag_info->get_first_field()->save_block_states(current_block_states, k_maximum_block_states);

	return match_debug_new(316) block_state_undo_state(current_block_states, block_state_count);
}

tag_document_undo_state* edit_undo_state_new(tag_document* document, field_dialog* dialog, field_information* field)
{
	return match_debug_new(321) edit_undo_state(document, dialog, field);
}

tag_document_undo_state* block_delete_all_undo_state_new(block_information* block)
{
	return match_debug_new(326) block_delete_all_undo_state(block);
}

tag_document_undo_state* block_insert_undo_state_new(block_information* block, long previous_index, bool with_data)
{
	return match_debug_new(331) block_insert_undo_state(block, block->get_element(), previous_index, with_data);
}

tag_document_undo_state* block_delete_undo_state_new(block_information* block)
{
	return match_debug_new(336) block_delete_undo_state(block, block->get_element(), true);
}
