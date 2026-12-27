/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/objects_profile.h"

#include "animations/animation_compute_orientations.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/animation_codecs.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "render/render_objects.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\objects_profile.cpp"

enum
{
	k_maximum_object_definition_profile_sections = 10000,
	k_maximum_object_instance_profile_sections = 2048,
	k_maximum_animation_records_per_object = 32
};

/* ---------- types */

struct s_object_definition_profile_section
{
	__int64 update_time;
	long occurrences;
	long definition_index;
};

struct s_object_instance_profile_section
{
	unsigned long object_index;
	__int64 update_time[k_object_profile_sections_count];
	long animation_record_count;
	s_object_instance_animation_record animation_records[k_maximum_animation_records_per_object];
};

/* ---------- prototypes */

static s_object_instance_profile_section *object_instance_profile_section_get(long object_index, bool create);
static bool object_definition_profile_section_compare(long a, long b, void const *compare_data);
static bool object_instance_profile_section_sort_compare(long a, long b, void const *compare_data);
static long object_instance_profile_section_search_compare(long object_index, long profile_section_index, void const *compare_data);

/* ---------- globals */

/* The queues hold the indices of the sections in use. */
static long g_object_instance_profile_queue[k_maximum_object_instance_profile_sections];
static long g_object_definition_profile_queue[k_maximum_object_definition_profile_sections];
static s_object_instance_profile_section g_object_instance_profile_sections[k_maximum_object_instance_profile_sections];
static s_object_definition_profile_section g_object_definition_profile_sections[k_maximum_object_definition_profile_sections];
static long g_object_definition_profile_queue_count;
static long g_object_instance_profile_queue_count;
static bool g_object_instance_profile_queue_needs_sort;
static bool g_object_profile_needs_full_reset = true;

/* ---------- public code */

void object_profile_reset(void)
{
	if (g_object_profile_needs_full_reset || g_object_definition_profile_queue_count > 0)
	{
		csmemset(g_object_definition_profile_sections, NONE, sizeof(g_object_definition_profile_sections));
		g_object_definition_profile_queue_count = 0;
	}

	if (g_object_profile_needs_full_reset || g_object_instance_profile_queue_count > 0)
	{
		csmemset(g_object_instance_profile_sections, NONE, sizeof(g_object_instance_profile_sections));
		g_object_instance_profile_queue_count = 0;
		g_object_instance_profile_queue_needs_sort = false;
	}

	g_object_profile_needs_full_reset = false;
}

long object_profile_query_object_definition_cpu_times(long maximum_count, long *out_object_tag_indices, real *out_object_cpu_times, long *out_occurrences)
{
	long count;

	match_assert(THIS_FILE, 90, out_object_tag_indices);
	match_assert(THIS_FILE, 91, out_object_cpu_times);
	match_assert(THIS_FILE, 92, out_occurrences);

	count = 0;
	if (g_object_definition_profile_queue_count > 0)
	{
		qsort_4byte(g_object_definition_profile_queue, g_object_definition_profile_queue_count, object_definition_profile_section_compare, g_object_definition_profile_sections);

		count = MIN(maximum_count, g_object_definition_profile_queue_count);
		for (long index = 0; index < count; index++)
		{
			long section_index = g_object_definition_profile_queue[index];

			if (_tmpl_IN_RANGE<long>(section_index, 0, k_maximum_object_definition_profile_sections - 1))
			{
				s_object_definition_profile_section const *section = &g_object_definition_profile_sections[section_index];

				out_object_tag_indices[index] = section->definition_index;
				out_object_cpu_times[index] = profile_time_to_msec(0, section->update_time);
				out_occurrences[index] = section->occurrences;
			}
			else
			{
				out_object_tag_indices[index] = NONE;
				out_object_cpu_times[index] = 0.0f;
				out_occurrences[index] = 0;
			}
		}
	}

	return count;
}

