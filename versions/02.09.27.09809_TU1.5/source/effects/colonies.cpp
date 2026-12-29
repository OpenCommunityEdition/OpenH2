/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "effects/colonies.h"
#include "effects/colony_definitions.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "rasterizer/rasterizer_widgets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_visibility_collection.h"
#include "scenario/scenario.h"
#include "units/bipeds.h"
#include "units/units.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\effects\\colonies.cpp"

enum
{
	k_maximum_colonies_per_map = 64,
	k_maximum_spores_per_map = 4096,
	k_maximum_cells_per_map = 1024,
	k_maximum_colonized_objects_per_map = 64,
	k_maximum_floaters_per_map = 256,
	k_maximum_cell_buckets_per_map = 128,
	k_maximum_spores_per_colony = 1024,
	k_maximum_fruiting_bodies_per_colony = 2
};

enum
{
	_spore_anchored_bit = 0,
	_spore_biomass_bit,
	_spore_in_cell_bit = 3,
	_spore_dead_bit
};

enum
{
	_fruiting_body_type_none = 0,
	_fruiting_body_type_spore_pod
};

/* What a colony can spend its growth on. */
enum
{
	_colony_priority_spread = 0,
	_colony_priority_contract,
	_colony_priority_reclaim,
	_colony_priority_fruit,
	k_colony_priority_count
};

enum e_growth_action
{
	_growth_action_none = 0,
	_growth_action_grow,
	_growth_action_die,
	_growth_action_reclaim,
	_growth_action_contribute_fruit
};

enum
{
	_floater_ignore_gravity_bit = 0,
	_floater_spore_pod_bit,
	_floater_delete_on_collision_bit,
	_floater_short_lived_bit
};

enum
{
	_collision_test_for_colonies_flags = _collision_test_for_projectiles_flags,
	_collision_test_for_colony_floater_slide_flags =
		_collision_test_for_projectiles_flags |
		FLAG(_collision_test_allow_early_out_bit),
	_collision_test_for_colony_spore_offset_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_scenery_bit)
};

/* ---------- types */

struct fruiting_body
{
	short type;
	real_point3d position;
	real radius;
	long size;
	real maximum_resources;
	real resources;
	real last_contribution_time;
};

struct colony_datum : s_datum_header
{
	long definition_index;
	location location;
	real_point3d origin;
	real radius;
	bool has_growth_target;
	real_point3d growth_target;
	real time;
	real growth_amount;
	real vigor;
	real total_biomass;
	real biomass;
	real last_biomass_time;
	long unit_count;
	long available_unit_count;
	long spore_count;
	long biomass_spore_count;
	long dead_spore_count;
	long first_spore_index;
	fruiting_body fruiting_bodies[k_maximum_fruiting_bodies_per_colony];
	real priorities[k_colony_priority_count];
};

struct spore_datum : s_datum_header
{
	word flags;
	real_point3d position;
	char quantized_radius;
	byte unknown11;
	union
	{
		char quantized_normal[3];
		char midair_chain_count;
	};
	real birth_time;
	real death_time;
	long colonized_object_index;
	long colony_prev_spore_index;
	long colony_next_spore_index;
	long cell_prev_spore_index;
	long cell_next_spore_index;
};

struct cell_datum : s_datum_header
{
	short spore_count;
	long first_spore_index;
	long coordinates[3];
	long next_cell_index;
};

struct colonized_object_datum : s_datum_header
{
	long object_index;
	long colony_index;
	short spore_count;
	short biomass_spore_count;
	long unit_count;
	real consumed_amount;
};

struct floater_datum : s_datum_header
{
	word flags;
	long definition_index;
	real_point3d position;
	real_vector3d velocity;
	real radius;
	real lifetime;
};

struct s_colony_globals
{
	long cell_buckets[k_maximum_cell_buckets_per_map];
	s_data_array *colonies;
	s_data_array *spores;
	s_data_array *cells;
	s_data_array *colonized_objects;
	s_data_array *floaters;
};

struct spore_growth_info
{
	long spore_index;
	word spore_flags;
	real_point3d position;
	real age;
	real dead_age;
	long cell_coordinates[3];
	long cell_index;
	real growth_desire[k_colony_priority_count];
	real colony_weighted_desire_total;
};

struct growth_action
{
	long type;
	long spore_index;
	union
	{
		long new_spore_flags;
		long fruiting_body_index;
	};
	real_point3d position;
	real_vector3d anchor_normal;
	long anchor_object_index;
	long midair_chain_count;
};

struct growth_candidate
{
	long spore_num;
	long colony_priority_index;
	real weighted_desire;
};

typedef char t_colony_globals_layout[
	sizeof(s_colony_globals) == 0x214 &&
	offsetof(s_colony_globals, colonies) == 0x200 ? 1 : -1];
typedef char t_colony_datum_layout[sizeof(colony_datum) == 0xB8 ? 1 : -1];
typedef char t_spore_datum_layout[
	sizeof(spore_datum) == 0x34 &&
	offsetof(spore_datum, quantized_radius) == 0x10 &&
	offsetof(spore_datum, quantized_normal) == 0x12 ? 1 : -1];

/* ---------- prototypes */

static void colony_render(long colony_index);
static void colony_render_immediate(long object_index, long widget_index);
static real linear_ramp_pinned(real x, real x0, real y0, real x1, real y1);
static real linear_ramp(real x, real x0, real y0, real x1, real y1);
static void colony_update(long colony_index, real delta_time);
static void colony_select_strategy(long colony_index);
static bool colony_build_fruiting_body_spore_pod(long colony_index);
static bool colony_find_closest_fruiting_body(long colony_index, bool ignore_recently_contributed, real_point3d const *search_point, long *closest_fruiting_body_index, real_point3d *closest_point, real *closest_distance_squared);
static long colony_find(long definition_index, real_point3d const *search_center, real search_radius);
static bool colony_find_growth_target(long colony_index, real_point3d const *colony_center, real colony_radius, real maximum_distance, real_point3d *growth_target_point);
static void colony_grow(long colony_index);
static void colony_growth_consider_candidate(long colony_index, real const *colony_priorities, long priority_index, spore_growth_info const *spore_info, growth_action *action, real *action_score);
static void colony_generate_priorities(long colony_index, long spore_count, spore_growth_info const *spore_info, real *colony_priorities);
static void colony_take_growth_action(long colony_index, growth_action const *action);
static void spore_delete(long colony_index, long spore_index);
static long spore_grow(long colony_index, long spore_flags, real_point3d const *spore_position, real_vector3d const *spore_anchor_normal, long spore_anchor_object_index, long spore_midair_chain_count);
static void colony_merge(long colony_index, long merge_colony_index);
static long spore_new(long colony_index);
static void spore_die(long colony_index, long spore_index);
static void spore_reclaim(long colony_index, long spore_index);
static void spore_contribute_fruit(long colony_index, long spore_index, long fruiting_body_index);
static void spore_build_growth_info(long colony_index, long spore_index, spore_growth_info *spore_info);
static void spore_generate_growth_desires(long colony_index, long spore_index, spore_growth_info *spore_info);
static real spore_generate_growth_action(long colony_index, long spore_index, spore_growth_info const *spore_info, long priority_index, growth_action *spore_action);
static real spore_growth_handle_packing(real_point3d const *growth_position, bool biomass, bool anchored, long ignore_spore_index);
static void spore_compress_normal(real_vector3d const *normal, char *quantized_normal);
static void spore_reconstruct_normal(char const *quantized_normal, real_vector3d *normal);
static long cell_find(long const *cell_coordinates);
static unsigned long cell_hash(long const *cell_coordinates);
static void cell_get_coordinates(real_point3d const *position, long *cell_coordinates, real *intra_cell_coordinates);
static void cell_get_bounds(long const *cell_coordinates, real_rectangle3d *bounds);
static bool cell_add_spore(long spore_index, long const *cell_coordinates);
static long cell_new(long const *cell_coordinates);
static void cell_remove_spore(long spore_index, long const *cell_coordinates);
static void cells_delete_unused(void);
static void cell_delete(long cell_index);
static long colonized_object_new(long object_index, long colony_index);
static long colonized_object_find(long object_index);
static void colonized_objects_update(real delta_time);
static void colonized_object_delete(long colonized_object_index);
static long floater_new(long definition_index, word flags, real_point3d const *position, real_vector3d const *velocity);
static void floaters_update(real delta_time);
static void floater_delete(long floater_index);
static void floater_render(long floater_index);
static void floater_render_immediate(long object_index, long widget_index);
static bool colony_render_begin(long definition_index);
static void colony_render_ball(unsigned long *seed, real_point3d const *position, real_vector3d const *normal, real_vector3d const *size, real alpha);
static void colony_render_end(void);

/* ---------- globals */

static real const k_cell_size = 0.25f;
static real const k_spore_radius_quantum = 0.01f;
static real const k_spore_normal_quantum = 1.0f / 127.0f;
static real const k_degrees_to_radians = _pi / 180.0f;

real colonies_time_scale = 1.0f;
long debug_colonies_spore_desires = NONE;

static s_colony_globals *colony_globals = NULL;

bool debug_colonies_spore_pods = false;
bool debug_colonies_change = false;
bool debug_colonies_spread = false;
bool debug_colonies_spores = false;
bool debug_colonies_cells = false;
bool debug_colonies = false;
bool colonies_enable = false;

/* ---------- code */

void colonies_initialize(void)
{
	colony_globals = (s_colony_globals *)debug_malloc(sizeof(s_colony_globals), 0, THIS_FILE, 423, "colony globals", NULL, NULL);
	if (colony_globals)
	{
		colony_globals->colonies = data_new("colony", k_maximum_colonies_per_map, sizeof(colony_datum), 0, THIS_FILE, 426, g_normal_allocation);
		colony_globals->spores = data_new("colony spores", k_maximum_spores_per_map, sizeof(spore_datum), 0, THIS_FILE, 427, g_normal_allocation);
		colony_globals->cells = data_new("colony cells", k_maximum_cells_per_map, sizeof(cell_datum), 0, THIS_FILE, 428, g_normal_allocation);
		colony_globals->colonized_objects = data_new("colony objects", k_maximum_colonized_objects_per_map, sizeof(colonized_object_datum), 0, THIS_FILE, 429, g_normal_allocation);
		colony_globals->floaters = data_new("colony floaters", k_maximum_floaters_per_map, sizeof(floater_datum), 0, THIS_FILE, 430, g_normal_allocation);
	}

	if (colony_globals &&
		colony_globals->colonies &&
		colony_globals->spores &&
		colony_globals->cells &&
		colony_globals->colonized_objects &&
		colony_globals->floaters)
	{
	}
	else
	{
		match_vassert(THIS_FILE, 444, false, "### ERROR couldn't allocate colony globals");
	}
}

void colonies_dispose(void)
{
	if (colony_globals)
	{
		if (colony_globals->colonies)
		{
			data_dispose(colony_globals->colonies, THIS_FILE, 457);
			colony_globals->colonies = NULL;
		}
		if (colony_globals->spores)
		{
			data_dispose(colony_globals->spores, THIS_FILE, 462);
			colony_globals->spores = NULL;
		}
		if (colony_globals->cells)
		{
			data_dispose(colony_globals->cells, THIS_FILE, 467);
			colony_globals->cells = NULL;
		}
		if (colony_globals->colonized_objects)
		{
			data_dispose(colony_globals->colonized_objects, THIS_FILE, 472);
			colony_globals->colonized_objects = NULL;
		}
		if (colony_globals->floaters)
		{
			data_dispose(colony_globals->floaters, THIS_FILE, 477);
			colony_globals->floaters = NULL;
		}

		debug_free(colony_globals, THIS_FILE, 481);
		colony_globals = NULL;
	}
}

void colonies_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 491, colony_globals);

	data_make_valid(colony_globals->colonies);
	data_make_valid(colony_globals->spores);
	data_make_valid(colony_globals->cells);
	data_make_valid(colony_globals->colonized_objects);
	data_make_valid(colony_globals->floaters);

	csmemset(colony_globals->cell_buckets, NONE, sizeof(colony_globals->cell_buckets));
}

void colonies_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 508, colony_globals);

	data_make_invalid(colony_globals->colonies);
	data_make_invalid(colony_globals->spores);
	data_make_invalid(colony_globals->cells);
	data_make_invalid(colony_globals->colonized_objects);
	data_make_invalid(colony_globals->floaters);
}

void colonies_initialize_for_new_structure_bsp(void)
{
}

void colonies_dispose_from_old_structure_bsp(void)
{
}

