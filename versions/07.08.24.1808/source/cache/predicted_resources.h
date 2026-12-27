#ifndef __PREDICTED_RESOURCES_H__
#define __PREDICTED_RESOURCES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/console.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_predicted_resource_type
{
	_predicted_resource_bitmap = 0,
	_predicted_resource_sound,
	_predicted_resource_render_model_geometry,
	_predicted_resource_cluster_geometry,
	_predicted_resource_cluster_instanced_geometry,
	_predicted_resource_lightmap_geometry_object_buckets,
	_predicted_resource_lightmap_geometry_instance_buckets,
	_predicted_resource_lightmap_cluster_bitmaps,
	_predicted_resource_lightmap_instance_bitmaps,
	k_number_of_predicted_resource_types
};

/* ---------- forward declarations */

struct geometry_block_info;

/* ---------- types */

struct predicted_resource
{
	short type;
	short resource_index;
	long tag_index;
};

/* What display_stats prints as "p", "m" and "o", each followed by its highest value so far. */
struct prediction_statistic
{
	long predicted_count;
	long missed_count;
	long other_count;
	long maximum_predicted_count;
	long maximum_missed_count;
	long maximum_other_count;
};

struct cinematic_geometry_prediction_entry
{
	string_id animation_name;
	long tick;
	geometry_block_info *block_info;
	char tag_name[256];
	long render_model_index;
	bool is_instance;
	long section_index;
	long lightmap_bucket_index;
};

class c_prediction_stats
{
public:
	enum
	{
		k_maximum_requested_geometry_blocks = 512,
		k_maximum_cinematic_prediction_entries = 20480
	};

	static void stats_initialize()
	{
		csmemset(m_stats, 0, sizeof(m_stats));
		status_lines_initialize(m_status_lines, m_status_flags, k_number_of_predicted_resource_types);
		csmemset(m_status_flags, 0, sizeof(m_status_flags));
		m_num_of_requested_geometry_blocks = 0;
		m_num_of_requested_geometry_blocks_last_frame = 0;
		m_cinematic_prediction_scripts_buffer = NULL;
		m_num_of_cinematic_prediction_entries = 0;
	}

	static void stats_clear()
	{
		for (long type = 0; type < k_number_of_predicted_resource_types; type++)
		{
			m_stats[type].missed_count = 0;
			m_stats[type].predicted_count = 0;
			m_stats[type].other_count = 0;
		}
	}

	static void stats_add_predicted_resource(long type)
	{
		m_stats[type].predicted_count++;

		if (m_display_stats && m_stats[type].predicted_count > m_stats[type].maximum_predicted_count)
		{
			m_stats[type].maximum_predicted_count = m_stats[type].predicted_count;
		}
	}

	static void stats_add_missed_resource(long type)
	{
		m_stats[type].missed_count++;

		if (m_display_stats && m_stats[type].missed_count > m_stats[type].maximum_missed_count)
		{
			m_stats[type].maximum_missed_count = m_stats[type].missed_count;
		}
	}

	static void display_stats();
	static void update_cinematic_stats(string_id animation_name, real animation_time);
	static void generate_cinematic_prediction_scripts();
	static void add_requrested_geometry_blocks(geometry_block_info *block_info);
	static void initialze_for_script_generation();

	static geometry_block_info *m_requested_geometry_blocks_last_frame[k_maximum_requested_geometry_blocks];
	static geometry_block_info *m_requested_geometry_blocks[k_maximum_requested_geometry_blocks];
	static bool m_status_flags[k_number_of_predicted_resource_types];
	static prediction_statistic m_stats[k_number_of_predicted_resource_types];
	static bool m_display_stats;
	static bool m_generate_prediction_scripts;
	static string_id m_last_animation_name;
	static real m_last_animation_time;
	static long m_num_of_requested_geometry_blocks;
	static long m_num_of_requested_geometry_blocks_last_frame;
	static cinematic_geometry_prediction_entry *m_cinematic_prediction_scripts_buffer;
	static long m_num_of_cinematic_prediction_entries;
	static s_status_line m_status_lines[k_number_of_predicted_resource_types];
};

/* ---------- prototypes */

#ifndef TAG_BUILD
long hs_get_prediction_ticks_ahead(void);
void hs_predict_model_section(long render_model_index, long section_index);
void hs_predict_structure_section(short structure_bsp_index, long section_index, bool is_instance);
void hs_predict_lightmap_bucket(short structure_bsp_index, long bucket_index);
void hs_predict_bitmap(long tag_index, long bitmap_index);
bool predicted_resources_precache_all(tag_block *predicted_resources);
bool predicted_resources_precache_low(tag_block *predicted_resources);
bool predicted_resources_precache_important(tag_block *predicted_resources);
bool predicted_resources_precache_no_instances(tag_block *predicted_resources);
#else
/* The tools predict nothing. */
inline long hs_get_prediction_ticks_ahead(void) { return 0; }
inline void hs_predict_model_section(long render_model_index, long section_index) {}
inline void hs_predict_structure_section(long structure_bsp_index, long section_index, bool is_instance) {}
inline void hs_predict_lightmap_bucket(long structure_bsp_index, long bucket_index) {}
inline void hs_predict_bitmap(long bitmap_group_index, long bitmap_index) {}
inline bool predicted_resources_precache_all(tag_block *predicted_resources) { return true; }
inline bool predicted_resources_precache_low(tag_block *predicted_resources) { return true; }
inline bool predicted_resources_precache_important(tag_block *predicted_resources) { return true; }
#endif
#ifdef TAG_BUILD
void predicted_resources_clear(tag_block *predicted_resources);
void predicted_resources_add_resource(tag_block *predicted_resources, short type, long tag_index, short resource_index);
void predicted_resources_add_resoures_from_object_index(tag_block *predicted_resources, long object_index, bool only_predictable_types);
long predicted_resources_size(tag_block *predicted_resources);
void predicted_resources_add_resources_from_model_tag(tag_block *predicted_resources, long model_index, bool add_geometry, bool add_bitmaps);
void predicted_resources_add_resources_from_render_model_tag(tag_block *predicted_resources, long render_model_index, bool add_geometry, bool add_bitmaps);
void predicted_resources_add_resources_from_shader_tag(tag_block *predicted_resources, long shader_index);
void predicted_resources_add_resources_from_cluster(tag_block *predicted_resources, long structure_bsp_index, long structure_bsp_block_index, long cluster_index);
void predicted_resources_add_resources_from_effect_tag(tag_block *predicted_resources, long effect_index);
void predicted_resources_add_resources_from_particle_tag(tag_block *predicted_resources, long particle_index);
void predicted_resources_add_resources_from_weapon_tag(tag_block *predicted_resources, long weapon_index);
#endif
void predicted_resources_initialize(void);
void predicted_resources_dispose(void);
void predicted_resources_initialize_for_new_map(void);
void predicted_resources_dispose_from_old_map(void);
void predicted_resources_initialize_for_new_structure_bsp(void);
void predicted_resources_dispose_from_old_structure_bsp(void);
void predicted_resources_predict_item_bitmaps(tag_block const *item_bitmaps);
bool find_cache_block(geometry_block_info *block_info, long *render_model_index, long *section_index, bool *is_instance, long *lightmap_bucket_index);

#endif // __PREDICTED_RESOURCES_H__
