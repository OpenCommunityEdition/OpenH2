#ifndef __TAG_REMOTE_COMMAND_BUILDER_H__
#define __TAG_REMOTE_COMMAND_BUILDER_H__
#pragma once

/* ---------- forward declarations */

class block_information;
class field_information;

/* ---------- prototypes */

/* Where the current element of a block, or a field of it, is when every block of the tag has its maximum size. */
__int64 tag_remote_command_get_block_offset(block_information* block_info);
__int64 tag_remote_command_get_field_offset(field_information* field_info);

#endif // __TAG_REMOTE_COMMAND_BUILDER_H__
