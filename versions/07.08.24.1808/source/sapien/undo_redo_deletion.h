#ifndef __UNDO_REDO_DELETION_H__
#define __UNDO_REDO_DELETION_H__
#pragma once

/* ---------- headers */

#include "sapien/undo_redo.h"
#include "tag_files/tag_groups.h"

#include <vector>

/* ---------- types */

class bit_vector;
class editor_facade_interface;
class tag_block_interface;

/* The elements of a block that were deleted. m_elements, m_block and m_block_interface are named in assertions. */
class c_undo_redo_deletion : public c_undo_redo
{
public:
	struct element_entry
	{
		long index;
	};

	c_undo_redo_deletion(editor_facade_interface *facade, tag_block_interface *block_interface, bit_vector &selected_items);

	virtual bool can_undo();
	virtual bool can_redo();
	virtual bool undo();
	virtual bool redo();

private:
	std::vector<element_entry> m_elements;
	tag_block_interface *m_block_interface;
	long m_element_size;
	editor_facade_interface *m_facade;
	tag_block m_block;
};

#endif // __UNDO_REDO_DELETION_H__
