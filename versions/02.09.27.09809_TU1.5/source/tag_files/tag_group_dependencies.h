#ifndef __TAG_GROUP_DEPENDENCIES_H__
#define __TAG_GROUP_DEPENDENCIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_marked_tags = 10000
};

enum e_tag_reload_stage;

/* ---------- classes */

class c_tag_marker
{
private:
	c_static_flags<k_maximum_marked_tags> m_marked_tags;
};

/* ---------- prototypes */

void tag_group_dependencies_initialize(void);
void tag_group_dependencies_dispose(void);
long tag_group_dependencies_get_tracked_tag_index(void);
void tag_group_dependencies_mark_tag_for_reload(long tag_index, c_tag_marker *tag_marker);
void tag_group_dependencies_register_dependency(long parent_tag_index, long child_tag_index);
void tag_group_dependencies_register_tag_get(long accessed_tag_index);
void tag_group_dependencies_register_tag_unload(long unloaded_tag_index);
void tag_group_dependencies_reload_changed_tags(e_tag_reload_stage reload_stage);

#endif // __TAG_GROUP_DEPENDENCIES_H__
