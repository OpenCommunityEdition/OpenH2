/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_profile.h"
#include "ai/props.h"
#include "ai/swarms.h"
#include "camera/observer.h"
#include "creatures/creatures.h"
#include "cseries/async.h"
#include "interface/interface.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render_debug.h"
#include "text/draw_string.h"
#include "units/units.h"

/* the original reads some header that brings this one: with its type aligned to 16 cl passes no parameter of a static function in ebx. Which header it was is not known */
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "..\\ai\\ai_profile.cpp"

enum
{
	AI_PROFILE_STRING_LENGTH = 2048
};

/* ---------- types */

struct ai_meter_definition
{
	short meter_id;
	short (*value_callback)(void);
};

/* ---------- prototypes */

static long count_actors(bool active_only);
static void ai_profile_draw_string(char const *string, short tab_count, short const *tabs, real_argb_color const *color);
static void ai_profile_render_spray(void);
static short ai_meter_actor(void);
static short ai_meter_unit(void);
static short ai_meter_prop(void);
static short ai_meter_swarm_cache(void);
static short ai_meter_swarm_actor(void);
static void ai_profile_show_actors(void);
static void ai_profile_show_swarms(void);
static void ai_profile_show_prop_types(void);
static void ai_profile_show_line_of_sight(void);
static void ai_profile_show_paths(void);

/* ---------- globals */

char profilestring[AI_PROFILE_STRING_LENGTH];
short global_ai_profile_draw_string_position;
ai_profile_state ai_profile;

ai_meter_definition global_ai_meter_definitions[] =
{
	{ _ai_meter_encounter_active, NULL },
	{ _ai_meter_actor, ai_meter_actor },
	{ _ai_meter_actor_active, NULL },
	{ _ai_meter_actor_non_dormant, NULL },
	{ _ai_meter_unit, ai_meter_unit },
	{ _ai_meter_unit_active, NULL },
	{ _ai_meter_unit_non_dormant, NULL },
	{ _ai_meter_prop, ai_meter_prop },
	{ _ai_meter_prop_acknowledged_body, NULL },
	{ _ai_meter_prop_orphaned_body, NULL },
	{ _ai_meter_prop_unacknowledged_body, NULL },
	{ _ai_meter_prop_acknowledged_enemy, NULL },
	{ _ai_meter_prop_orphaned_enemy, NULL },
	{ _ai_meter_prop_unacknowledged_enemy, NULL },
	{ _ai_meter_prop_acknowledged_friend, NULL },
	{ _ai_meter_prop_orphaned_friend, NULL },
	{ _ai_meter_prop_unacknowledged_friend, NULL },
	{ _ai_meter_swarm_actor, ai_meter_swarm_actor },
	{ _ai_meter_swarm_cache, ai_meter_swarm_cache },
	{ _ai_meter_collision_vector, NULL },
	{ _ai_meter_line_of_sight, NULL },
	{ _ai_meter_line_of_fire, NULL },
	{ _ai_meter_path_flood, NULL },
	{ _ai_meter_path_find, NULL },
	{ _ai_meter_action_change, NULL },
	{ _ai_meter_firing_point_eval, NULL }
};

/* ---------- code */

void ai_profile_initialize(void)
{
	csmemset(&ai_profile, 0, sizeof(ai_profile));
	ai_profile.show = true;
}

void ai_profile_dispose(void)
{
}

void ai_profile_initialize_for_new_map(void)
{
	csmemset(ai_profile.meters, 0, sizeof(ai_profile.meters));
}

void ai_profile_dispose_from_old_map(void)
{
}

void ai_profile_update(void)
{
	match_assert(THIS_FILE, 135, NUMBEROF(global_ai_meter_definitions) == NUMBER_OF_AI_METERS);

	for (short index = 0; index < NUMBER_OF_AI_METERS; index++)
	{
		ai_meter_definition const *definition = &global_ai_meter_definitions[index];
		ai_meter *meter = &ai_profile.meters[index];

		match_assert(THIS_FILE, 142, definition->meter_id == index);

		if (definition->value_callback != NULL)
		{
			meter->current_count = definition->value_callback();
		}

		meter->last_count = meter->current_count;
		meter->current_count = 0;

		match_assert(THIS_FILE, 153, (meter->history_next_index >= 0) && (meter->history_next_index < AI_METER_HISTORY_TICKS));

		if (meter->history_next_index < meter->history_max_index)
		{
			meter->average_total -= meter->history_count[meter->history_next_index];
		}

		meter->history_count[meter->history_next_index] = meter->last_count;
		meter->history_next_index += 1;
		meter->history_max_index = MAX(meter->history_max_index, meter->history_next_index);
		meter->history_next_index %= AI_METER_HISTORY_TICKS;
		meter->average_count = (real)meter->average_total / (real)meter->history_max_index;
	}
}