void colonies_update(real delta_time)
{
	static profile_section profile_section_colonies_update = { "colonies_update", NONE, true };

	profile_enter(profile_section_colonies_update);

	if (colonies_enable)
	{
		long const substep_count = 2;
		real update_delta_time = delta_time / substep_count;
		long substep_index;

		for (substep_index = 0; substep_index < substep_count; substep_index++)
		{
			c_data_iterator<colony_datum> iterator;
			long best_colony_index = NONE;
			real maximum_growth_amount = 1.0f;

			iterator.begin(colony_globals->colonies);
			while (iterator.next())
			{
				long colony_index = iterator.get_index();
				colony_datum *colony = iterator.get_datum();

				colony_update(colony_index, update_delta_time);
				if (colony->growth_amount > maximum_growth_amount)
				{
					best_colony_index = colony_index;
					maximum_growth_amount = colony->growth_amount;
				}
			}

			if (best_colony_index != NONE)
			{
				colony_grow(best_colony_index);
			}
		}

		floaters_update(delta_time);
		colonized_objects_update(delta_time);
		cells_delete_unused();
	}

	profile_exit(profile_section_colonies_update);
}

void colonies_render(long window_index)
{
	static profile_section profile_section_render_colonies = { "render_colonies", NONE, true };

	match_assert(THIS_FILE, 591, colony_globals);

	profile_enter(profile_section_render_colonies);

	if (colonies_enable && render_colonies_enabled)
	{
		{
			c_data_iterator<colony_datum> iterator;

			iterator.begin(colony_globals->colonies);
			while (iterator.next())
			{
				colony_datum *colony = iterator.get_datum();

				if (render_visibility_location_visible_in_frame(&colony->location))
				{
					colony_render(iterator.get_index());
				}
			}
		}

		{
			c_data_iterator<floater_datum> iterator;

			iterator.begin(colony_globals->floaters);
			while (iterator.next())
			{
				floater_render(iterator.get_index());
			}
		}

		if (debug_colonies_cells)
		{
			c_data_iterator<cell_datum> iterator;

			iterator.begin(colony_globals->cells);
			while (iterator.next())
			{
				cell_datum *cell = iterator.get_datum();
				real_rectangle3d cell_bounds;
				real_argb_color color;

				cell_get_bounds(cell->coordinates, &cell_bounds);
				render_debug_box_outline(false, &cell_bounds, render_debug_unique_color(cell->spore_count, &color));
			}
		}
	}

	profile_exit(profile_section_render_colonies);
}

long colony_new(long definition_index, real_point3d const *origin, real scale)
{
	long colony_index = NONE;

	if (colonies_enable)
	{
		location colony_location;

		match_assert(THIS_FILE, 660, origin);
		match_assert(THIS_FILE, 661, colony_globals);

		scenario_location_from_point(&colony_location, origin);
		if (definition_index != NONE && colony_location.leaf_index != NONE)
		{
			real search_radius = 0.2f;

			colony_index = colony_find(definition_index, origin, search_radius);
			if (colony_index == NONE)
			{
				colony_index = datum_new(colony_globals->colonies);
				if (colony_index != NONE)
				{
					colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

					colony->definition_index = definition_index;
					colony->location = colony_location;
					colony->origin = *origin;
					colony->first_spore_index = NONE;
				}
			}
		}

		if (colony_index != NONE)
		{
			colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

			if (scale == 0.0f)
			{
				scale = 1.0f;
			}

			real base_growth_rate = 2.0f;
			real initial_resources = scale * 20.0f;

			colony->vigor = MAX(colony->vigor, base_growth_rate);
			colony->total_biomass += initial_resources;
			colony->biomass += initial_resources;
			colony->last_biomass_time = colony->time;
			colony->unit_count++;
			colony->available_unit_count++;

			spore_grow(colony_index, 0, &colony->origin, NULL, NONE, 1);
		}
	}

	return colony_index;
}

void colony_delete(long colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

	while (colony->first_spore_index != NONE)
	{
		spore_delete(colony_index, colony->first_spore_index);
	}
	match_assert(THIS_FILE, 726, colony->spore_count==0);

	datum_delete(colony_globals->colonies, colony_index);
}

static void colony_render(long colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

	if (debug_colonies)
	{
		real_argb_color colony_color;
		char buffer[256];
		real_point3d text_position;

		render_debug_unique_color(colony_index, &colony_color);
		render_debug_sphere(false, &colony->origin, colony->radius, &colony_color);
		csnzprintf(buffer, sizeof(buffer), "colony %d units %d/%d age %.2f growth %.2f|nbiomass %.1f/%.1f vigor %.2f|nspread %.2f contract %.2f fruit %.2f",
			DATUM_INDEX_TO_ABSOLUTE_INDEX(colony_index),
			colony->unit_count,
			colony->available_unit_count,
			colony->time,
			colony->growth_amount,
			colony->total_biomass,
			colony->biomass,
			colony->vigor,
			colony->priorities[_colony_priority_spread],
			colony->priorities[_colony_priority_contract],
			colony->priorities[_colony_priority_reclaim],
			colony->priorities[_colony_priority_fruit]);
		point_from_line3d(&colony->origin, global_up3d, (colony->radius), &text_position);
		render_debug_string_at_point(&text_position, buffer, &colony_color);

		if (colony->has_growth_target)
		{
			render_debug_line(false, &colony->origin, &colony->growth_target, global_real_argb_yellow);
		}

		for (long fruiting_body_index = 0; fruiting_body_index < k_maximum_fruiting_bodies_per_colony; fruiting_body_index++)
		{
			fruiting_body *body = &colony->fruiting_bodies[fruiting_body_index];

			if (body->type != _fruiting_body_type_none)
			{
				real target_volume = body->size * 0.01f;
				real current_volume = target_volume * body->resources / body->maximum_resources;

				render_debug_point(false, &body->position, 2.0f * powf(target_volume, 1.0f / 3.0f), global_real_argb_pink);
				render_debug_sphere(false, &body->position, powf(current_volume, 1.0f / 3.0f), global_real_argb_pink);
			}
		}
	}

	rasterizer_widget_submit(NONE, colony_index, &colony->origin, colony_render_immediate, "colony");
}

static void colony_render_immediate(long object_index, long widget_index)
{
	long colony_index = widget_index;
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

	if (colony_render_begin(colony->definition_index))
	{
		long spore_index = colony->first_spore_index;

		while (spore_index != NONE)
		{
			spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
			real radius = spore->quantized_radius * k_spore_radius_quantum;
			unsigned long spore_random_seed = spore_index;
			real spore_time = DATUM_INDEX_TO_ABSOLUTE_INDEX(spore_index) + colony->time / colonies_time_scale;
			real size_scale;
			real opacity;
			real spore_alpha;
			real_vector3d spore_size;
			real_vector3d spore_orientation;

			if (debug_colonies_spores || debug_colonies_change && colony->time - spore->birth_time < 5.0f)
			{
				render_debug_sphere(false, &spore->position, radius, TEST_BIT(spore->flags, _spore_biomass_bit) ? global_real_argb_red : global_real_argb_white);
			}
			else if (debug_colonies_change && TEST_BIT(spore->flags, _spore_dead_bit))
			{
				render_debug_sphere(false, &spore->position, radius, global_real_argb_green);
			}

			if (debug_colonies_spore_desires >= 0 && debug_colonies_spore_desires < k_colony_priority_count)
			{
				spore_growth_info spore_info;
				char textbuf[256];

				spore_build_growth_info(colony_index, spore_index, &spore_info);
				render_debug_string_at_point(&spore->position, csnzprintf(textbuf, sizeof(textbuf), "%.2f", spore_info.growth_desire[debug_colonies_spore_desires]), global_real_argb_white);
			}

			{
				real fade_in = (colony->time - spore->birth_time) / 0.4f;
				real growth_fraction = (colony->time - spore->birth_time) / 4.0f;

				fade_in = 1.0f - SQR(1.0f - CEILING(fade_in, 1.0f));
				growth_fraction = 1.0f - SQR(1.0f - CEILING(growth_fraction, 1.0f));

				size_scale = MAX(0.4f * fade_in, growth_fraction);
				opacity = fade_in * fade_in;
			}

			if (TEST_BIT(spore->flags, _spore_dead_bit))
			{
				real fade_out = (colony->time - spore->death_time) / 1.5f;

				size_scale *= FLOOR(1.0f - fade_out, 0.0f);
			}

			if (TEST_BIT(spore->flags, _spore_biomass_bit))
			{
				spore_alpha = (0.15f * periodic_function_evaluate(_periodic_function_jitter, spore_time / 4.0f) + 0.45f) * opacity;
				spore_size.i = radius * size_scale * (0.4f * periodic_function_evaluate(_periodic_function_jitter, (spore_time + 1.0f) / 10.0f) + 0.6f);
				spore_size.j = radius * size_scale * (0.4f * periodic_function_evaluate(_periodic_function_jitter, (spore_time + 2.0f) / 10.0f) + 0.6f);
				spore_size.k = radius * size_scale * (0.5f * periodic_function_evaluate(_periodic_function_jitter, (spore_time + 3.0f) / 10.0f) + 0.5f);
			}
			else
			{
				spore_alpha = (0.1f * periodic_function_evaluate(_periodic_function_jitter, spore_time / 8.0f) + 0.35f) * opacity;
				spore_size.i = radius * size_scale * (0.1f * periodic_function_evaluate(_periodic_function_jitter, (spore_time + 1.0f) / 20.0f) + 0.9f);
				spore_size.j = radius * size_scale * (0.1f * periodic_function_evaluate(_periodic_function_jitter, (spore_time + 2.0f) / 20.0f) + 0.9f);
				spore_size.k = radius * size_scale * (0.2f * periodic_function_evaluate(_periodic_function_jitter, (spore_time + 3.0f) / 20.0f) + 0.8f);
			}

			if (TEST_BIT(spore->flags, _spore_anchored_bit))
			{
				spore_reconstruct_normal(spore->quantized_normal, &spore_orientation);
				normalize3d(&spore_orientation);
			}

			colony_render_ball(&spore_random_seed, &spore->position, TEST_BIT(spore->flags, _spore_anchored_bit) ? &spore_orientation : NULL, &spore_size, spore_alpha);

			spore_index = spore->colony_next_spore_index;
		}

		for (long fruiting_body_index = 0; fruiting_body_index < k_maximum_fruiting_bodies_per_colony; fruiting_body_index++)
		{
			fruiting_body *body = &colony->fruiting_bodies[fruiting_body_index];

			if (body->type != _fruiting_body_type_none && body->resources > 0.0f)
			{
				unsigned long fruit_random_seed = colony_index + fruiting_body_index;
				real_vector3d ball_size;
				real spore_alpha;

				ball_size.i = ball_size.j = ball_size.k = 0.06f;
				spore_alpha = linear_ramp_pinned(body->resources / body->maximum_resources, 0.0f, 0.0f, 0.2f, 1.0f);

				for (long ball_index = 0; ball_index < 30 * body->size; ball_index++)
				{
					real ball_time = (fruiting_body_index + colony->time + ball_index) / 8.0f;
					real_vector3d ball_offset;
					real_point3d ball_point;
					real distance;

					_random_direction3d(&fruit_random_seed, NULL, THIS_FILE, 922, &ball_offset);
					distance = (0.2f * periodic_function_evaluate(_periodic_function_jitter, ball_time) + 0.7f) * body->radius;
					point_from_line3d(&body->position, &ball_offset, distance, &ball_point);
					colony_render_ball(&fruit_random_seed, &ball_point, NULL, &ball_size, spore_alpha);
				}
			}
		}
	}

	colony_render_end();
}

static real linear_ramp_pinned(real x, real x0, real y0, real x1, real y1)
{
	real y = linear_ramp(x, x0, y0, x1, y1);

	if (y1 > y0)
	{
		return PIN(y, y0, y1);
	}
	else
	{
		return PIN(y, y1, y0);
	}
}

static real linear_ramp(real x, real x0, real y0, real x1, real y1)
{
	match_assert(THIS_FILE, 393, x1>x0);

	real t = (x - x0) / (x1 - x0);

	return (y1 - y0) * t + y0;
}

static bool colony_render_begin(long definition_index)
{
	colony_definition *definition = colony_definition_get(definition_index);

	rasterizer_widget_begin(_rasterizer_widget_type_world_space, _rasterizer_widget_blend_mode_alpha_test_two_textures,
		FLAG(_rasterizer_widget_two_sided_bit) |
		FLAG(_rasterizer_widget_zbuffer_bit) |
		FLAG(_rasterizer_widget_zbuffer_write_bit) |
		FLAG(_rasterizer_widget_alpha_scale_by_four_bit));

	bool textures_missing =
		rasterizer_widget_set_texture(0, definition->base_map.index, 0, 0) ||
		rasterizer_widget_set_texture(1, definition->detail_map.index, 0, 0);

	rasterizer_widget_set_sample_alpha(_rasterizer_widget_sample_alpha_to_coverage);

	return !textures_missing;
}