bool object_profile_query_object_instance_cpu_times(long object_index, real *out_object_cpu_times)
{
	long search_index;
	bool success = false;

	match_assert(THIS_FILE, 139, object_index!=NONE);
	match_assert(THIS_FILE, 140, out_object_cpu_times);

	if (g_object_instance_profile_queue_needs_sort)
	{
		qsort_4byte(g_object_instance_profile_queue, g_object_instance_profile_queue_count, object_instance_profile_section_sort_compare, g_object_instance_profile_sections);
		g_object_instance_profile_queue_needs_sort = false;
	}

	search_index = bsearch_4byte(object_index, g_object_instance_profile_queue, g_object_instance_profile_queue_count, object_instance_profile_section_search_compare, g_object_instance_profile_sections);

	if (search_index >= 0 && search_index < g_object_instance_profile_queue_count)
	{
		long profile_section_index = g_object_instance_profile_queue[search_index];
		s_object_instance_profile_section const *object_profile_section;
		long time_index;

		match_assert(THIS_FILE, 163, profile_section_index>=0 && profile_section_index<NUMBEROF(g_object_instance_profile_sections));
		object_profile_section = &g_object_instance_profile_sections[profile_section_index];
		match_assert(THIS_FILE, 165, object_profile_section->object_index==object_index);

		for (time_index = 0; time_index < k_object_profile_sections_count; time_index++)
		{
			out_object_cpu_times[time_index] = profile_time_to_msec(0, object_profile_section->update_time[time_index]);
		}

		success = true;
	}
	else
	{
		for (long index = 0; index < g_object_instance_profile_queue_count; index++)
		{
			long section_index = g_object_instance_profile_queue[index];

			match_assert(THIS_FILE, 183, section_index>=0 && section_index<NUMBEROF(g_object_instance_profile_sections));
			match_assert(THIS_FILE, 184, g_object_instance_profile_sections[section_index].object_index!=object_index);
		}

		{
			long section_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);

			match_assert(THIS_FILE, 192, section_index>=0 && section_index<NUMBEROF(g_object_instance_profile_sections));
			match_assert(THIS_FILE, 193, g_object_instance_profile_sections[section_index].object_index!=object_index);
		}
	}

	return success;
}

void object_profile_record_animation_timing(long object_index, c_model_animation_graph const *graph, c_animation_id animation_id, unsigned long const *node_flags, real weight)
{
	c_model_animation const *animation;

	match_assert(THIS_FILE, 208, graph);
	match_assert(THIS_FILE, 209, animation_id.valid());

	animation = graph->get_animation(animation_id);

	if (debug_objects && debug_objects_animation_times)
	{
		s_object_instance_profile_section *object_profile_section = object_instance_profile_section_get(object_index, true);

		if (object_profile_section && object_profile_section->animation_record_count < NUMBEROF(object_profile_section->animation_records))
		{
			s_object_instance_animation_record *animation_record = &object_profile_section->animation_records[object_profile_section->animation_record_count++];
			c_animation_data animation_data;
			long compression_type = NONE;
			long data_size;
			long node_count;

			graph->get_animation_data(animation_id, &animation_data);
			data_size = animation_data.total_size();

			if (node_flags)
			{
				node_count = bit_vector_count_bits(node_flags, MAXIMUM_NODES_PER_MODEL);
			}
			else
			{
				unsigned long animated_node_flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_NODES_PER_MODEL)];

				csmemset(animated_node_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(animation->node_count) * sizeof(unsigned long));

				if (animation_data.contains_static_node_flags_data())
				{
					bit_vector_or(animation->node_count, animated_node_flags, animation_data.get_static_rotation_flags(), animated_node_flags);
					bit_vector_or(animation->node_count, animated_node_flags, animation_data.get_static_translation_flags(), animated_node_flags);
					bit_vector_or(animation->node_count, animated_node_flags, animation_data.get_static_scale_flags(), animated_node_flags);
				}

				if (animation_data.contains_animated_node_flags_data())
				{
					bit_vector_or(animation->node_count, animated_node_flags, animation_data.get_animated_rotation_flags(), animated_node_flags);
					bit_vector_or(animation->node_count, animated_node_flags, animation_data.get_animated_translation_flags(), animated_node_flags);
					bit_vector_or(animation->node_count, animated_node_flags, animation_data.get_animated_scale_flags(), animated_node_flags);
				}

				node_count = bit_vector_count_bits(animated_node_flags, animation->node_count);
			}

			if (animation->contains_compressed_data())
			{
				s_animation_codec_header const *codec_header = (s_animation_codec_header const *)animation_data.get_compressed_data();

				match_assert(THIS_FILE, 258, codec_header->compression_type>=0 && codec_header->compression_type<k_total_animation_codecs);
				compression_type = codec_header->compression_type;
			}

			animation_record->animation_name = animation->name;
			animation_record->compression_type = (short)compression_type;
			animation_record->data_size = data_size;
			animation_record->node_count = (short)node_count;
			animation_record->weight = weight;
		}
	}
}

s_object_instance_animation_record const *object_profile_get_object_animation_timing(long object_index, long *out_animation_record_count)
{
	s_object_instance_profile_section const *object_profile_section = object_instance_profile_section_get(object_index, false);
	long record_count = 0;
	s_object_instance_animation_record const *records = NULL;

	if (object_profile_section)
	{
		record_count = object_profile_section->animation_record_count;
		records = object_profile_section->animation_records;
	}

	match_assert(THIS_FILE, 287, out_animation_record_count);
	*out_animation_record_count = record_count;

	return records;
}