static void ai_profile_draw_string(char const *string, short tab_count, short const *tabs, real_argb_color const *color)
{
	rectangle2d bounds;
	point2d cursor;

	bounds.x0 = 0;
	bounds.y0 = global_ai_profile_draw_string_position;
	bounds.x1 = SHORT_MAX;
	bounds.y1 = SHORT_MAX;

	if (color == NULL)
	{
		color = global_real_argb_white;
	}

	interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
	draw_string_set_color(color);
	draw_string_set_tab_stops(tabs, tab_count);
	rasterizer_draw_string(&bounds, NULL, &cursor, 0, string);
	draw_string_reset_state();

	if (async_usable())
	{
		global_ai_profile_draw_string_position -= cursor.y - bounds.y0;
	}
}

void ai_profile_render(void)
{
	rectangle2d bounds;

	rasterizer_get_screen_bounds(&bounds);
	global_ai_profile_draw_string_position = bounds.y1 - 20;
	ai_profile_render_spray();

	if (ai_profile.show)
	{
		if (ai_profile.show_prop_types)
		{
			ai_profile_show_prop_types();
		}

		if (ai_profile.show_line_of_sight)
		{
			ai_profile_show_line_of_sight();
		}

		if (ai_profile.show_paths)
		{
			ai_profile_show_paths();
		}

		if (ai_profile.show_swarms)
		{
			ai_profile_show_swarms();
		}

		if (ai_profile.show_actors)
		{
			ai_profile_show_actors();
		}
	}
}

void ai_profile_display(char *textbuffer, long textbuffer_size)
{
	long active_actor_count = count_actors(true);
	long actor_count = count_actors(false);

	csnzappendf(textbuffer, textbuffer_size, "%d/%d actors|n", active_actor_count, actor_count);
}

static long count_actors(bool active_only)
{
	long actor_count = 0;
	byte flags = active_only ? FLAG(_object_header_active_bit) : 0;
	c_object_iterator<unit_datum> iterator;

	iterator.begin(_object_mask_biped, flags);

	while (iterator.next())
	{
		unit_datum const *biped = iterator.get_datum();

		if (biped->unit.actor_index != NONE && biped->object.body_vitality >= 0.0f)
		{
			actor_count++;
		}
	}

	return actor_count;
}

short ai_profile_change_render_spray(void)
{
	static char const *spray_mode_names[] =
	{
		"none",
		"actions",
		"activation status"
	};

	match_assert(THIS_FILE, 266, NUMBEROF(spray_mode_names) == NUMBER_OF_AI_PROFILE_RENDER_SPRAY_MODES);

	ai_profile.render_spray_mode = (ai_profile.render_spray_mode + 1) % NUMBER_OF_AI_PROFILE_RENDER_SPRAY_MODES;
	console_printf("AI line-spray: %s", spray_mode_names[ai_profile.render_spray_mode]);

	return ai_profile.render_spray_mode;
}

static void ai_profile_render_spray(void)
{
	s_observer_result const *camera = observer_get_camera(0);

	if (ai_profile.render_spray_mode > _ai_profile_render_spray_none && camera != NULL)
	{
		bool render_active_only = true;
		actor_iterator iterator;
		real_point3d from_point;

		switch (ai_profile.render_spray_mode)
		{
		case _ai_profile_render_spray_activation:
			render_active_only = false;
			break;
		}

		point_from_line3d(&camera->position, &camera->forward, 0.05f, &from_point);
		actor_iterator_new(&iterator, render_active_only);

		while (actor_iterator_next(&iterator) != NULL)
		{
			actor_datum const *actor = DATUM_GET(actor_data, iterator.index, actor_datum const);
			real_argb_color const *color = NULL;

			switch (ai_profile.render_spray_mode)
			{
			case _ai_profile_render_spray_actions:
				color = global_real_argb_black;
				break;

			case _ai_profile_render_spray_activation:
				color = actor_activation_debug_color(iterator.index);
				break;
			}

			if (color != NULL)
			{
				if (actor->meta.swarm)
				{
					if (actor->meta.swarm_index != 0) /* not NONE: a bug of the original */
					{
						swarm_creature_iterator creature_iterator;
						creature_datum const *creature;

						swarm_creature_iterator_new(actor->meta.swarm_index, &creature_iterator);

						while ((creature = swarm_creature_iterator_next(&creature_iterator)) != NULL)
						{
							real_point3d head_position;

							creature_get_head_position(creature_iterator.creature_index, &head_position);
							render_debug_line(true, &from_point, &head_position, color);
						}
					}
				}
				else
				{
					render_debug_line(true, &from_point, &actor->input.position.head_position, color);
				}
			}
		}
	}
}

