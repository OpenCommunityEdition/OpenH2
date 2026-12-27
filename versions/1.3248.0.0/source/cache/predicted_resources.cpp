#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#ifdef TAG_BUILD
#include "architect/h2alang/h2alang.h"
#endif
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cutscene/cinematics.h"
#include "effects/effect_definitions.h"
#include "effects/particle_definitions.h"
#include "effects/particle_model_definitions.h"
#include "effects/particle_system_definitions.h"
#include "geometry/geometry_definitions_new.h"
#include "items/weapon_definitions.h"
#include "main/console.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "rasterizer/rasterizer.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "shaders/shader_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\predicted_resources.cpp"

enum
{
	_predicted_resource_precache_all = 0,
	_predicted_resource_precache_low,
	_predicted_resource_precache_important,

	/* Everything but the instanced geometry. */
	_predicted_resource_precache_no_instances,
	k_number_of_predicted_resource_precache_modes
};

enum
{
	k_prediction_ticks_ahead = 55,
	k_maximum_predicted_cluster_materials = 1024
};

/* ---------- globals */

#ifndef TAG_BUILD

#ifndef TAG_BUILD

/* Nothing calls it: the name is ours. */
#endif

#endif

void c_prediction_stats::add_requrested_geometry_blocks(geometry_block_info *block_info)
{
	bool found = false;

	for (long block_index = 0; block_index < m_num_of_requested_geometry_blocks; block_index++)
	{
		if (m_requested_geometry_blocks[block_index] == block_info)
		{
			found = true;
			break;
		}
	}

	if (!found && m_num_of_requested_geometry_blocks < k_maximum_requested_geometry_blocks)
	{
		m_requested_geometry_blocks[m_num_of_requested_geometry_blocks] = block_info;
		m_num_of_requested_geometry_blocks++;
	}
}
