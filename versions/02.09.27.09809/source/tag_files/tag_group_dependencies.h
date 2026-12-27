#ifndef __TAG_GROUP_DEPENDENCIES_H__
#define __TAG_GROUP_DEPENDENCIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#ifdef TAG_BUILD
#include "memory/data.h"
#endif // TAG_BUILD
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_marked_tags = 10000
};

#ifdef TAG_BUILD
enum e_tag_reload_stage
{
	/* only the tags of groups that can be reloaded */
	_tag_reload_stage_reloadable_groups = 0,
	_tag_reload_stage_all_groups,
	NUMBER_OF_TAG_RELOAD_STAGES
};
#else
enum e_tag_reload_stage;
#endif

/* ---------- classes */

class c_tag_marker
{
#ifdef TAG_BUILD
public:
	c_tag_marker();

	bool mark(long tag_index);

#endif // TAG_BUILD
private:
	c_static_flags<k_maximum_marked_tags> m_marked_tags;
};

/* ---------- prototypes */

void tag_group_dependencies_initialize(void);
void tag_group_dependencies_dispose(void);
#ifdef TAG_BUILD
void tag_group_dependencies_reset(void);
void tag_group_dependencies_set_tracked_tag_index(long in_tag_index);
#endif // TAG_BUILD
long tag_group_dependencies_get_tracked_tag_index(void);
void tag_group_dependencies_mark_tag_for_reload(long tag_index, c_tag_marker *tag_marker);
void tag_group_dependencies_register_dependency(long parent_tag_index, long child_tag_index);
void tag_group_dependencies_register_tag_get(long accessed_tag_index);
void tag_group_dependencies_register_tag_unload(long unloaded_tag_index);
void tag_group_dependencies_reload_changed_tags(e_tag_reload_stage reload_stage);

#ifdef TAG_BUILD
void tag_group_dependencies_reset(void);
void tag_group_dependencies_set_tracked_tag_index(long in_tag_index);
long tag_group_dependencies_reload_tag(long tag_index);

/* ---------- classes */

/* While it exists, no tag depends on the tags that are looked up. The original's name is not known. */
class c_tag_group_dependencies_tracking_suspender
{
public:
	c_tag_group_dependencies_tracking_suspender()
	{
		m_tracked_tag_index = tag_group_dependencies_get_tracked_tag_index();
		tag_group_dependencies_set_tracked_tag_index(NONE);
	}

	~c_tag_group_dependencies_tracking_suspender()
	{
		tag_group_dependencies_set_tracked_tag_index(m_tracked_tag_index);
	}

private:
	long m_tracked_tag_index;
};

/* ---------- globals */

extern bool debug_tag_dependencies;

#endif // TAG_BUILD

#endif // __TAG_GROUP_DEPENDENCIES_H__
