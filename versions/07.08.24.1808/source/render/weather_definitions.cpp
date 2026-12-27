/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "render/weather_physics.h"
#include "render/weather_system_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\render\\weather_definitions.cpp"

enum
{
	MAX_PARTICLES_LITE = 4096,
	MAX_WIND_PRIMITIVES = 128
};

/* A named constant, not a number: the original fills this field in by code. The name is a guess. */
static unsigned long const k_background_plate_window_states_size = 736;

/* ---------- types */

struct c_wind_primitive
{
	real_vector3d position;
	real radius;
	real strength;
	short type;
	word pad;
};

/* ---------- prototypes */

static bool animated_background_plate_postprocess(long tag_index, c_animated_background_plate *background_plate, bool for_editing);
static void animated_background_plate_delete(tag_block *block, long element_index);
static void particle_system_lite_delete(tag_block *block, long element_index);
static bool weather_system_postprocess(long tag_index, c_weather_system *weather_system, bool for_editing);
static void weather_system_delete(tag_block *block, long element_index);

/* ---------- globals */

TAG_FLAGS(global_weather_background_plate_flags, 3)
{
	"forward motion",
	"auto position planes",
	"auto scale planes"
	"auto update speed"
};

TAG_BLOCK(global_weather_background_plate_block, 3, sizeof(c_animated_background_plate), animated_background_plate_postprocess, NULL, animated_background_plate_delete)
{
	{ _field_tag_reference, "texture 0", &global_bitmap_reference },
	{ _field_tag_reference, "texture 1", &global_bitmap_reference },
	{ _field_tag_reference, "texture 2", &global_bitmap_reference },
	{ _field_real, "plate positions 0" },
	{ _field_real, "plate positions 1" },
	{ _field_real, "plate positions 2" },
	{ _field_real_vector3d, "move speed 0" },
	{ _field_real_vector3d, "move speed 1" },
	{ _field_real_vector3d, "move speed 2" },
	{ _field_real, "texture scale 0" },
	{ _field_real, "texture scale 1" },
	{ _field_real, "texture scale 2" },
	{ _field_real_vector3d, "jitter 0" },
	{ _field_real_vector3d, "jitter 1" },
	{ _field_real_vector3d, "jitter 2" },
	{ _field_real, "plate z near" },
	{ _field_real, "plate z far" },
	{ _field_real, "depth blend z near" },
	{ _field_real, "depth blend z far" },
	{ _field_real, "opacity 0" },
	{ _field_real, "opacity 1" },
	{ _field_real, "opacity 2" },
	{ _field_long_flags, "flags", &global_weather_background_plate_flags },
	{ _field_real_rgb_color, "tint color0" },
	{ _field_real_rgb_color, "tint color1" },
	{ _field_real_rgb_color, "tint color2" },
	{ _field_real, "mass 1" },
	{ _field_real, "mass 2" },
	{ _field_real, "mass 3" },
	FIELD_PAD(k_background_plate_window_states_size),
	FIELD_TERMINATOR
};

