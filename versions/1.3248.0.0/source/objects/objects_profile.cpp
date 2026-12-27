#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\objects_profile.cpp"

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

bool object_definition_profile_section_compare(long a, long b, void const *compare_data);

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

/* ---------- private code */

bool object_definition_profile_section_compare(long a, long b, void const *compare_data)
{
	s_object_definition_profile_section const *section_array = (s_object_definition_profile_section const *)compare_data;
	s_object_definition_profile_section const *section_a = &section_array[a];
	s_object_definition_profile_section const *section_b = &section_array[b];

	return section_a->update_time < section_b->update_time;
}