static void colony_render_ball(unsigned long *seed, real_point3d const *position, real_vector3d const *normal, real_vector3d const *size, real alpha)
{
	real_vector3d spore_axes[3];
	real_vector3d camera_vector;
	real_vector2d texture_coords[4];
	long sprite_index;
	real_point3d world_points[4];
	struct
	{
		real_vector2d minimum;
		real_vector2d maximum;
	} corners;
	long dimension_index;

	if (normal)
	{
		real_vector3d forward;

		_random_vector_in_cone3d(seed, NULL, THIS_FILE, 987, normal, 0.0f, 5.0f * k_degrees_to_radians, &spore_axes[_z]);
		_random_direction3d(seed, NULL, THIS_FILE, 990, &forward);
		cross_product3d(&spore_axes[_z], &forward, &spore_axes[_y]);
		if (normalize3d(&spore_axes[_y]) == 0.0f)
		{
			cross_product3d(&spore_axes[_z], global_up3d, &spore_axes[_y]);
			if (normalize3d(&spore_axes[_y]) == 0.0f)
			{
				spore_axes[_y] = *global_up3d;
			}
		}
		cross_product3d(&spore_axes[_y], &spore_axes[_z], &spore_axes[_x]);
	}
	else
	{
		_random_orientation(seed, NULL, THIS_FILE, 1007, &spore_axes[_x], &spore_axes[_z]);
		cross_product3d(&spore_axes[_z], &spore_axes[_x], &spore_axes[_y]);
	}
	match_assert_valid_real_vector3d_axes3(THIS_FILE, 1010, &spore_axes[_x], &spore_axes[_y], &spore_axes[_z]);

	vector_from_points3d(position, &render.camera.position, &camera_vector);
	normalize3d(&camera_vector);

	sprite_index = _random_range(seed, NULL, THIS_FILE, 1017, 0, 16);
	corners.minimum.i = (sprite_index % 4) * 0.25f;
	corners.minimum.j = (sprite_index / 4) * 0.25f;
	corners.maximum.i = corners.minimum.i + 0.25f;
	corners.maximum.j = corners.minimum.j + 0.25f;

	real_vector2d secondary_texture_coords[4] =
	{
		{ 0.0f, 0.0f },
		{ 3.0f, 0.0f },
		{ 3.0f, 3.0f },
		{ 0.0f, 3.0f }
	};

	for (dimension_index = 0; dimension_index < 3; dimension_index++)
	{
		long right_axis_index = (dimension_index + 1) % 3;
		long up_axis_index = (dimension_index + 2) % 3;
		real view_dot;
		real_argb_color spore_color;

		point_from_line3d(position, &spore_axes[right_axis_index], -size->n[right_axis_index], &world_points[0]);
		point_from_line3d(position, &spore_axes[right_axis_index], (size->n[right_axis_index]), &world_points[1]);
		point_from_line3d(position, &spore_axes[right_axis_index], (size->n[right_axis_index]), &world_points[2]);
		point_from_line3d(position, &spore_axes[right_axis_index], -size->n[right_axis_index], &world_points[3]);
		point_from_line3d(&world_points[0], &spore_axes[up_axis_index], -size->n[right_axis_index], &world_points[0]);
		point_from_line3d(&world_points[1], &spore_axes[up_axis_index], -size->n[right_axis_index], &world_points[1]);
		point_from_line3d(&world_points[2], &spore_axes[up_axis_index], (size->n[right_axis_index]), &world_points[2]);
		point_from_line3d(&world_points[3], &spore_axes[up_axis_index], (size->n[right_axis_index]), &world_points[3]);

		texture_coords[0].i = corners.minimum.i;
		texture_coords[0].j = corners.minimum.j;
		texture_coords[1].i = corners.maximum.i;
		texture_coords[1].j = corners.minimum.j;
		texture_coords[2].i = corners.maximum.i;
		texture_coords[2].j = corners.maximum.j;
		texture_coords[3].i = corners.minimum.i;
		texture_coords[3].j = corners.maximum.j;

		view_dot = fabs((dot_product3d(&spore_axes[dimension_index], &camera_vector)));
		spore_color.rgb = *global_real_rgb_white;
		spore_color.alpha = linear_ramp_pinned(view_dot, 0.25f, 0.0f, 0.7f, 1.0f) * alpha;

		rasterizer_widget_set_color(&spore_color);
		rasterizer_widget_draw_quad(world_points, texture_coords, secondary_texture_coords, NULL);
	}
}

static void colony_render_end(void)
{
	rasterizer_widget_end();
}

static void colony_update(long colony_index, real delta_time)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	real strategy_period = 3.0f;
	real spore_growth_period = 0.05f;
	real previous_time = colony->time;
	real target_growth_rate;
	real previous_fraction;
	real fruiting_body_distance_squared;

	delta_time *= colonies_time_scale;
	colony->growth_amount += FLOOR(colony->vigor, 0.4f) * delta_time / spore_growth_period;
	colony->time += delta_time;

	previous_fraction = power(0.7f, delta_time);
	if (colony->biomass < 10.0f)
	{
		target_growth_rate = linear_ramp(colony->biomass, 0.0f, 0.0f, 10.0f, 0.25f);
	}
	else
	{
		target_growth_rate = linear_ramp(colony->biomass, 10.0f, 0.25f, 20.0f, 1.0f);
	}

	if (colony->unit_count <= 0)
	{
		target_growth_rate = MAX(target_growth_rate, 2.0f);
	}
	else if (colony_find_closest_fruiting_body(colony_index, false, &colony->origin, NULL, NULL, &fruiting_body_distance_squared))
	{
		target_growth_rate = MAX(target_growth_rate, 2.0f);
	}
	else
	{
		target_growth_rate += linear_ramp_pinned(colony->time - colony->last_biomass_time, 0.0f, 2.0f, 3.0f, 0.0f);
	}

	colony->vigor = (1.0f - previous_fraction) * target_growth_rate + colony->vigor * previous_fraction;
	colony->vigor = PIN(colony->vigor, 0.0f, 4.0f);

	{
		long previous_strategy_index = real_to_long_chop(previous_time / strategy_period);
		long strategy_index = real_to_long_chop(colony->time / strategy_period);

		if (strategy_index > previous_strategy_index)
		{
			colony_select_strategy(colony_index);
		}
	}

	for (long fruiting_body_index = 0; fruiting_body_index < k_maximum_fruiting_bodies_per_colony; fruiting_body_index++)
	{
		fruiting_body *body = &colony->fruiting_bodies[fruiting_body_index];

		if (body->type != _fruiting_body_type_none)
		{
			if (body->maximum_resources > body->resources)
			{
				real radius_growth_speed = 0.2f;
				real full_volume = body->size * 0.002f;
				real current_volume = full_volume * body->resources / body->maximum_resources;
				real maximum_radius = powf(current_volume, 1.0f / 3.0f);

				body->radius = MIN(radius_growth_speed * delta_time + body->radius, maximum_radius);
			}
			else
			{
				switch (body->type)
				{
				case _fruiting_body_type_spore_pod:
				{
					long floater_index;
					word pod_floater_flags =
						FLAG(_floater_ignore_gravity_bit) |
						FLAG(_floater_spore_pod_bit) |
						FLAG(_floater_delete_on_collision_bit);
					word loose_floater_flags = 0;

					for (floater_index = 0; floater_index < body->size; floater_index++)
					{
						real_vector3d floater_velocity;

						_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 1176, &floater_velocity);
						scale_vector3d(&floater_velocity, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1177, 0.7f, 1.0f), &floater_velocity);
						floater_new(colony->definition_index, pod_floater_flags, &body->position, &floater_velocity);
					}

					for (floater_index = 0; floater_index < 25 * body->size; floater_index++)
					{
						real_vector3d floater_velocity;

						_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 1187, &floater_velocity);
						scale_vector3d(&floater_velocity, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1188, 1.2f, 1.6f), &floater_velocity);
						floater_new(colony->definition_index, loose_floater_flags, &body->position, &floater_velocity);
					}

					{
						real explosion_radius_squared = SQR(body->size * 0.2f);
						long spore_index = colony->first_spore_index;

						while (spore_index != NONE)
						{
							spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
							long next_spore_index = spore->colony_next_spore_index;
							real_vector3d spore_vector;

							vector_from_points3d(&body->position, &spore->position, &spore_vector);
							if (magnitude_squared3d(&spore_vector) < explosion_radius_squared)
							{
								normalize3d(&spore_vector);
								scale_vector3d(&spore_vector, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1208, 0.3f, 0.5f), &spore_vector);
								floater_new(colony->definition_index, loose_floater_flags, &spore->position, &spore_vector);
								spore_reclaim(colony_index, spore_index);
							}

							spore_index = next_spore_index;
						}
					}
					break;
				}
				default:
					match_unreachable(THIS_FILE, 1222);
				}

				body->type = _fruiting_body_type_none;
				colony->total_biomass -= body->resources;
				colony->unit_count -= body->size;
			}
		}
	}

	if (colony->spore_count == 0)
	{
		colony_delete(colony_index);
	}
}

static void colony_select_strategy(long colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	bool has_colonized_objects = false;
	c_data_iterator<colonized_object_datum> iterator;

	iterator.begin(colony_globals->colonized_objects);
	while (iterator.next() && colony->available_unit_count > 0)
	{
		colonized_object_datum *colonized_object = iterator.get_datum();

		if (colonized_object->colony_index == colony_index)
		{
			has_colonized_objects = true;
			if (colonized_object->unit_count < 3 && colony->available_unit_count > 0)
			{
				colonized_object->unit_count++;
				colony->available_unit_count--;
			}
		}
	}

	if (colony->available_unit_count > 0)
	{
		colony->has_growth_target = colony_find_growth_target(colony_index, &colony->origin, colony->radius, 1.5f, &colony->growth_target);
	}

	if (colony->available_unit_count > 0 && !has_colonized_objects && !colony->has_growth_target)
	{
		colony_build_fruiting_body_spore_pod(colony_index);
	}
}