static short ai_meter_actor(void)
{
	return (short)actor_data->actual_count;
}

static short ai_meter_unit(void)
{
	actor_iterator iterator;
	actor_datum const *actor;
	short count = 0;

	actor_iterator_new(&iterator, false);

	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.swarm_index != NONE)
		{
			swarm_datum const *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum const);

			count += swarm->member_count;
		}
		else
		{
			count += 1;
		}
	}

	return count;
}

static short ai_meter_prop(void)
{
	return (short)prop_data->actual_count;
}

static short ai_meter_swarm_cache(void)
{
	return (short)swarm_data->actual_count;
}

static short ai_meter_swarm_actor(void)
{
	actor_iterator iterator;
	actor_datum const *actor;
	short count = 0;

	actor_iterator_new(&iterator, false);

	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		count += actor->meta.swarm;
	}

	return count;
}

static void ai_profile_show_actors(void)
{
	short const tabs[2] = { 150, 300 };

	csnzprintf(
		profilestring,
		NUMBEROF(profilestring),
		"actors %d/%d/%d|units %d/%d%d",
		ai_profile.meters[_ai_meter_actor_non_dormant].last_count,
		ai_profile.meters[_ai_meter_actor_active].last_count,
		ai_profile.meters[_ai_meter_actor].last_count,
		ai_profile.meters[_ai_meter_unit_non_dormant].last_count,
		ai_profile.meters[_ai_meter_unit_active].last_count,
		ai_profile.meters[_ai_meter_unit].last_count);
	ai_profile_draw_string(profilestring, 2, tabs, global_real_argb_white);
}

static void ai_profile_show_swarms(void)
{
	short const tabs[1] = { 150 };

	csnzprintf(
		profilestring,
		NUMBEROF(profilestring),
		"swarms %d/%d/%d",
		ai_profile.meters[_ai_meter_swarm_cache].last_count,
		ai_profile.meters[_ai_meter_swarm_actor].last_count,
		k_maximum_swarms_per_map);
	ai_profile_draw_string(profilestring, 1, tabs, global_real_argb_white);
}

static void ai_profile_show_prop_types(void)
{
	short const tabs[3] = { 150, 300, 450 };

	csnzprintf(
		profilestring,
		NUMBEROF(profilestring),
		"props a/o/u:|tenemy %d/%d/%d|tfriend %d/%d/%d|tdead %d/%d/%d",
		ai_profile.meters[_ai_meter_prop_acknowledged_enemy].last_count,
		ai_profile.meters[_ai_meter_prop_orphaned_enemy].last_count,
		ai_profile.meters[_ai_meter_prop_unacknowledged_enemy].last_count,
		ai_profile.meters[_ai_meter_prop_acknowledged_friend].last_count,
		ai_profile.meters[_ai_meter_prop_orphaned_friend].last_count,
		ai_profile.meters[_ai_meter_prop_unacknowledged_friend].last_count,
		ai_profile.meters[_ai_meter_prop_acknowledged_body].last_count,
		ai_profile.meters[_ai_meter_prop_orphaned_body].last_count,
		ai_profile.meters[_ai_meter_prop_unacknowledged_body].last_count);
	ai_profile_draw_string(profilestring, 3, tabs, global_real_argb_white);
}

static void ai_profile_show_line_of_sight(void)
{
	short const tabs[3] = { 150, 300, 450 };

	csnzprintf(
		profilestring,
		NUMBEROF(profilestring),
		"collisions %d|tlineofsight %d|tlineoffire %d|tfiringpoint %d",
		ai_profile.meters[_ai_meter_collision_vector].last_count,
		ai_profile.meters[_ai_meter_line_of_sight].last_count,
		ai_profile.meters[_ai_meter_line_of_fire].last_count,
		ai_profile.meters[_ai_meter_firing_point_eval].last_count);
	ai_profile_draw_string(profilestring, 3, tabs, global_real_argb_white);
}

static void ai_profile_show_paths(void)
{
	short const tabs[3] = { 150, 300, 450 };

	csnzprintf(
		profilestring,
		NUMBEROF(profilestring),
		"path_flood %d|tpath_find %d|taction_change %d",
		ai_profile.meters[_ai_meter_path_flood].last_count,
		ai_profile.meters[_ai_meter_path_find].last_count,
		ai_profile.meters[_ai_meter_action_change].last_count);
	ai_profile_draw_string(profilestring, 3, tabs, global_real_argb_white);
}
