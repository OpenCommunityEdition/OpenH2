#ifndef __OBJECTS_PROFILE_H__
#define __OBJECTS_PROFILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_id.h"
#include "cseries/profile.h"

/* ---------- constants */

enum e_object_profile_section
{
	_object_profile_section_update = 0,
	_object_profile_section_move,
	k_object_profile_sections_count
};

/* ---------- forward declarations */

enum string_id;
class c_model_animation_graph;

/* ---------- types */

/* An animation that was applied to an object in this frame. */
struct s_object_instance_animation_record
{
	string_id animation_name;
	short compression_type;
	short node_count;
	long data_size;
	real weight;
};

/* Adds the time from its construction to its destruction to the times of an object and of its definition. */
class c_object_update_watch : public c_stop_watch
{
public:
	c_object_update_watch(long object_index, long object_type, long definition_index, long profile_section);
	~c_object_update_watch();

	void hold();
	void resume();

private:
	long m_object_index;
	long m_object_type;
	long m_definition_index;
	long m_profile_section;
};

/* ---------- prototypes */

void object_profile_reset(void);
bool object_profile_query_object_instance_cpu_times(long object_index, real *out_object_cpu_times);
s_object_instance_animation_record const *object_profile_get_object_animation_timing(long object_index, long *out_animation_record_count);
long object_profile_query_object_definition_cpu_times(long maximum_count, long *out_object_tag_indices, real *out_object_cpu_times, long *out_occurrences);
void object_profile_record_animation_timing(long object_index, c_model_animation_graph const *graph, c_animation_id animation_id, unsigned long const *node_flags, real weight);

#endif // __OBJECTS_PROFILE_H__