static bool colony_build_fruiting_body_spore_pod(long colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	long fruiting_body_index = NONE;
	real best_score = 0.0f;
	bool result = false;
	long fruiting_body_size;
	real_point3d best_fruiting_body_point;

	for (long test_index = 0; test_index < k_maximum_fruiting_bodies_per_colony; test_index++)
	{
		if (colony->fruiting_bodies[test_index].type == _fruiting_body_type_none)
		{
			fruiting_body_index = test_index;
			break;
		}
	}

	if (fruiting_body_index != NONE)
	{
		long const maximum_attempts = 5;
		long attempt_index;
		real height;
		real clearance;

		fruiting_body_size = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1328, 2, 5);
		fruiting_body_size = MIN(fruiting_body_size, colony->available_unit_count);
		match_assert(THIS_FILE, 1330, fruiting_body_size>0);

		height = fruiting_body_size * 0.15f + 0.4f;
		clearance = fruiting_body_size * 0.25f + 1.0f;
		height *= linear_ramp_pinned(colony->total_biomass, 0.0f, 0.5f, 300.0f, 1.0f);

		for (attempt_index = 0; attempt_index < maximum_attempts; attempt_index++)
		{
			real_point3d fruiting_body_point;
			bool position_valid = false;
			long random_spore_number = real_to_long_chop(_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1346) * colony->spore_count);
			long spore_number = 0;
			long spore_index = colony->first_spore_index;

			while (spore_index != NONE)
			{
				spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

				if (spore_number >= random_spore_number && TEST_BIT(spore->flags, _spore_anchored_bit))
				{
					break;
				}

				spore_index = spore->colony_next_spore_index;
				spore_number++;
			}

			if (spore_index != NONE)
			{
				long const maximum_stalk_attempts = 15;
				spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
				real best_t = 0.0f;
				real_vector3d spore_normal;
				long stalk_index;

				match_assert(THIS_FILE, 1372, TEST_BIT(spore->flags, _spore_anchored_bit));
				spore_reconstruct_normal(spore->quantized_normal, &spore_normal);
				normalize3d(&spore_normal);

				for (stalk_index = 0; stalk_index < maximum_stalk_attempts; stalk_index++)
				{
					collision_result collision;
					real_vector3d random_vector;
					real_vector3d test_vector;

					_random_vector_in_cone3d(get_local_random_seed_address(), NULL, THIS_FILE, 1384, &spore_normal, 0.0f, 30.0f * k_degrees_to_radians, &random_vector);
					scale_vector3d(&random_vector, height + clearance, &test_vector);
					if (collision_test_vector(_collision_test_for_projectiles_flags, &spore->position, &test_vector, NONE, NONE, &collision))
					{
						if (collision.t > best_t)
						{
							real distance = MIN(height, 0.5f * collision.t * (height + clearance));

							point_from_line3d(&spore->position, &random_vector, distance, &fruiting_body_point);
							best_t = collision.t;
						}

						if (debug_colonies_spore_pods)
						{
							render_debug_line(false, &spore->position, &collision.point, global_real_argb_green);
						}
					}
					else
					{
						point_from_line3d(&spore->position, &random_vector, height, &fruiting_body_point);
						best_t = 1.0f;

						if (debug_colonies_spore_pods)
						{
							render_debug_line(false, &spore->position, &fruiting_body_point, global_real_argb_green);
						}
						break;
					}
				}

				if (best_t > 0.4f && !collision_test_point(_collision_test_for_projectiles_flags, &fruiting_body_point, NONE, NONE))
				{
					position_valid = true;
				}
			}

			if (position_valid)
			{
				long const ray_count = 20;
				real total_t = 0.0f;
				real minimum_t = k_real_max;
				real score;
				long test_index;

				for (test_index = 0; test_index < ray_count; test_index++)
				{
					collision_result collision;
					real_vector3d sample_vector;

					_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 1447, &sample_vector);
					scale_vector3d(&sample_vector, clearance, &sample_vector);
					if (collision_test_vector(_collision_test_for_projectiles_flags, &fruiting_body_point, &sample_vector, NONE, NONE, &collision))
					{
						total_t += collision.t;
						minimum_t = MIN(minimum_t, collision.t);

						if (debug_colonies_spore_pods)
						{
							render_debug_line(false, &fruiting_body_point, &collision.point, global_real_argb_red);
						}
					}
					else
					{
						total_t += 1.0f;

						if (debug_colonies_spore_pods)
						{
							render_debug_vector(false, &fruiting_body_point, &sample_vector, 1.0f, global_real_argb_red);
						}
					}
				}

				score = total_t / ray_count;
				if (minimum_t < k_real_max)
				{
					real minimum_distance = minimum_t * clearance;

					score *= linear_ramp_pinned(minimum_distance / height, 0.5f, 0.0f, 1.0f, 1.0f);
				}

				{
					real fruiting_body_obstruction_distance_squared;

					if (colony_find_closest_fruiting_body(colony_index, false, &fruiting_body_point, NULL, NULL, &fruiting_body_obstruction_distance_squared))
					{
						real distance_ratio = sqrt(fruiting_body_obstruction_distance_squared) / clearance;

						score *= linear_ramp_pinned(distance_ratio, 0.5f, 0.0f, 1.0f, 1.0f);
					}
				}

				if (score > best_score)
				{
					best_fruiting_body_point = fruiting_body_point;
					best_score = score;
				}

				if (debug_colonies_spore_pods)
				{
					char textbuf[256];

					render_debug_string_at_point(&fruiting_body_point, csnzprintf(textbuf, sizeof(textbuf), "%.2f", total_t), global_real_argb_red);
				}
			}
		}
	}

	if (fruiting_body_index != NONE && best_score > 0.4f)
	{
		fruiting_body *body = &colony->fruiting_bodies[fruiting_body_index];

		body->type = _fruiting_body_type_spore_pod;
		body->position = best_fruiting_body_point;
		body->radius = 0.0f;
		body->size = fruiting_body_size;
		body->maximum_resources = fruiting_body_size * 5.0f;
		body->resources = 0.0f;
		body->last_contribution_time = 0.0f;
		colony->available_unit_count -= fruiting_body_size;

		result = true;
	}

	return result;
}

bool colony_find_closest_fruiting_body(
	long colony_index,
	bool ignore_recently_contributed,
	real_point3d const *search_point,
	long *closest_fruiting_body_index,
	real_point3d *closest_point,
	real *closest_distance_squared)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	bool found_fruiting_body = false;
	long fruiting_body_index;

	match_assert(THIS_FILE, 1548, search_point);
	match_assert(THIS_FILE, 1549, closest_distance_squared);

	*closest_distance_squared = k_real_max;

	for (fruiting_body_index = 0; fruiting_body_index < k_maximum_fruiting_bodies_per_colony; fruiting_body_index++)
	{
		fruiting_body *fruiting_body = &colony->fruiting_bodies[fruiting_body_index];

		if (fruiting_body->type != _fruiting_body_type_none)
		{
			if (ignore_recently_contributed && colony->time - fruiting_body->last_contribution_time < 1.0f)
			{
			}
			else
			{
				real distance_squared = distance_squared3d(search_point, &fruiting_body->position);

				if (*closest_distance_squared > distance_squared)
				{
					if (closest_fruiting_body_index)
					{
						*closest_fruiting_body_index = fruiting_body_index;
					}

					if (closest_point)
					{
						*closest_point = fruiting_body->position;
					}

					*closest_distance_squared = distance_squared;
					found_fruiting_body = true;
				}
			}
		}
	}

	return found_fruiting_body;
}

static long colony_find(long definition_index, real_point3d const *search_center, real search_radius)
{
	long colony_index = NONE;
	c_data_iterator<colony_datum> iterator;

	match_assert(THIS_FILE, 1590, search_center);
	match_assert(THIS_FILE, 1591, colony_globals);

	iterator.begin(colony_globals->colonies);
	while (colony_index == NONE && iterator.next())
	{
		colony_datum *colony = iterator.get_datum();

		if ((definition_index == NONE || colony->definition_index == definition_index) &&
			distance_squared3d(&colony->origin, search_center) < (search_radius + colony->radius) * (search_radius + colony->radius))
		{
			long spore_index = colony->first_spore_index;

			while (spore_index != NONE)
			{
				spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

				if (distance_squared3d(&spore->position, search_center) < search_radius * search_radius)
				{
					colony_index = iterator.get_index();
					break;
				}

				spore_index = spore->colony_next_spore_index;
			}
		}
	}

	return colony_index;
}

bool colony_find_growth_target(
	long colony_index,
	real_point3d const *colony_center,
	real colony_radius,
	real maximum_distance,
	real_point3d *growth_target_point)
{
	c_object_iterator<biped_datum> iterator;
	real closest_distance_squared = maximum_distance * maximum_distance;
	bool found = false;

	match_assert(THIS_FILE, 1639, colony_center);
	match_assert(THIS_FILE, 1640, growth_target_point);

	iterator.begin(_object_mask_biped, 0);
	while (iterator.next())
	{
		real_point3d target_point;
		real distance_squared;

		unit_get_body_position(iterator.get_index(), &target_point);

		if (colony_radius == 0.0f)
		{
			distance_squared = distance_squared3d(colony_center, &target_point);
		}
		else
		{
			distance_squared = FLOOR(distance3d(colony_center, &target_point) - colony_radius, 0.0f);
			distance_squared *= distance_squared;
		}

		if (distance_squared < closest_distance_squared)
		{
			long colonized_object_index = colonized_object_find(iterator.get_index());
			bool reject = false;

			if (colonized_object_index != NONE)
			{
				colonized_object_datum *colonized_object =
					DATUM_GET(colony_globals->colonized_objects, colonized_object_index, colonized_object_datum);

				if (colonized_object->biomass_spore_count >= 15 || colonized_object->spore_count >= 30)
				{
					reject = true;
				}
			}

			if (!reject && colony_index != NONE)
			{
				colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
				long spore_index = colony->first_spore_index;

				distance_squared = k_real_max;
				while (spore_index != NONE)
				{
					spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
					real spore_distance_squared = distance_squared3d(&spore->position, &target_point);

					distance_squared = MIN(distance_squared, spore_distance_squared);
					spore_index = spore->colony_next_spore_index;
				}

				if (distance_squared > closest_distance_squared)
				{
					reject = true;
				}
			}

			if (!reject)
			{
				closest_distance_squared = distance_squared;
				*growth_target_point = target_point;
				found = true;
			}
		}
	}

	return found;
}

static void colony_grow(long colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	long const candidate_count = 5;
	long const random_selection_count = 20;
	spore_growth_info spore_info_array[k_maximum_spores_per_colony];
	growth_candidate spore_candidates[candidate_count];
	real spore_desire_totals[k_colony_priority_count];
	real colony_priorities[k_colony_priority_count];
	real colony_weighted_desire_total;
	long spore_count;
	growth_action action;
	real action_score;

#ifdef OPENH2_NATIVE
	/* port: check the whole list before spending growth or evaluating any spores. */
	if (colony->spore_count < 0 || colony->spore_count > k_maximum_spores_per_colony)
		return;
	long next_spore_index = colony->first_spore_index;
	for (long index = 0; index < colony->spore_count; index++)
	{
		spore_datum const *spore = (spore_datum const *)datum_try_and_get_unsafe(colony_globals->spores, next_spore_index);
		if (!spore)
			return;
		next_spore_index = spore->colony_next_spore_index;
	}
	if (next_spore_index != NONE)
		return;
#endif
	match_assert(THIS_FILE, 1820, colony->growth_amount>=1.0f);

	colony->growth_amount = MIN(colony->growth_amount - 1.0f, 1.0f);

	{
		long spore_index = colony->first_spore_index;

		spore_count = 0;
		csmemset(spore_desire_totals, 0, sizeof(spore_desire_totals));

		while (spore_index != NONE)
		{
			spore_growth_info *spore_info = &spore_info_array[spore_count++];
			spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

			match_assert(THIS_FILE, 1835, spore_count<=k_maximum_spores_per_colony);

			spore_build_growth_info(colony_index, spore_index, spore_info);

			for (long priority_index = 0; priority_index < k_colony_priority_count; priority_index++)
			{
				spore_desire_totals[priority_index] = spore_desire_totals[priority_index] + spore_info->growth_desire[priority_index];
			}

			spore_index = spore->colony_next_spore_index;
		}
	}

	match_assert(THIS_FILE, 1853, spore_count==colony->spore_count);

	colony_generate_priorities(colony_index, spore_count, spore_info_array, colony_priorities);
	csmemcpy(colony->priorities, colony_priorities, sizeof(colony->priorities));

	for (long candidate_index = 0; candidate_index < candidate_count; candidate_index++)
	{
		spore_candidates[candidate_index].spore_num = NONE;
		spore_candidates[candidate_index].weighted_desire = 0.0f;
	}

	colony_weighted_desire_total = 0.0f;
	for (long spore_num = 0; spore_num < spore_count; spore_num++)
	{
		spore_growth_info *spore_info = &spore_info_array[spore_num];

		spore_info->colony_weighted_desire_total = 0.0f;
		for (long priority_index = 0; priority_index < k_colony_priority_count; priority_index++)
		{
			real weighted_growth_desire = spore_info->growth_desire[priority_index] * colony_priorities[priority_index];
			long candidate_index;

			spore_info->colony_weighted_desire_total = spore_info->colony_weighted_desire_total + weighted_growth_desire;

			for (candidate_index = 0; candidate_index < candidate_count; candidate_index++)
			{
				if (weighted_growth_desire > spore_candidates[candidate_index].weighted_desire)
				{
					long move_count = candidate_count - (candidate_index + 1);

					if (move_count > 0)
					{
						memmove_guarded(&spore_candidates[candidate_index + 1], &spore_candidates[candidate_index],
							move_count * sizeof(growth_candidate), spore_candidates, sizeof(spore_candidates));
					}

					spore_candidates[candidate_index].spore_num = spore_num;
					spore_candidates[candidate_index].colony_priority_index = priority_index;
					spore_candidates[candidate_index].weighted_desire = weighted_growth_desire;
					break;
				}
			}
		}

		colony_weighted_desire_total = colony_weighted_desire_total + spore_info->colony_weighted_desire_total;
	}

	csmemset(&action, 0, sizeof(action));
	action.type = _growth_action_none;
	action.spore_index = NONE;
	action_score = 0.0f;

	if (colony_weighted_desire_total > 0.0f && spore_count > 0)
	{
		for (long candidate_index = 0; candidate_index < candidate_count; candidate_index++)
		{
			growth_candidate *candidate = &spore_candidates[candidate_index];

			if (candidate->spore_num != NONE)
			{
				spore_growth_info *spore_info = &spore_info_array[candidate->spore_num];

				match_assert(THIS_FILE, 1953, candidate->spore_num>=0 && candidate->spore_num<spore_count);
				match_assert(THIS_FILE, 1954, candidate->colony_priority_index>=0 && candidate->colony_priority_index<k_colony_priority_count);

				colony_growth_consider_candidate(colony_index, colony_priorities, candidate->colony_priority_index,
					spore_info, &action, &action_score);
			}
		}

		for (long selection_index = 0; selection_index < random_selection_count; selection_index++)
		{
			real random_desire = _real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1969) * colony_weighted_desire_total;
			real accumulated_desire = 0.0f;
			long last_valid_spore_num = NONE;
			long spore_num;

			for (spore_num = 0; spore_num < spore_count; spore_num++)
			{
				spore_growth_info *spore_info = &spore_info_array[spore_num];

				if (spore_info->colony_weighted_desire_total > 0.0f)
				{
					last_valid_spore_num = spore_num;
				}
			}

			match_assert(THIS_FILE, 2000, last_valid_spore_num!=NONE);

			for (spore_num = 0; spore_num < spore_count; spore_num++)
			{
				spore_growth_info *spore_info = &spore_info_array[spore_num];

				if (accumulated_desire + spore_info->colony_weighted_desire_total > random_desire || spore_num == last_valid_spore_num)
				{
					long last_valid_priority_index = NONE;
					long priority_index;

					match_assert(THIS_FILE, 2014, spore_info->colony_weighted_desire_total>0.0f);

					for (priority_index = 0; priority_index < k_colony_priority_count; priority_index++)
					{
						if (spore_info->growth_desire[priority_index] * colony_priorities[priority_index] > 0.0f)
						{
							last_valid_priority_index = priority_index;
						}
					}

					match_assert(THIS_FILE, 2038, last_valid_priority_index!=NONE);

					for (priority_index = 0; priority_index < k_colony_priority_count; priority_index++)
					{
						if (spore_info->growth_desire[priority_index] * colony_priorities[priority_index] + accumulated_desire > random_desire ||
							priority_index == last_valid_priority_index)
						{
							colony_growth_consider_candidate(colony_index, colony_priorities, priority_index,
								spore_info, &action, &action_score);
							break;
						}

						accumulated_desire += spore_info->growth_desire[priority_index] * colony_priorities[priority_index];
					}

					break;
				}

				accumulated_desire = accumulated_desire + spore_info->colony_weighted_desire_total;
			}
		}
	}

	if (action_score > 0.0f)
	{
		colony_take_growth_action(colony_index, &action);
	}
}

