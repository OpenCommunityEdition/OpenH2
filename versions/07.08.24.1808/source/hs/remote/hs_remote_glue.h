#ifndef __HS_REMOTE_GLUE_H__
#define __HS_REMOTE_GLUE_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"

/* ---------- types */

class c_hs_remote_tag_commands;

/* ---------- prototypes */

/* The real names of these are not known. They tell whether there are remote commands for the tags of a group, and create the boards with them. */
bool tag_group_has_remote_commands(unsigned long group_tag);
void hs_remote_boards_new_for_tag_group(unsigned long group_tag, array_template<c_hs_remote_tag_commands *> *out_remote_commands);
void hs_remote_boards_new_for_name(char const *name, array_template<c_hs_remote_tag_commands *> *out_remote_commands);

#endif // __HS_REMOTE_GLUE_H__
