#ifndef __EDITOR_CAN_EDIT_H__
#define __EDITOR_CAN_EDIT_H__
#pragma once

/* ---------- forward declarations */

class field_information;

/* ---------- prototypes */

/* The guerilla of 2007 opens only some groups of tags and hides some fields. The names of the file and of its functions are guesses. */
bool editor_can_open_tag_group(unsigned long group_tag);
bool editor_can_open_tag_extension(char const* extension); /* with its point */
bool field_information_is_visible(field_information* field_info);

#endif // __EDITOR_CAN_EDIT_H__