void colony_growth_consider_candidate(
	long colony_index,
	real const *colony_priorities,
	long priority_index,
	spore_growth_info const *spore_info,
	growth_action *action,
	real *action_score)
{
	growth_action spore_action;
	real spore_score;

	match_assert(THIS_FILE, 2088, colony_priorities);
	match_assert(THIS_FILE, 2089, spore_info);
	match_assert(THIS_FILE, 2090, action);
	match_assert(THIS_FILE, 2091, action_score);
	match_assert(THIS_FILE, 2094, priority_index>=0 && priority_index<k_colony_priority_count);
	match_assert(THIS_FILE, 2095, spore_info->growth_desire[priority_index]>0.0f);
	match_assert(THIS_FILE, 2096, colony_priorities[priority_index]>0.0f);

	spore_score = spore_generate_growth_action(colony_index, spore_info->spore_index, spore_info, priority_index, &spore_action);
	spore_score = spore_score * colony_priorities[priority_index];

	if (spore_score > *action_score)
	{
		*action = spore_action;
		*action_score = spore_score;
	}
}

static void colony_generate_priorities(long colony_index, long spore_count, spore_growth_info const *spore_info, real *colony_priorities)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	real target_resources = MIN(20.0f, 0.3f * colony->total_biomass);
	bool fruiting = false;

	match_assert(THIS_FILE, 2122, colony_priorities);

	csmemset(colony_priorities, 0, k_colony_priority_count * sizeof(real));

	for (long i = 0; i < k_maximum_fruiting_bodies_per_colony; i++)
	{
		if (colony->fruiting_bodies[i].type != _fruiting_body_type_none)
		{
			fruiting = true;
			break;
		}
	}

	if (colony->unit_count > 0)
	{
		real potential_resources = colony->dead_spore_count * 1.0f + colony->biomass;

		if (colony->biomass >= 1.0f && colony->spore_count < k_maximum_spores_per_colony)
		{
			long priority_index = fruiting ? _colony_priority_fruit : _colony_priority_spread;

			colony_priorities[priority_index] = linear_ramp_pinned(colony->biomass, 0.0f, 0.0f, target_resources, 1.0f);
		}

		colony_priorities[_colony_priority_contract] =
			linear_ramp_pinned(potential_resources, 0.3f * target_resources, 2.0f, 0.7f * target_resources, 0.0f);

		if (fruiting)
		{
			/* a colony that is fruiting can let as many spores die as it needs to */
		}
		else
		{
			real expendable_fraction = (real)(colony->spore_count - colony->biomass_spore_count) / (real)colony->spore_count;

			if (expendable_fraction > 0.25f && colony->time - colony->last_biomass_time >= 0.5f)
			{
				colony_priorities[_colony_priority_contract] = colony_priorities[_colony_priority_contract] * expendable_fraction;
			}
			else
			{
				colony_priorities[_colony_priority_contract] = 0.0f;
			}
		}

		if (colony->dead_spore_count > 0)
		{
			colony_priorities[_colony_priority_reclaim] = 0.25f;
		}
	}
	else
	{
		colony_priorities[_colony_priority_contract] = 1.0f;
		colony_priorities[_colony_priority_reclaim] = 1.0f;
	}
}

static void colony_take_growth_action(long colony_index, growth_action const *action)
{
	match_assert(THIS_FILE, 2199, action);

	switch (action->type)
	{
	case _growth_action_none:
		break;
	case _growth_action_grow:
		spore_grow(colony_index, action->new_spore_flags, &action->position, &action->anchor_normal,
			action->anchor_object_index, action->midair_chain_count);
		break;
	case _growth_action_die:
		spore_die(colony_index, action->spore_index);
		break;
	case _growth_action_reclaim:
		spore_reclaim(colony_index, action->spore_index);
		break;
	case _growth_action_contribute_fruit:
		spore_contribute_fruit(colony_index, action->spore_index, action->fruiting_body_index);
		break;
	default:
		match_unreachable(THIS_FILE, 2228);
	}
}

static void spore_delete(long colony_index, long spore_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

	if (spore->colonized_object_index != NONE)
	{
		colonized_object_datum *colonized_object =
			DATUM_GET(colony_globals->colonized_objects, spore->colonized_object_index, colonized_object_datum);

		match_assert(THIS_FILE, 2294, colonized_object->spore_count>0);
		colonized_object->spore_count -= 1;
	}

	if (TEST_BIT(spore->flags, _spore_in_cell_bit))
	{
		long cell_coordinates[3];

		cell_get_coordinates(&spore->position, cell_coordinates, NULL);
		cell_remove_spore(spore_index, cell_coordinates);
	}

	match_assert(THIS_FILE, 2306, spore->cell_prev_spore_index==NONE);
	match_assert(THIS_FILE, 2307, spore->cell_next_spore_index==NONE);

	if (spore->colony_next_spore_index != NONE)
	{
		spore_datum *next_spore = DATUM_GET(colony_globals->spores, spore->colony_next_spore_index, spore_datum);

		match_assert(THIS_FILE, 2314, next_spore->colony_prev_spore_index==spore_index);
		next_spore->colony_prev_spore_index = spore->colony_prev_spore_index;
	}

	if (spore->colony_prev_spore_index != NONE)
	{
		spore_datum *prev_spore = DATUM_GET(colony_globals->spores, spore->colony_prev_spore_index, spore_datum);

		match_assert(THIS_FILE, 2323, prev_spore->colony_next_spore_index==spore_index);
		prev_spore->colony_next_spore_index = spore->colony_next_spore_index;
	}
	else
	{
		match_assert(THIS_FILE, 2328, colony->first_spore_index==spore_index);
		colony->first_spore_index = spore->colony_next_spore_index;
	}

	colony->spore_count--;

	if (TEST_BIT(spore->flags, _spore_biomass_bit))
	{
		colony->biomass_spore_count--;
	}

	if (TEST_BIT(spore->flags, _spore_dead_bit))
	{
		colony->dead_spore_count--;
	}

	datum_delete(colony_globals->spores, spore_index);
}

long spore_grow(
	long colony_index,
	long spore_flags,
	real_point3d const *spore_position,
	real_vector3d const *spore_anchor_normal,
	long spore_anchor_object_index,
	long spore_midair_chain_count)
{
	long spore_index = spore_new(colony_index);
	long merge_colony_index = NONE;

	if (spore_index != NONE)
	{
		colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
		spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
		real radius;

		match_assert(THIS_FILE, 2366, spore_position);

		spore->flags = (word)spore_flags;
		spore->position = *spore_position;
		spore->colonized_object_index = NONE;

		if (TEST_BIT(spore->flags, _spore_anchored_bit))
		{
			match_assert(THIS_FILE, 2384, spore_anchor_normal);
			spore_compress_normal(spore_anchor_normal, spore->quantized_normal);

			if (spore_anchor_object_index != NONE)
			{
				spore->colonized_object_index = colonized_object_find(spore_anchor_object_index);
				if (spore->colonized_object_index == NONE)
				{
					spore->colonized_object_index = colonized_object_new(spore_anchor_object_index, colony_index);
				}

				if (spore->colonized_object_index != NONE)
				{
					colonized_object_datum *colonized_object =
						DATUM_GET(colony_globals->colonized_objects, spore->colonized_object_index, colonized_object_datum);

					match_assert(THIS_FILE, 2400, colonized_object->object_index==spore_anchor_object_index);

					colonized_object->spore_count += 1;
					colonized_object->biomass_spore_count += TEST_BIT(spore->flags, _spore_biomass_bit);

					if (colonized_object->colony_index != colony_index)
					{
						merge_colony_index = colonized_object->colony_index;
					}
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 2415, spore_midair_chain_count>0);
			spore->midair_chain_count = (char)spore_midair_chain_count;
		}

		if (TEST_BIT(spore->flags, _spore_biomass_bit))
		{
			radius = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2421, 0.08f, 0.15f);
		}
		else
		{
			radius = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2425, 0.07f, 0.1f);
		}

		spore->quantized_radius = (char)real_to_long_round(radius / k_spore_radius_quantum);
		spore->birth_time = colony->time;

		{
			long cell_coordinates[3];

			cell_get_coordinates(&spore->position, cell_coordinates, NULL);
			if (cell_add_spore(spore_index, cell_coordinates))
			{
			}
			else
			{
				error(_error_silent, "### ERROR could not add colony spore to spatial cell");
				spore_delete(colony_index, spore_index);
				spore_index = NONE;
			}
		}

		{
			real distance = distance3d(&colony->origin, &spore->position);

			colony->radius = MAX(colony->radius, spore->quantized_radius * k_spore_radius_quantum + distance);
		}

		colony->biomass = colony->biomass - 1.0f;

		if (TEST_BIT(spore->flags, _spore_biomass_bit))
		{
			colony->biomass_spore_count++;
			colony->total_biomass = colony->total_biomass + 2.0f;
			colony->biomass = colony->biomass + 2.0f;
			colony->last_biomass_time = colony->time;
		}
	}

	if (merge_colony_index != NONE)
	{
		colony_merge(colony_index, merge_colony_index);
	}

	return spore_index;
}

static void colony_merge(long colony_index, long merge_colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	colony_datum *merge_colony = DATUM_GET(colony_globals->colonies, merge_colony_index, colony_datum);

	match_assert(THIS_FILE, 1727, colony->definition_index==merge_colony->definition_index);

	if (colony->first_spore_index != NONE)
	{
		long spore_index = colony->first_spore_index;
		spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

		while (spore->colony_next_spore_index != NONE)
		{
			spore_index = spore->colony_next_spore_index;
			spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
		}

		match_assert(THIS_FILE, 1741, spore->colony_next_spore_index==NONE);

		spore->colony_next_spore_index = merge_colony->first_spore_index;
		if (spore->colony_next_spore_index != NONE)
		{
			spore_datum *next_spore = DATUM_GET(colony_globals->spores, merge_colony->first_spore_index, spore_datum);

			next_spore->colony_prev_spore_index = spore_index;
		}

		merge_colony->first_spore_index = colony->first_spore_index;
		colony->first_spore_index = NONE;

		merge_colony->spore_count = merge_colony->spore_count + colony->spore_count;
		merge_colony->biomass_spore_count = merge_colony->biomass_spore_count + colony->biomass_spore_count;
		merge_colony->dead_spore_count = merge_colony->dead_spore_count + colony->dead_spore_count;
		colony->spore_count = 0;
		colony->biomass_spore_count = 0;
		colony->dead_spore_count = 0;
	}

	{
		c_data_iterator<colonized_object_datum> iterator;

		iterator.begin(colony_globals->colonized_objects);
		while (iterator.next())
		{
			colonized_object_datum *colonized_object = iterator.get_datum();

			if (colonized_object->colony_index == colony_index)
			{
				colonized_object->colony_index = merge_colony_index;
			}
		}
	}

	{
		real distance = distance3d(&merge_colony->origin, &colony->origin);

		merge_colony->radius = MAX(merge_colony->radius, distance + colony->radius);
	}

	merge_colony->total_biomass = merge_colony->total_biomass + colony->total_biomass;
	merge_colony->biomass = merge_colony->biomass + colony->biomass;
	merge_colony->last_biomass_time = MAX(colony->last_biomass_time, merge_colony->last_biomass_time);
	merge_colony->unit_count = merge_colony->unit_count + colony->unit_count;
	merge_colony->available_unit_count = merge_colony->available_unit_count + colony->available_unit_count;
	merge_colony->time = MAX(colony->time, merge_colony->time);
	merge_colony->vigor = MAX(colony->vigor, merge_colony->vigor);

	colony_delete(colony_index);
}

