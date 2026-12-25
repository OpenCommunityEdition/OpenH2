/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_group_dependencies.h"

/* ---------- public code */

void tag_group_dependencies_initialize(void)
{
}

void tag_group_dependencies_dispose(void)
{
}

void tag_group_dependencies_reset(void)
{
}

long tag_group_dependencies_get_tracked_tag_index(void)
{
	return NONE;
}

void tag_group_dependencies_set_tracked_tag_index(long in_tag_index)
{
}

void tag_group_dependencies_register_dependency(long parent_tag_index, long child_tag_index)
{
}

void tag_group_dependencies_register_tag_get(long accessed_tag_index)
{
}

void tag_group_dependencies_register_tag_unload(long unloaded_tag_index)
{
}

void tag_group_dependencies_mark_tag_for_reload(long tag_index, c_tag_marker *tag_marker)
{
}

void tag_group_dependencies_reload_changed_tags(e_tag_reload_stage reload_stage)
{
}

long tag_group_dependencies_reload_single_tag(long tag_index)
{
	return NONE;
}
