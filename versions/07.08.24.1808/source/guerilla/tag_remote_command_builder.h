#ifndef __TAG_REMOTE_COMMAND_BUILDER_H__
#define __TAG_REMOTE_COMMAND_BUILDER_H__
#pragma once

/* ---------- forward declarations */

class block_information;
class field_information;

/* ---------- types */

/* New in 2007. Only the members' places and sizes are known: all names of these two structures are ours. */
struct s_tag_remote_update_field
{
	char name[32];
	short type;
	short unused; /* never written */
	long offset;
};

/* What a connected game needs to change one field of a tag. */
struct s_tag_remote_update_command
{
	char tag_name[256];
	unsigned long group_tag;
	__int64 offset;
	long element_index;
	s_tag_remote_update_field field;
};

/* ---------- prototypes */

/* The name is ours. Nothing in guerilla calls it. */
bool tag_remote_command_build_update(field_information* source_field, s_tag_remote_update_command* out_update_command);

/* Where the current element of a block, or a field of it, is when every block of the tag has its maximum size. */
__int64 tag_remote_command_get_block_offset(block_information* block_info);
__int64 tag_remote_command_get_field_offset(field_information* field_info);

#endif // __TAG_REMOTE_COMMAND_BUILDER_H__
