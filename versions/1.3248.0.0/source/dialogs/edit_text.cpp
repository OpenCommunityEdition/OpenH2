#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "dialogs/edit_text.h"
#include "input/input.h"


/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\dialogs\\edit_text.cpp"

/* ---------- macros */

#define valid_edit_text(edit) ((edit) && (edit)->buffer && (edit)->maximum_length > 0 && strlen((edit)->buffer) <= (size_t)(edit)->maximum_length)

/* ---------- prototypes */

static void edit_text_fix_selection(edit_text *edit);

/* ---------- public code */

void edit_text_new(edit_text *edit)
{
	match_assert(THIS_FILE, 25, valid_edit_text(edit));
	edit_text_selection_reset(edit);
}


void edit_text_selection_reset(edit_text *edit)
{
	match_assert(THIS_FILE, 231, valid_edit_text(edit));

	edit_text_fix_selection(edit);
	edit->insertion_point_index = (short)strlen(edit->buffer);
	edit->selection_start_index = NONE;
}

unsigned char edit_text_get_selection_indices(edit_text *edit, short *start_index, short *end_index)
{
	unsigned char selection_valid = false;

	match_assert(THIS_FILE, 246, valid_edit_text(edit));

	edit_text_fix_selection(edit);

	if (edit->selection_start_index != NONE)
	{
		*start_index = MIN(edit->selection_start_index, edit->insertion_point_index);
		*end_index = MAX(edit->selection_start_index, edit->insertion_point_index);
		selection_valid = true;
	}

	return selection_valid;
}

/* ---------- private code */

static void edit_text_fix_selection(edit_text *edit)
{
	short length = (short)strlen(edit->buffer);

	edit->insertion_point_index = PIN(edit->insertion_point_index, 0, length);
	edit->selection_start_index = PIN(edit->selection_start_index, NONE, length);

	if (edit->insertion_point_index == edit->selection_start_index)
	{
		edit->selection_start_index = NONE;
	}
}
