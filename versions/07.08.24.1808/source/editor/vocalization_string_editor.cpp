/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "editor/vocalization_string_editor.h"

#ifdef TAG_BUILD

/* ---------- globals */

c_ai_dialogue_vocalization_string_editor g_vocalization_string_editor;

/* ---------- code */

/* the August 2007 build no longer offers the vocalizations: the menu stays empty */
void c_ai_dialogue_vocalization_string_editor::initialize(long tag_index)
{
	clear();
}

void c_ai_dialogue_vocalization_string_editor::add_vocalizations(long parent_index, tag_block const *vocalizations)
{
}

void c_ai_dialogue_vocalization_string_editor::dispose(void)
{
	clear();
}

#endif // TAG_BUILD