c_object_update_watch::c_object_update_watch(long object_index, long object_type, long definition_index, long profile_section)
{
	m_object_index = object_index;
	m_object_type = object_type;
	m_definition_index = definition_index;
	m_profile_section = profile_section;
}

c_object_update_watch::~c_object_update_watch()
{
	if ((debug_objects && debug_objects_profile_times) || profile_object_definition_time_enabled())
	{
		if (m_definition_index != NONE)
		{
			long profile_section_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(m_definition_index);
			s_object_definition_profile_section *definition_profile_section = &g_object_definition_profile_sections[profile_section_index];

			if (definition_profile_section->definition_index == NONE &&
				_tmpl_IN_RANGE<long>(g_object_definition_profile_queue_count, 0, k_maximum_object_definition_profile_sections - 1))
			{
				g_object_definition_profile_queue[g_object_definition_profile_queue_count++] = profile_section_index;
				definition_profile_section->definition_index = m_definition_index;
				definition_profile_section->occurrences = 0;
				definition_profile_section->update_time = 0;
			}

			if (definition_profile_section->definition_index == m_definition_index)
			{
				definition_profile_section->update_time += total_elapsed_time_in_cycles();
				definition_profile_section->occurrences++;
			}
		}

		if (m_object_index != NONE)
		{
			s_object_instance_profile_section *object_profile_section = object_instance_profile_section_get(m_object_index, true);

			if (object_profile_section)
			{
				__int64 elapsed_time = total_elapsed_time_in_cycles();
				real elapsed_msec = profile_time_to_msec(0, elapsed_time);

				match_assert(THIS_FILE, 342, m_profile_section>=0 && m_profile_section<NUMBEROF(object_profile_section->update_time));
				object_profile_section->update_time[m_profile_section] += elapsed_time;

				match_assert(THIS_FILE, 345, m_object_type>=0 && m_object_type<k_object_types_count);
				profile_attribute_direct(_profile_system_object_types, m_object_type, elapsed_msec);
			}
		}
	}
}

void c_object_update_watch::hold()
{
	c_stop_watch::hold();
}

void c_object_update_watch::resume()
{
	c_stop_watch::start();
}

/* ---------- private code */

static s_object_instance_profile_section *object_instance_profile_section_get(long object_index, bool create)
{
	long profile_section_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);
	s_object_instance_profile_section *object_profile_section = &g_object_instance_profile_sections[profile_section_index];

	if (create &&
		object_profile_section->object_index != object_index &&
		(object_profile_section->object_index != NONE || g_object_instance_profile_queue_count < NUMBEROF(g_object_instance_profile_queue)))
	{
		if (object_profile_section->object_index == NONE)
		{
			g_object_instance_profile_queue[g_object_instance_profile_queue_count++] = profile_section_index;
		}

		csmemset(object_profile_section, 0, sizeof(*object_profile_section));
		object_profile_section->object_index = object_index;
		g_object_instance_profile_queue_needs_sort = true;
	}

	if (object_profile_section->object_index != object_index)
	{
		object_profile_section = NULL;
	}

	return object_profile_section;
}

static bool object_definition_profile_section_compare(long a, long b, void const *compare_data)
{
	s_object_definition_profile_section const *section_array = (s_object_definition_profile_section const *)compare_data;
	s_object_definition_profile_section const *section_a = &section_array[a];
	s_object_definition_profile_section const *section_b = &section_array[b];

	return section_a->update_time < section_b->update_time;
}

static bool object_instance_profile_section_sort_compare(long a, long b, void const *compare_data)
{
	s_object_instance_profile_section const *section_array = (s_object_instance_profile_section const *)compare_data;
	s_object_instance_profile_section const *section_a = &section_array[a];
	s_object_instance_profile_section const *section_b = &section_array[b];

	return section_a->object_index > section_b->object_index;
}

static long object_instance_profile_section_search_compare(long object_index, long profile_section_index, void const *compare_data)
{
	s_object_instance_profile_section const *section_array = (s_object_instance_profile_section const *)compare_data;
	s_object_instance_profile_section const *section = &section_array[profile_section_index];

	match_assert(THIS_FILE, 436, profile_section_index>=0 && profile_section_index<NUMBEROF(g_object_instance_profile_queue));

	if (object_index < section->object_index)
	{
		return -1;
	}
	else if (object_index > section->object_index)
	{
		return 1;
	}
	else
	{
		return 0;
	}
}