TAG_BLOCK(particles_render_data_block, MAX_PARTICLES_LITE, sizeof(c_particle_lite_render), NULL, NULL, NULL)
{
	{ _field_real, "position.x*" },
	{ _field_real, "position.y*" },
	{ _field_real, "position.z*" },
	{ _field_real, "size*" },
	{ _field_rgb_color, "color*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(particles_update_data_block, MAX_PARTICLES_LITE, sizeof(c_particle_lite_data), NULL, NULL, NULL)
{
	{ _field_real, "velocity.x*" },
	{ _field_real, "velocity.y*" },
	{ _field_real, "velocity.z*" },
	FIELD_PAD(12),
	{ _field_real, "mass*" },
	{ _field_real, "creation time stamp*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(particle_system_lite_data_block, 1, sizeof(particle_system_data), NULL, NULL, NULL)
{
	{ _field_block, "particles render data*", &particles_render_data_block },
	{ _field_block, "particles other data*", &particles_update_data_block },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_ENUM(global_particle_system_lite_type_enum, 8)
{
	"generic",
	"snow",
	"rain",
	"rain splash",
	"bugs",
	"sand storm",
	"debris",
	"bubbles"
};

TAG_BLOCK(global_particle_system_lite_block, 1, sizeof(c_particle_system_lite), c_particle_system_lite::postprocess, NULL, particle_system_lite_delete)
{
	{ _field_tag_reference, "sprites", &global_bitmap_reference },
	{ _field_real, "view box width" },
	{ _field_real, "view box height" },
	{ _field_real, "view box depth" },
	{ _field_real, "exclusion radius" },
	{ _field_real, "max velocity" },
	{ _field_real, "min mass" },
	{ _field_real, "max mass" },
	{ _field_real, "min size" },
	{ _field_real, "max size" },
	{ _field_long_integer, "maximum number of particles" },
	{ _field_real_vector3d, "initial velocity" },
	{ _field_real, "bitmap animation speed" },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "particle system data", &particle_system_lite_data_block },
	{ _field_enum, "type", &global_particle_system_lite_type_enum },
	FIELD_PAD(2),
	{ _field_real, "mininum opacity" },
	{ _field_real, "maxinum opacity" },
	{ _field_real, "rain streak scale" },
	{ _field_real, "rain line width" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_ENUM(gloal_wind_primitives_wind_primitive_type_enum, 4)
{
	"vortex",
	"gust",
	"implosion",
	"explosion"
};

TAG_BLOCK_NAMED(gloal_wind_primitives_block, "wind primitives", MAX_WIND_PRIMITIVES, sizeof(c_wind_primitive), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "position" },
	{ _field_real, "radius" },
	{ _field_real, "strength" },
	{ _field_enum, "wind primitive type", &gloal_wind_primitives_wind_primitive_type_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_STRUCT(global_wind_model_struct, 'WNDM', "", sizeof(c_wind_model))
{
	{ _field_real, "wind tiling scale" },
	{ _field_real_vector3d, "wind primary heading/pitch/strength" },
	{ _field_real, "primary rate of change" },
	{ _field_real, "primary min strength" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(12),
	{ _field_real_vector3d, "wind gusting heading/pitch/strength" },
	{ _field_real, "gust diretional rate of change" },
	{ _field_real, "gust strength rate of change" },
	{ _field_real, "gust cone angle" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(12),
	FIELD_PAD(12),
	FIELD_PAD(12),
	FIELD_PAD(12),
	{ _field_real, "turbulance rate of change" },
	{ _field_real_vector3d, "turbulence_scale x, y, z" },
	{ _field_real, "gravity constant" },
	{ _field_block, "wind_pirmitives", &gloal_wind_primitives_block },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS(static, weather_system_block, "weather_system", weather_system_block_fields, 1, sizeof(c_weather_system), 0, weather_system_postprocess, NULL, weather_system_delete, NULL);
TAG_GROUP_DEFINITION(weather_system, WEATHER_SYSTEM_DEFINITION_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, NULL, c_weather_system::postprocess_for_sync, FLAG(5), weather_system_block);
static tag_field weather_system_block_fields[] =
{
	{ _field_block, "particle system", &global_particle_system_lite_block },
	{ _field_block, "background plates", &global_weather_background_plate_block },
	{ _field_struct, "wind model", &global_wind_model_struct },
	{ _field_real, "fade radius" },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool animated_background_plate_postprocess(long tag_index, c_animated_background_plate *background_plate, bool for_editing)
{
	background_plate->reset();

	return true;
}

static void animated_background_plate_delete(tag_block *block, long element_index)
{
	if (block->count > 0)
	{
		c_animated_background_plate *background_plate = TAG_BLOCK_GET_ELEMENT(block, element_index, c_animated_background_plate);

		background_plate->destroy();
	}
}

bool c_particle_system_lite::postprocess(long tag_index, c_particle_system_lite *particle_system, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (!particle_system->get_geometry_block_info().flags.test(_geometry_block_cached_bit))
		{
			tag_block *block = &particle_system->get_cache_data_block();

			tag_block_resize(block, 1);
			particle_system_data *data = TAG_BLOCK_GET_ELEMENT(block, 0, particle_system_data);
			tag_block_resize(&data->particles, particle_system->get_maximum_particle_count());
			tag_block_resize(&data->particle_states, particle_system->get_maximum_particle_count());
			particle_system->initialize();

			success = success && geometry_section_build_block_info(tag_index, block, &particle_system->get_geometry_block_info());
			particle_system->get_geometry_block_info().flags.set(_geometry_block_is_not_section_bit, true);
		}
		else
		{
			success = success && geometry_section_verify_block_info(tag_index, &particle_system->get_cache_data_block(), &particle_system->get_geometry_block_info());
		}
	}

	return success;
}

long c_particle_system_lite::get_maximum_particle_count()
{
	return m_maximum_particle_count;
}

static void particle_system_lite_delete(tag_block *block, long element_index)
{
	if (block->count > 0)
	{
		c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(block, element_index, c_particle_system_lite);

		particle_system->destroy();
	}
}

static bool weather_system_postprocess(long tag_index, c_weather_system *weather_system, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		weather_system->get_wind_model()->postprocess();
	}

	return success;
}

static void weather_system_delete(tag_block *block, long element_index)
{
}

bool c_weather_system::postprocess_for_sync(long tag_index, c_tag_file_cache_writer *cache_interface)
{
	bool success = true;

	if (tag_index != NONE)
	{
		c_weather_system *weather = weather_system_definition_get(tag_index);

		if (match_assert_return(THIS_FILE, 514, weather->get_particle_system_block())->count > 0)
		{
			c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(weather->get_particle_system_block(), 0, c_particle_system_lite);

			c_particle_system_lite::postprocess(tag_index, particle_system, false);
			success &= geometry_section_prepare_for_cache(tag_index, particle_system, sizeof(*particle_system), &particle_system->get_cache_data_block(), &particle_system->get_geometry_block_info(), 5, cache_interface);
		}
	}

	return success;
}
