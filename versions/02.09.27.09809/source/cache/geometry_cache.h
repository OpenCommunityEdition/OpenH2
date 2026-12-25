#ifndef __GEOMETRY_CACHE_H__
#define __GEOMETRY_CACHE_H__
#pragma once

/* ---------- headers */

#include "cache/physical_memory_map.h"
#include "cache/predicted_resources.h"
#include "cutscene/cinematics.h"
#include "geometry/geometry_block.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_geometry_block_type
{
	_geometry_block_type_all = 0,
	_geometry_block_type_bsp_geometry,
	_geometry_block_type_screenshot
};

enum e_geometry_block_info_bit
{
	_geometry_block_cached_bit = 0,
	_geometry_block_uses_dynamic_cache_bit,
	_geometry_block_predicted_bit,
	k_number_of_geometry_block_info_bits
};

/* The flags of _geometry_cache_block_query. */
enum
{
	_geometry_cache_query_block_bit = 0,
	_geometry_cache_query_load_bit,
	_geometry_cache_query_predict_bit,
	_geometry_cache_query_important_bit
};

/* ---------- types */

struct geometry_block_info
{
	long geometry_block_offset;
	long geometry_block_size;
	long section_data_size;
	long resource_data_size;
	tag_block resources;
	long owner_tag_index;
	short owner_tag_section_offset;
	bool runtime_section_data_valid;
	c_flags<e_geometry_block_info_bit, unsigned char, k_number_of_geometry_block_info_bits> flags;
	long runtime_cache_block_index;
};

struct geometry_cache_debug_options_definition
{
	bool display_cache_graph;
	bool display_cache_list;
	bool status;
	bool block_warning;
	bool never_block;
	bool debug_display;
	bool stab_reload;
};

/* ---------- prototypes */

void geometry_cache_new(void);
void geometry_cache_delete(void);
void geometry_cache_memory_initialize(e_map_memory_configuration memory_configuration);
void geometry_cache_memory_dispose(void);
void geometry_cache_open(void);
void geometry_cache_close(void);
bool geometry_cache_in_use(void);
bool geometry_cache_predict(geometry_block_info *block_info);
void geometry_cache_block_for_one_frame(e_geometry_block_type block_type);
bool geometry_cache_is_blocking(void);
void geometry_cache_update_for_render(void);
bool geometry_cache_is_blocking(void);
void geometry_cache_try_and_block_if_stabbed(void);
void geometry_cache_idle(void);
void geometry_cache_block_new(geometry_block_info *block_info);
void geometry_cache_block_delete(geometry_block_info *block_info);
void geometry_cache_set_blocking(bool blocking);
bool _geometry_cache_block_query(geometry_block_info *block_info, long flags);
void geometry_cache_flush(void);
void geometry_cache_flush_tag(long owner_tag_index);
void geometry_cache_clear_structure_block_pending_count(void);
long geometry_cache_get_structure_block_pending_count(void);
void geometry_cache_list_print_string(char *buffer, long buffer_size, long block_index);
void geometry_cache_debug_render(void);
long geometry_cache_get_locked_size(void);
void geometry_cache_get_base_address_and_size(void **base_address, long *size);

/* ---------- globals */

extern geometry_cache_debug_options_definition geometry_cache_debug_options;

/* ---------- inline code */

inline bool geometry_cache_block_loaded(geometry_block_info const *block_info)
{
	return _geometry_cache_block_query((geometry_block_info *)block_info, 0);
}

inline bool geometry_cache_block_precache(geometry_block_info *block_info)
{
	return _geometry_cache_block_query(block_info, FLAG(_geometry_cache_query_load_bit));
}

inline bool geometry_cache_block_important_precache(geometry_block_info *block_info)
{
	return _geometry_cache_block_query(block_info, FLAG(_geometry_cache_query_load_bit) | FLAG(_geometry_cache_query_important_bit));
}

inline bool geometry_cache_block_load(geometry_block_info *block_info)
{
	bool result = _geometry_cache_block_query(block_info, FLAG(_geometry_cache_query_block_bit) | FLAG(_geometry_cache_query_load_bit));

	if (!result)
	{
		c_prediction_stats::stats_add_missed_resource(_predicted_resource_cluster_geometry);
	}

	if (geometry_block_info_valid(block_info) && cinematic_in_progress())
	{
		c_prediction_stats::add_requrested_geometry_blocks(block_info);
	}

	return result;
}

#endif // __GEOMETRY_CACHE_H__