static long spore_new(long colony_index)
{
	long spore_index;

	match_assert(THIS_FILE, 2241, colony_globals);

	spore_index = datum_new(colony_globals->spores);
	if (spore_index != NONE)
	{
		colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
		spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

		colony->spore_count++;
		spore->colony_next_spore_index = colony->first_spore_index;

		if (spore->colony_next_spore_index != NONE)
		{
			spore_datum *next_spore = DATUM_GET(colony_globals->spores, spore->colony_next_spore_index, spore_datum);

			match_assert(THIS_FILE, 2258, next_spore->colony_prev_spore_index==NONE);
			next_spore->colony_prev_spore_index = spore_index;
		}

		spore->colony_prev_spore_index = NONE;
		colony->first_spore_index = spore_index;
	}

	return spore_index;
}

static void spore_die(long colony_index, long spore_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

	if (!TEST_BIT(spore->flags, _spore_dead_bit))
	{
		spore->death_time = colony->time;
		colony->dead_spore_count++;
		SET_BIT(spore->flags, _spore_dead_bit, true);
	}
}

static void spore_reclaim(long colony_index, long spore_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

	colony->biomass = colony->biomass + 1.0f;
	spore_delete(colony_index, spore_index);
}

static void spore_contribute_fruit(long colony_index, long spore_index, long fruiting_body_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	fruiting_body *fruiting_body = &colony->fruiting_bodies[fruiting_body_index];

	match_assert(THIS_FILE, 2514, fruiting_body_index>=0 && fruiting_body_index<k_maximum_fruiting_bodies_per_colony);
	match_assert(THIS_FILE, 2515, fruiting_body->type!=_fruiting_body_type_none);

	if (colony->biomass >= 0.25f && fruiting_body->maximum_resources > fruiting_body->resources)
	{
		colony->biomass = colony->biomass - 0.25f;
		fruiting_body->resources = fruiting_body->resources + 0.25f;
		fruiting_body->last_contribution_time = colony->time;
	}
}

static void spore_build_growth_info(long colony_index, long spore_index, spore_growth_info *spore_info)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

	spore_info->spore_index = spore_index;
	spore_info->spore_flags = spore->flags;
	spore_info->position = spore->position;
	spore_info->age = (colony->time - spore->birth_time) / 0.5f;
	spore_info->dead_age = TEST_BIT(spore_info->spore_flags, _spore_dead_bit) ? (colony->time - spore->death_time) / 1.0f : 0.0f;
	cell_get_coordinates(&spore_info->position, spore_info->cell_coordinates, NULL);
	spore_info->cell_index = cell_find(spore_info->cell_coordinates);
	spore_generate_growth_desires(colony_index, spore_index, spore_info);
}

static void spore_generate_growth_desires(long colony_index, long spore_index, spore_growth_info *spore_info)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

	for (long priority_index = 0; priority_index < k_colony_priority_count; priority_index++)
	{
		real desire = 0.0f;

		switch (priority_index)
		{
		case _colony_priority_spread:
			if (TEST_BIT(spore_info->spore_flags, _spore_dead_bit))
			{
				/* the dead do not spread */
			}
			else if (spore_info->age < 1.0f)
			{
				/* too young */
			}
			else
			{
				cell_datum *cell = DATUM_GET(colony_globals->cells, spore_info->cell_index, cell_datum);

				if (TEST_BIT(spore_info->spore_flags, _spore_biomass_bit))
				{
					desire = linear_ramp_pinned(spore_info->age, 1.0f, 8.0f, 8.0f, 0.5f);
					desire *= linear_ramp_pinned(cell->spore_count, 5.0f, 3.0f, 15.0f, 0.75f);
				}
				else
				{
					desire = linear_ramp_pinned(spore_info->age, 1.0f, 1.0f, 8.0f, 0.5f);
					desire *= linear_ramp_pinned(cell->spore_count, 2.0f, 1.0f, 5.0f, 0.7f);

					if (colony->has_growth_target)
					{
						real target_distance_squared = distance_squared3d(&spore_info->position, &colony->growth_target);

						desire *= linear_ramp_pinned(target_distance_squared, 0.0f, 2.0f, 9.0f, 0.25f);
					}
				}
			}
			break;

		case _colony_priority_contract:
			if (TEST_BIT(spore_info->spore_flags, _spore_dead_bit))
			{
				/* already dead */
			}
			else
			{
				real fruiting_body_distance_squared;

				if (colony_find_closest_fruiting_body(colony_index, false, &spore_info->position, NULL, NULL, &fruiting_body_distance_squared))
				{
					desire = linear_ramp_pinned(fruiting_body_distance_squared, 0.0f, 0.25f, 9.0f, 3.0f);
					desire *= linear_ramp_pinned(spore_info->age, 3.0f, 0.25f, 30.0f, 2.0f);
				}
				else if (!TEST_BIT(spore_info->spore_flags, _spore_biomass_bit))
				{
					cell_datum *cell = DATUM_GET(colony_globals->cells, spore_info->cell_index, cell_datum);

					desire = linear_ramp_pinned(spore_info->age, 3.0f, 0.0f, 30.0f, 2.0f);
					desire *= linear_ramp_pinned(cell->spore_count, 1.0f, 1.0f, 5.0f, 0.5f);

					if (TEST_BIT(spore_info->spore_flags, _spore_anchored_bit))
					{
						desire = desire * 0.7f;
					}

					if (colony->has_growth_target)
					{
						real target_distance_squared = distance_squared3d(&spore_info->position, &colony->growth_target);

						desire *= linear_ramp_pinned(target_distance_squared, 0.0f, 0.5f, 9.0f, 2.0f);
					}
				}
			}
			break;

		case _colony_priority_reclaim:
			if (TEST_BIT(spore_info->spore_flags, _spore_dead_bit) && spore_info->dead_age >= 1.0f)
			{
				desire = 1.0f;
			}
			break;

		case _colony_priority_fruit:
			if (TEST_BIT(spore_info->spore_flags, _spore_dead_bit))
			{
				/* the dead do not contribute */
			}
			else if (spore_info->age < 1.0f)
			{
				/* too young */
			}
			else
			{
				real fruiting_body_distance_squared;

				if (colony_find_closest_fruiting_body(colony_index, false, &spore_info->position, NULL, NULL, &fruiting_body_distance_squared))
				{
					cell_datum *cell = DATUM_GET(colony_globals->cells, spore_info->cell_index, cell_datum);

					desire = linear_ramp_pinned(fruiting_body_distance_squared, 0.0f, 5.0f, 2.0f, 0.25f);
					if (fruiting_body_distance_squared >= 0.1f * 0.1f)
					{
						desire *= linear_ramp_pinned(cell->spore_count, 1.0f, 1.0f, 8.0f, 0.25f);
					}
				}
			}
			break;

		default:
			match_unreachable(THIS_FILE, 2688);
		}

		spore_info->growth_desire[priority_index] = desire;
	}
}

static real spore_generate_growth_action(long colony_index, long spore_index, spore_growth_info const *spore_info, long priority_index, growth_action *spore_action)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
	real action_score = 0.0f;
	real growth_desire;

	match_assert(THIS_FILE, 2709, spore_info);
	match_assert(THIS_FILE, 2710, spore_action);

	csmemset(spore_action, 0, sizeof(growth_action));
	spore_action->type = _growth_action_none;
	spore_action->spore_index = spore_index;

	growth_desire = spore_info->growth_desire[priority_index];

	switch (priority_index)
	{
		case _colony_priority_spread:
		{
			real spread_distance = TEST_BIT(spore->flags, _spore_biomass_bit) ? 0.13f : 0.07f;
			collision_result collision;
			bool unblocked = false;
			bool is_biomass = false;
			real_vector3d offset_vector;
			real_point3d spread_point;
			real_vector3d spread_vector;

			if (TEST_BIT(spore->flags, _spore_anchored_bit))
			{
				real_vector3d anchor_normal;

				spore_reconstruct_normal(spore->quantized_normal, &anchor_normal);
				scale_vector3d(&anchor_normal, spread_distance, &offset_vector);
				if (collision_test_vector(_collision_test_for_colonies_flags, &spore->position, &offset_vector, NONE, NONE, &collision))
				{
					point_from_line3d(&spore->position, &offset_vector, 0.9f * collision.t, &spread_point);
				}
				else
				{
					point_from_line3d(&spore->position, &offset_vector, 1.0f, &spread_point);
					unblocked = true;
				}
			}
			else
			{
				spread_point = spore->position;
			}

			_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 2767, &spread_vector);
			scale_vector3d(&spread_vector, 0.25f, &spread_vector);

			if (debug_colonies_spread)
			{
				render_debug_vector(false, &spread_point, &spread_vector, 1.0f, global_real_argb_white);
			}

			if (collision_test_vector(_collision_test_for_colonies_flags, &spread_point, &spread_vector, NONE, NONE, &collision))
			{
				s_global_material_definition *material = global_get_material(collision.global_material_type);
				real_point3d new_position;

				spore_action->type = _growth_action_grow;
				spore_action->position = collision.point;
				spore_action->anchor_normal = collision.plane.n;
				spore_action->anchor_object_index = collision.object_index;
				SET_FLAG(spore_action->new_spore_flags, _spore_anchored_bit, true);

				point_from_line3d(&collision.point, &collision.plane.n, 0.005f, &new_position);
				if (!collision_test_point(_collision_test_for_colony_spore_offset_flags, &new_position, NONE, NONE))
				{
					spore_action->position = new_position;
				}

				if (material)
				{
					is_biomass = material->flags.test(_global_material_biomass_bit);
				}

				if (is_biomass)
				{
					SET_FLAG(spore_action->new_spore_flags, _spore_biomass_bit, true);
					action_score = 4.0f + MAX(0.0f, collision.plane.n.k);
				}
				else
				{
					action_score = (1.1f + 0.4f * magnitude2d((real_vector2d *)&collision.plane.n)) * growth_desire;
				}
			}
			else
			{
				real_point3d *position = &spore_action->position;

				spore_action->type = _growth_action_grow;
				if (TEST_BIT(spore->flags, _spore_anchored_bit))
				{
					*position = spread_point;
					spore_action->midair_chain_count = 1;
				}
				else
				{
					real const fraction = spread_distance / magnitude3d(&spread_vector);
					point_from_line3d(&spread_point, &spread_vector, fraction, position);
					spore_action->midair_chain_count = spore->midair_chain_count + 1;
				}

				action_score = linear_ramp_pinned((real)spore_action->midair_chain_count, 1.0f, 0.8f, 10.0f, 0.25f) * growth_desire;
			}

			if (colony->has_growth_target && !is_biomass)
			{
				real_vector3d growth_target_vector;
				real target_distance_squared;

				vector_from_points3d(&spore->position, &colony->growth_target, &growth_target_vector);
				target_distance_squared = magnitude_squared3d(&growth_target_vector);
				action_score *= linear_ramp_pinned(target_distance_squared, 0.0f, 3.0f, 9.0f, 0.25f);

				if (target_distance_squared > 0.0f)
				{
					/* Accumulate i and k before j to preserve the growth score's rounding. */
					real cosine = (spread_vector.k * growth_target_vector.k + spread_vector.i * growth_target_vector.i)
						+ spread_vector.j * growth_target_vector.j;

					cosine /= sqrt(magnitude_squared3d(&spread_vector) * target_distance_squared);
					action_score *= linear_ramp_pinned(cosine, -0.5f, 0.25f, 0.8f, 1.5f);
				}
			}

			{
				long ignore_spore_index = NONE;
				bool packing_biomass = is_biomass;
				bool packing_anchored = !is_biomass && TEST_BIT(spore_action->new_spore_flags, _spore_anchored_bit);

				if (!TEST_BIT(spore_action->new_spore_flags, _spore_anchored_bit))
				{
					ignore_spore_index = spore_index;
				}

				action_score *= spore_growth_handle_packing(&spore_action->position, packing_biomass, packing_anchored, ignore_spore_index);
			}

			if (debug_colonies_spread && action_score > 0.0f)
			{
				char textbuf[256];

				render_debug_string_at_point(&spore_action->position, csnzprintf(textbuf, sizeof(textbuf), "%.2f", action_score), global_real_argb_red);
			}
			break;
		}

		case _colony_priority_contract:
			if (!TEST_BIT(spore->flags, _spore_dead_bit) && !TEST_BIT(spore->flags, _spore_biomass_bit))
			{
				spore_action->type = _growth_action_die;
				action_score = growth_desire;
			}
			break;

		case _colony_priority_reclaim:
			if (TEST_BIT(spore->flags, _spore_dead_bit))
			{
				spore_action->type = _growth_action_reclaim;
				action_score = 5.0f;
			}
			break;

		case _colony_priority_fruit:
		{
			long fruiting_body_index;
			real_point3d fruiting_body_position;
			real fruiting_body_distance_squared;

			if (colony_find_closest_fruiting_body(colony_index, false, &spore->position, &fruiting_body_index, &fruiting_body_position, &fruiting_body_distance_squared))
			{
				real contribute_distance = 0.12f;

				if (fruiting_body_distance_squared < contribute_distance * contribute_distance)
				{
					spore_action->type = _growth_action_contribute_fruit;
					spore_action->fruiting_body_index = fruiting_body_index;
					action_score = growth_desire;
				}
				else if (colony_find_closest_fruiting_body(colony_index, true, &spore->position, &fruiting_body_index, &fruiting_body_position, &fruiting_body_distance_squared))
				{
					real distance = 0.1f;
					collision_result collision;
					real_vector3d fruit_direction;
					real_vector3d spread_vector;

					vector_from_points3d(&spore->position, &fruiting_body_position, &fruit_direction);
					normalize3d(&fruit_direction);
					_random_vector_in_cone3d(get_local_random_seed_address(), NULL, THIS_FILE, 2954, &fruit_direction, 0.0f, 50.0f * k_degrees_to_radians, &fruit_direction);
					scale_vector3d(&fruit_direction, distance, &spread_vector);

					if (debug_colonies_spread)
					{
						render_debug_vector(false, &spore->position, &spread_vector, 1.0f, global_real_argb_white);
					}

					if (collision_test_vector(_collision_test_for_colonies_flags, &spore->position, &spread_vector, NONE, NONE, &collision))
					{
						real_point3d new_position;

						spore_action->type = _growth_action_grow;
						spore_action->position = collision.point;
						spore_action->anchor_normal = collision.plane.n;
						spore_action->anchor_object_index = collision.object_index;
						SET_FLAG(spore_action->new_spore_flags, _spore_anchored_bit, true);

						point_from_line3d(&collision.point, &collision.plane.n, 0.005f, &new_position);
						if (!collision_test_point(_collision_test_for_colony_spore_offset_flags, &new_position, NONE, NONE))
						{
							spore_action->position = new_position;
						}

						action_score = 0.5f * growth_desire;
					}
					else
					{
						real fruiting_body_distance_squared;

						spore_action->type = _growth_action_grow;
						point_from_line3d(&spore->position, &spread_vector, 1.0f, &spore_action->position);
						if (TEST_BIT(spore->flags, _spore_anchored_bit))
						{
							spore_action->midair_chain_count = 1;
						}
						else
						{
							spore_action->midair_chain_count = spore->midair_chain_count + 1;
						}

						fruiting_body_distance_squared = distance_squared3d(&spore_action->position, &fruiting_body_position);
						action_score = linear_ramp_pinned(fruiting_body_distance_squared, 0.0f, 2.0f, 9.0f, 0.3f) * growth_desire;
					}

					action_score *= spore_growth_handle_packing(&spore_action->position, false, false, spore_index);
				}
			}
			break;
		}

		default:
			match_unreachable(THIS_FILE, 3028);
			break;
	}

	return action_score;
}

