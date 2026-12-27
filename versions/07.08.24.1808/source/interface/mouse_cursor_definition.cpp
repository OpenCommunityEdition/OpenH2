/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_dx9_mouse_cursor.h"
#include "interface/mouse_cursor_definition.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* The name of this file is a guess. */

/* ---------- types */

/* the program calls the two so */
typedef tag_reference s_local_bitmap_reference;
typedef mouse_cursor_definition s_mouse_cursor_definition;

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_bitmap_reference;

TAG_BLOCK(mouse_cursor_bitmap_reference_block, k_maximum_cursor_bitmaps, sizeof(s_local_bitmap_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_TERMINATOR
};

TAG_GROUP(mouse_cursor_definition, MOUSE_CURSOR_DEFINITION_TAG, 1, sizeof(s_mouse_cursor_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_EXPLANATION("Mouse Cursor Bitmaps:", "0 - Normal mouse cursor\n1 - Busy mouse cursor\n2 - Hover mouse cursor\n3 - Text select mouse cursor\n"),
	{ _field_block, "mouse cursor bitmaps", &mouse_cursor_bitmap_reference_block },
	{ _field_real, "animation speed (fps)" },
	FIELD_TERMINATOR
};

#endif

/* ---------- code */

mouse_cursor_definition *mouse_cursor_definition_get(long definition_index)
{
	if (definition_index == NONE || definition_index == 0)
	{
		return NULL;
	}

	return (mouse_cursor_definition *)tag_get(MOUSE_CURSOR_DEFINITION_TAG, definition_index);
}
