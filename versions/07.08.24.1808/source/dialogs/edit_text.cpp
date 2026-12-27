/* ---------- headers */

#include "cseries/cseries.h"
#include "dialogs/edit_text.h"
#include "input/input.h"

/* ---------- constants */

#define THIS_FILE "..\\dialogs\\edit_text.cpp"

/* ---------- macros */

#define valid_edit_text(edit) ((edit) && (edit)->buffer && (edit)->maximum_length > 0 && strlen((edit)->buffer) <= (unsigned int)(edit)->maximum_length)

/* ---------- prototypes */

static void edit_text_fix_selection(edit_text *edit);

/* ---------- public code */

void edit_text_new(edit_text *edit)
{
	match_assert(THIS_FILE, 24, valid_edit_text(edit));
	edit_text_selection_reset(edit);
}

void edit_text_handle_key(edit_text *edit, key_stroke const *key)
{
	match_assert(THIS_FILE, 34, valid_edit_text(edit));

	edit_text_fix_selection(edit);

	if (key->key_code == _key_backspace || key->key_code == _key_delete)
	{
		short selection_start;
		short selection_end;

		if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			memmove_guarded(&edit->buffer[selection_start], &edit->buffer[selection_end], strlen(&edit->buffer[selection_end]) + 1,
				edit->buffer, edit->maximum_length);
			edit->insertion_point_index = selection_start;
			edit->selection_start_index = NONE;
		}
		else if (key->key_code == _key_backspace && edit->insertion_point_index > 0)
		{
			short old_insertion_point_index = edit->insertion_point_index;

			edit->insertion_point_index -= 1;
			memmove_guarded(&edit->buffer[edit->insertion_point_index], &edit->buffer[old_insertion_point_index], strlen(&edit->buffer[old_insertion_point_index]) + 1,
				edit->buffer, edit->maximum_length);
		}
		else if (key->key_code == _key_delete && edit->insertion_point_index < strlen(edit->buffer))
		{
			short deletion_point_index = edit->insertion_point_index;

			deletion_point_index += 1;
			memmove_guarded(&edit->buffer[edit->insertion_point_index], &edit->buffer[deletion_point_index], strlen(&edit->buffer[deletion_point_index]) + 1,
				edit->buffer, edit->maximum_length);
		}
	}
	else if (key->key_code == _key_left_arrow || key->key_code == _key_right_arrow)
	{
		short selection_start;
		short selection_end;

		if (!TEST_FLAG(key->modifier_flags, _key_modifier_shift_bit) && edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			if (key->key_code == _key_left_arrow)
			{
				edit->insertion_point_index = selection_start;
				edit->selection_start_index = NONE;
			}
			else
			{
				edit->insertion_point_index = selection_end;
				edit->selection_start_index = NONE;
			}
		}
		else
		{
			if (TEST_FLAG(key->modifier_flags, _key_modifier_shift_bit) && edit->selection_start_index == NONE)
			{
				edit->selection_start_index = edit->insertion_point_index;
			}

			if (key->key_code == _key_left_arrow && edit->insertion_point_index > 0)
			{
				edit->insertion_point_index -= 1;
			}
			else if (key->key_code == _key_right_arrow && edit->insertion_point_index < strlen(edit->buffer))
			{
				edit->insertion_point_index += 1;
			}

			if (edit->selection_start_index == edit->insertion_point_index)
			{
				edit->selection_start_index = NONE;
			}
		}
	}
	else if (key->ascii_code && key->ascii_code != NONE)
	{
		short selection_start;
		short selection_end;

		if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			memmove_guarded(&edit->buffer[selection_start] + 1, &edit->buffer[selection_end], strlen(&edit->buffer[selection_end]) + 1,
				edit->buffer, edit->maximum_length);
			edit->insertion_point_index = selection_start;
			edit->selection_start_index = NONE;
			edit->buffer[edit->insertion_point_index++] = key->ascii_code;
		}
		else if (strlen(edit->buffer) < edit->maximum_length)
		{
			/* without the terminator, as the original does */
			void *destination = &edit->buffer[edit->insertion_point_index] + 1;
			void const *source = &edit->buffer[edit->insertion_point_index];
			unsigned long size = strlen(&edit->buffer[edit->insertion_point_index]);
			void *buffer = edit->buffer;
			unsigned long buffer_size = edit->maximum_length;

			memmove_guarded(destination, source, size, buffer, buffer_size);
			edit->buffer[edit->insertion_point_index++] = key->ascii_code;
		}
	}
}

void edit_text_selection_reset(edit_text *edit)
{
	match_assert(THIS_FILE, 165, valid_edit_text(edit));

	edit_text_fix_selection(edit);
	edit->insertion_point_index = (short)strlen(edit->buffer);
	edit->selection_start_index = NONE;
}

unsigned char edit_text_get_selection_indices(edit_text *edit, short *start_index, short *end_index)
{
	unsigned char selection_valid = false;

	match_assert(THIS_FILE, 180, valid_edit_text(edit));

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