static real spore_growth_handle_packing(real_point3d const *growth_position, bool biomass, bool anchored, long ignore_spore_index)
{
	real base_exclusion_radius = 0.065f;
	real exclusion_radius = base_exclusion_radius;
	short spore_count = 0;
	long cell_coordinates[3];
	real intra_cell_coordinates[3];
	long cell_index;
	real packing_scale;

	match_assert(THIS_FILE, 3048, growth_position);

	cell_get_coordinates(growth_position, cell_coordinates, intra_cell_coordinates);
	cell_index = cell_find(cell_coordinates);
	if (cell_index != NONE)
	{
		cell_datum *cell = DATUM_GET(colony_globals->cells, cell_index, cell_datum);

		spore_count = cell->spore_count;
	}

	if (biomass)
	{
		exclusion_radius *= 0.5f;
		packing_scale = linear_ramp(spore_count, 5.0f, 1.0f, 15.0f, 0.0f);
	}
	else if (spore_count <= 2)
	{
		packing_scale = linear_ramp(spore_count, 0.0f, 0.7f, 2.0f, 1.0f);
	}
	else
	{
		packing_scale = linear_ramp(spore_count, 2.0f, 1.0f, 6.0f, 0.0f);
	}

	if (packing_scale > 0.0f)
	{
		real closest_distance_squared = k_real_max;
		bool blocked = false;
		long area_cell_coordinates[3][2];
		real_point3d exclusion_point;
		long corner_index;

		match_assert(THIS_FILE, 3090, exclusion_radius<=0.5f*k_cell_size);

		for (long dimension_index = 0; dimension_index < 3; dimension_index++)
		{
			if (intra_cell_coordinates[dimension_index] < 0.5f)
			{
				area_cell_coordinates[dimension_index][1] = cell_coordinates[dimension_index];
				area_cell_coordinates[dimension_index][0] = area_cell_coordinates[dimension_index][1] - 1;
			}
			else
			{
				area_cell_coordinates[dimension_index][0] = cell_coordinates[dimension_index];
				area_cell_coordinates[dimension_index][1] = area_cell_coordinates[dimension_index][0] + 1;
			}
		}

		for (corner_index = 0; !blocked && corner_index < 8; corner_index++)
		{
			long test_cell_coordinates[3];
			long test_cell_index;

			test_cell_coordinates[0] = area_cell_coordinates[0][TEST_BIT(corner_index, 0)];
			test_cell_coordinates[1] = area_cell_coordinates[1][TEST_BIT(corner_index, 1)];
			test_cell_coordinates[2] = area_cell_coordinates[2][TEST_BIT(corner_index, 2)];

			test_cell_index = cell_find(test_cell_coordinates);
			if (test_cell_index != NONE)
			{
				cell_datum *cell = DATUM_GET(colony_globals->cells, test_cell_index, cell_datum);
				long spore_index = cell->first_spore_index;

				while (spore_index != NONE)
				{
					spore_datum *neighbor_spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
					real distance_squared = distance_squared3d(growth_position, &neighbor_spore->position);

					closest_distance_squared = MIN(distance_squared, closest_distance_squared);

					if (spore_index == ignore_spore_index)
					{
						/* a spore does not get in the way of its own growth */
					}
					else if (distance_squared < exclusion_radius * exclusion_radius)
					{
						exclusion_point = neighbor_spore->position;
						blocked = true;
						break;
					}

					spore_index = neighbor_spore->cell_next_spore_index;
				}
			}
		}

		if (blocked)
		{
			if (debug_colonies_spread)
			{
				render_debug_sphere(false, growth_position, exclusion_radius, global_real_argb_blue);
				render_debug_line(false, growth_position, &exclusion_point, global_real_argb_blue);
			}

			packing_scale = 0.0f;
		}
		else if (anchored)
		{
			real closest_distance = closest_distance_squared > 1.0f ? 1.0f : sqrt(closest_distance_squared);

			packing_scale *= linear_ramp_pinned(closest_distance, exclusion_radius, 1.0f, 0.12f, 0.25f);
		}
	}

	return packing_scale;
}

static void spore_compress_normal(real_vector3d const *normal, char *quantized_normal)
{
	match_assert(THIS_FILE, 3213, normal);
	match_assert(THIS_FILE, 3214, quantized_normal);

	for (long component_index = _x; component_index <= _z; component_index++)
	{
		quantized_normal[component_index] = (char)real_to_long_round(normal->n[component_index] / k_spore_normal_quantum);
	}
}

static void spore_reconstruct_normal(char const *quantized_normal, real_vector3d *normal)
{
	match_assert(THIS_FILE, 3231, quantized_normal);
	match_assert(THIS_FILE, 3232, normal);

	for (long component_index = _x; component_index <= _z; component_index++)
	{
		normal->n[component_index] = quantized_normal[component_index] * k_spore_normal_quantum;
	}
}

static long cell_find(long const *cell_coordinates)
{
	long cell_index = NONE;
	unsigned long hash_value = cell_hash(cell_coordinates);
	unsigned long hash_index = hash_value % k_maximum_cell_buckets_per_map;
	long test_cell_index;

	match_assert(THIS_FILE, 3328, hash_index>=0 && hash_index<k_maximum_cell_buckets_per_map);

	test_cell_index = colony_globals->cell_buckets[hash_index];
	while (test_cell_index != NONE)
	{
		cell_datum *cell = DATUM_GET(colony_globals->cells, test_cell_index, cell_datum);

		match_assert(THIS_FILE, 3335, cell_hash(cell->coordinates)%k_maximum_cell_buckets_per_map==hash_index);

		if (cell->coordinates[0] == cell_coordinates[0] &&
			cell->coordinates[1] == cell_coordinates[1] &&
			cell->coordinates[2] == cell_coordinates[2])
		{
			cell_index = test_cell_index;
			break;
		}

		test_cell_index = cell->next_cell_index;
	}

	return cell_index;
}

static unsigned long cell_hash(long const *cell_coordinates)
{
	match_assert(THIS_FILE, 3355, cell_coordinates);

	return (cell_coordinates[2] * 59 + cell_coordinates[1]) * 23 + cell_coordinates[0];
}

static void cell_get_coordinates(real_point3d const *position, long *cell_coordinates, real *intra_cell_coordinates)
{
	match_assert(THIS_FILE, 3367, position);
	match_assert(THIS_FILE, 3368, cell_coordinates);

	for (long dimension_index = 0; dimension_index < 3; dimension_index++)
	{
		cell_coordinates[dimension_index] = real_to_long_floor(position->n[dimension_index] / k_cell_size);

		if (intra_cell_coordinates)
		{
			intra_cell_coordinates[dimension_index] = position->n[dimension_index] / k_cell_size - cell_coordinates[dimension_index];
			match_assert(THIS_FILE, 3377, intra_cell_coordinates[dimension_index]>=0.0f && intra_cell_coordinates[dimension_index]<=1.0f);
		}
	}
}

static void cell_get_bounds(long const *cell_coordinates, real_rectangle3d *bounds)
{
	match_assert(THIS_FILE, 3388, cell_coordinates);
	match_assert(THIS_FILE, 3389, bounds);

	bounds->x0 = cell_coordinates[0] * k_cell_size;
	bounds->x1 = bounds->x0 + k_cell_size;
	bounds->y0 = cell_coordinates[1] * k_cell_size;
	bounds->y1 = bounds->y0 + k_cell_size;
	bounds->z0 = cell_coordinates[2] * k_cell_size;
	bounds->z1 = bounds->z0 + k_cell_size;
}

static bool cell_add_spore(long spore_index, long const *cell_coordinates)
{
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
	long cell_index;

	match_assert(THIS_FILE, 3405, !TEST_BIT(spore->flags, _spore_in_cell_bit));

	cell_index = cell_find(cell_coordinates);
	if (cell_index == NONE)
	{
		cell_index = cell_new(cell_coordinates);
	}

	if (cell_index != NONE)
	{
		cell_datum *cell = DATUM_GET(colony_globals->cells, cell_index, cell_datum);

		spore->cell_next_spore_index = cell->first_spore_index;
		if (spore->cell_next_spore_index != NONE)
		{
			spore_datum *next_spore = DATUM_GET(colony_globals->spores, spore->cell_next_spore_index, spore_datum);

			match_assert(THIS_FILE, 3424, next_spore->cell_prev_spore_index==NONE);
			next_spore->cell_prev_spore_index = spore_index;
		}

		spore->cell_prev_spore_index = NONE;
		cell->first_spore_index = spore_index;
		cell->spore_count += 1;
		SET_BIT(spore->flags, _spore_in_cell_bit, true);
	}
	else
	{
		error(_error_silent, "### ERROR unable to create new colony spore cell");
		spore->cell_prev_spore_index = NONE;
		spore->cell_next_spore_index = NONE;
	}

	return TEST_BIT(spore->flags, _spore_in_cell_bit);
}

