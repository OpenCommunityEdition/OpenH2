#ifndef __EDIT_TEXT_H__
#define __EDIT_TEXT_H__
#pragma once

/* ---------- types */

struct edit_text
{
	char *buffer;
	short maximum_length;
	short insertion_point_index;
	short selection_start_index;
};

/* ---------- forward declarations */

struct key_stroke;

/* ---------- prototypes */

void edit_text_new(edit_text *edit);
void edit_text_handle_key(edit_text *edit, key_stroke const *key);
void edit_text_selection_reset(edit_text *edit);
unsigned char edit_text_get_selection_indices(edit_text *edit, short *start_index, short *end_index);

#endif // __EDIT_TEXT_H__
