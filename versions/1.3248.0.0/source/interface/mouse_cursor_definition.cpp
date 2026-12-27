#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_dx9_mouse_cursor.h"
#include "interface/mouse_cursor_definition.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

typedef tag_reference s_local_bitmap_reference;
typedef mouse_cursor_definition s_mouse_cursor_definition;

/* ---------- code */

mouse_cursor_definition *mouse_cursor_definition_get(long definition_index)
{
	if (definition_index == NONE || definition_index == 0)
	{
		return NULL;
	}

	return (mouse_cursor_definition *)tag_get(MOUSE_CURSOR_DEFINITION_TAG, definition_index);
}