static long cell_new(long const *cell_coordinates)
{
	long cell_index;

	match_assert(THIS_FILE, 3249, colony_globals);
	match_assert(THIS_FILE, 3250, cell_coordinates);
	match_assert(THIS_FILE, 3253, cell_find(cell_coordinates)==NONE);

	cell_index = datum_new(colony_globals->cells);
	if (cell_index != NONE)
	{
		cell_datum *cell = DATUM_GET(colony_globals->cells, cell_index, cell_datum);

		cell->spore_count = 0;
		cell->first_spore_index = NONE;
		csmemcpy(cell->coordinates, cell_coordinates, sizeof(cell->coordinates));

		{
			unsigned long hash_value = cell_hash(cell->coordinates);
			unsigned long hash_index = hash_value % k_maximum_cell_buckets_per_map;
			long *first_cell_pointer;

			match_assert(THIS_FILE, 3270, hash_index>=0 && hash_index<k_maximum_cell_buckets_per_map);

			first_cell_pointer = &colony_globals->cell_buckets[hash_index];
			cell->next_cell_index = *first_cell_pointer;
			*first_cell_pointer = cell_index;
		}
	}

	return cell_index;
}

static void cell_remove_spore(long spore_index, long const *cell_coordinates)
{
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);
	long cell_index = cell_find(cell_coordinates);
	cell_datum *cell = DATUM_GET(colony_globals->cells, cell_index, cell_datum);

	match_assert(THIS_FILE, 3452, TEST_BIT(spore->flags, _spore_in_cell_bit));

	match_assert(THIS_FILE, 3455, cell->spore_count>0);
	cell->spore_count -= 1;

	if (spore->cell_next_spore_index != NONE)
	{
		spore_datum *next_spore = DATUM_GET(colony_globals->spores, spore->cell_next_spore_index, spore_datum);

		match_assert(THIS_FILE, 3463, next_spore->cell_prev_spore_index==spore_index);
		next_spore->cell_prev_spore_index = spore->cell_prev_spore_index;
	}

	if (spore->cell_prev_spore_index != NONE)
	{
		spore_datum *prev_spore = DATUM_GET(colony_globals->spores, spore->cell_prev_spore_index, spore_datum);

		match_assert(THIS_FILE, 3470, prev_spore->cell_next_spore_index==spore_index);
		prev_spore->cell_next_spore_index = spore->cell_next_spore_index;
	}
	else
	{
		match_assert(THIS_FILE, 3475, cell->first_spore_index==spore_index);
		cell->first_spore_index = spore->cell_next_spore_index;
	}

	spore->cell_next_spore_index = NONE;
	spore->cell_prev_spore_index = NONE;
	SET_BIT(spore->flags, _spore_in_cell_bit, false);
}

static void cells_delete_unused(void)
{
	c_data_iterator<cell_datum> iterator;

	iterator.begin(colony_globals->cells);
	while (iterator.next())
	{
		cell_datum *cell = iterator.get_datum();

		if (cell->spore_count == 0)
		{
			cell_delete(iterator.get_index());
		}
	}
}

static void cell_delete(long cell_index)
{
	cell_datum *cell = DATUM_GET(colony_globals->cells, cell_index, cell_datum);

	match_assert(THIS_FILE, 3286, cell->spore_count==0);
	match_assert(THIS_FILE, 3287, cell->first_spore_index==NONE);

	{
		unsigned long hash_value = cell_hash(cell->coordinates);
		unsigned long hash_index = hash_value % k_maximum_cell_buckets_per_map;
		long *next_cell_pointer;
		long *previous_cell_pointer;

		match_assert(THIS_FILE, 3296, hash_index>=0 && hash_index<k_maximum_cell_buckets_per_map);

		next_cell_pointer = &colony_globals->cell_buckets[hash_index];
		previous_cell_pointer = NULL;
		while (*next_cell_pointer != cell_index)
		{
			cell_datum *next_cell = DATUM_GET(colony_globals->cells, *next_cell_pointer, cell_datum);

			previous_cell_pointer = next_cell_pointer;
			next_cell_pointer = &next_cell->next_cell_index;
		}
		match_assert(THIS_FILE, 3310, *next_cell_pointer==cell_index);

		*next_cell_pointer = cell->next_cell_index;
	}

	datum_delete(colony_globals->cells, cell_index);
}

static long colonized_object_new(long object_index, long colony_index)
{
	object_datum *object = (object_datum *)object_get_and_verify_type(object_index, NONE);
	long colonized_object_index = NONE;

	match_assert(THIS_FILE, 3515, colony_globals);
	match_assert(THIS_FILE, 3516, object_index!=NONE);
	match_assert(THIS_FILE, 3519, colonized_object_find(object_index)==NONE);

	if (TEST_BIT(_object_mask_biped, object->object.object_identifier.get_type()))
	{
		colonized_object_index = datum_new(colony_globals->colonized_objects);
		if (colonized_object_index != NONE)
		{
			colonized_object_datum *colonized_object = DATUM_GET(colony_globals->colonized_objects, colonized_object_index, colonized_object_datum);

			colonized_object->spore_count = 0;
			colonized_object->object_index = object_index;
			colonized_object->colony_index = colony_index;
		}
	}

	return colonized_object_index;
}

static long colonized_object_find(long object_index)
{
	long colonized_object_index = NONE;
	c_data_iterator<colonized_object_datum> iterator;

	match_assert(THIS_FILE, 3554, colony_globals);

	iterator.begin(colony_globals->colonized_objects);
	while (iterator.next())
	{
		if (iterator.get_datum()->object_index == object_index)
		{
			colonized_object_index = iterator.get_index();
			break;
		}
	}

	return colonized_object_index;
}

static void colonized_objects_update(real delta_time)
{
	c_data_iterator<colonized_object_datum> iterator;

	match_assert(THIS_FILE, 3574, colony_globals);

	iterator.begin(colony_globals->colonized_objects);
	while (iterator.next())
	{
		colonized_object_datum *colonized_object = iterator.get_datum();

		if (colonized_object->unit_count > 0)
		{
			colonized_object->consumed_amount += colonized_object->unit_count * 0.03f * delta_time;
		}

		if (colonized_object->consumed_amount >= 1.0f)
		{
			colony_datum *colony = DATUM_GET(colony_globals->colonies, colonized_object->colony_index, colony_datum);
			c_data_iterator<spore_datum> spore_iterator;

			spore_iterator.begin(colony_globals->spores);
			while (spore_iterator.next())
			{
				spore_datum *spore = spore_iterator.get_datum();

				if (spore->colonized_object_index == iterator.get_index())
				{
					spore->colonized_object_index = NONE;

					if (_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 3604) < 0.7f)
					{
						spore_die(colonized_object->colony_index, spore_iterator.get_index());
					}
					else
					{
						SET_FLAG(spore->flags, _spore_anchored_bit, false);
						SET_FLAG(spore->flags, _spore_biomass_bit, false);
						spore->midair_chain_count = 1;
					}
				}
			}

			colonized_object->spore_count = 0;
			colonized_object->biomass_spore_count = 0;

			colony->unit_count += 3;
			colony->available_unit_count += colonized_object->unit_count + 3;

			object_delete(colonized_object->object_index);
			colonized_object_delete(iterator.get_index());
		}
	}
}

static void colonized_object_delete(long colonized_object_index)
{
	colonized_object_datum *colonized_object = DATUM_GET(colony_globals->colonized_objects, colonized_object_index, colonized_object_datum);

	match_assert(THIS_FILE, 3542, colonized_object->spore_count==0);

	datum_delete(colony_globals->colonized_objects, colonized_object_index);
}

static long floater_new(long definition_index, word flags, real_point3d const *position, real_vector3d const *velocity)
{
	long floater_index;

	match_assert(THIS_FILE, 3646, colony_globals);
	match_assert(THIS_FILE, 3647, position);
	match_assert(THIS_FILE, 3648, velocity);

	floater_index = datum_new(colony_globals->floaters);
	if (floater_index != NONE)
	{
		floater_datum *floater = DATUM_GET(colony_globals->floaters, floater_index, floater_datum);

		floater->definition_index = definition_index;
		floater->flags = flags;
		floater->position = *position;
		floater->velocity = *velocity;

		if (TEST_BIT(floater->flags, _floater_spore_pod_bit))
		{
			floater->radius = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3662, 0.1f, 0.16f);
			floater->lifetime = 0.0f;
		}
		else if (TEST_BIT(floater->flags, _floater_short_lived_bit))
		{
			floater->radius = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3667, 0.05f, 0.07f);
			floater->lifetime = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3668, 0.3f, 0.5f);
		}
		else
		{
			floater->radius = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3672, 0.07f, 0.1f);
			floater->lifetime = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3673, 0.45f, 0.75f);
		}
	}

	return floater_index;
}

static void floaters_update(real delta_time)
{
	c_data_iterator<floater_datum> iterator;

	match_assert(THIS_FILE, 3694, colony_globals);

	iterator.begin(colony_globals->floaters);
	while (iterator.next())
	{
		floater_datum *floater = iterator.get_datum();
		collision_result collision;
		real_vector3d delta_p;
		bool deleted = false;

		if (floater->lifetime != 0.0f)
		{
			floater->lifetime -= delta_time;
			if (floater->lifetime <= 0.0f)
			{
				floater_delete(iterator.get_index());
				deleted = true;
			}
		}

		if (!deleted)
		{
			scale_vector3d(&floater->velocity, delta_time, &delta_p);
			if (collision_test_vector(_collision_test_for_colonies_flags, &floater->position, &delta_p, NONE, NONE, &collision))
			{
				if (TEST_BIT(floater->flags, _floater_spore_pod_bit))
				{
					for (long burst_index = 0; burst_index < 20; burst_index++)
					{
						real_vector3d debris_velocity;

						_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 3730, &debris_velocity);
						scale_vector3d(&debris_velocity, _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3731, 0.7f, 1.0f), &debris_velocity);
						floater_new(floater->definition_index, FLAG(_floater_short_lived_bit), &collision.point, &debris_velocity);
					}

					colony_new(floater->definition_index, &collision.point, 1.0f);
				}

				if (TEST_BIT(floater->flags, _floater_delete_on_collision_bit))
				{
					floater_delete(iterator.get_index());
					deleted = true;
				}
				else
				{
					real elasticity = 0.5f;
					real normal_velocity = dot_product3d(&floater->velocity, &collision.plane.n);

					floater->position = collision.point;
					point_from_line3d((real_point3d *)&floater->velocity, &collision.plane.n, -normal_velocity * (1.0f + elasticity), (real_point3d *)&floater->velocity);

					scale_vector3d(&floater->velocity, (1.0f - collision.t) * delta_time, &delta_p);
					if (collision_test_vector(_collision_test_for_colony_floater_slide_flags, &floater->position, &delta_p, NONE, NONE, &collision))
					{
						/* stuck in a corner: try again next time */
					}
					else
					{
						floater->position = collision.point;
					}
				}
			}
			else
			{
				floater->position = collision.point;
			}
		}

		if (!deleted)
		{
			if (TEST_BIT(floater->flags, _floater_ignore_gravity_bit))
			{
				/* keeps its velocity */
			}
			else
			{
				point_from_line3d((real_point3d *)&floater->velocity, global_down3d, global_gravity_get() * delta_time, (real_point3d *)&floater->velocity);
			}
		}
	}
}

static void floater_delete(long floater_index)
{
	match_assert(THIS_FILE, 3683, colony_globals);

	datum_delete(colony_globals->floaters, floater_index);
}

static void floater_render(long floater_index)
{
	floater_datum *floater = DATUM_GET(colony_globals->floaters, floater_index, floater_datum);

	if (false)
	{
		render_debug_sphere(false, &floater->position, floater->radius, global_real_argb_red);
	}

	rasterizer_widget_submit(NONE, floater_index, &floater->position, floater_render_immediate, "colony floater");
}

static void floater_render_immediate(long object_index, long widget_index)
{
	long floater_index = widget_index;
	floater_datum *floater = DATUM_GET(colony_globals->floaters, floater_index, floater_datum);

	if (colony_render_begin(floater->definition_index))
	{
		unsigned long random_seed = floater_index;
		real_vector3d floater_size;
		real brightness;

		floater_size.i = floater_size.j = floater_size.k = floater->radius;
		if (floater->lifetime == 0.0f)
		{
			brightness = 1.0f;
		}
		else
		{
			brightness = linear_ramp_pinned(floater->lifetime, 0.0f, 0.0f, 0.5f, 0.6f);
		}

		colony_render_ball(&random_seed, &floater->position, NULL, &floater_size, brightness);
	}

	colony_render_end();
}
