#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_profile.cpp"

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

long count_actors(bool active_only);
short ai_meter_actor(void);
short ai_meter_unit(void);
short ai_meter_prop(void);
short ai_meter_swarm_cache(void);
short ai_meter_swarm_actor(void);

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

void ai_profile_display(char *textbuffer, long textbuffer_size)
{
	long active_actor_count = count_actors(true);
	long actor_count = count_actors(false);

	csnzappendf(textbuffer, textbuffer_size, "%d/%d actors|n", active_actor_count, actor_count);
}

long count_actors(bool active_only)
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

short ai_meter_unit(void)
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

short ai_meter_swarm_actor(void)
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
