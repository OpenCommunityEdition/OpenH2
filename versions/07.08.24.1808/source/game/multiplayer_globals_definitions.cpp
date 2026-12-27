/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_definitions.h"
#include "game/multiplayer_event_definitions.h"
#include "items/item_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* The name of this file is inferred. */

/* ---------- constants */

enum
{
	k_maximum_status_response_count = 32,

	/* the zones that the game does not know are kept, too */
	k_number_of_stored_dynamic_spawn_zones = 32
};

/* ---------- types */

struct s_multiplayer_runtime_globals_definition_v1
{
	tag_reference flag;
	tag_reference ball;
	tag_reference default_biped;
	tag_reference flag_shader;
	tag_reference hill_shader;
	tag_block weapons;                            /* tag_reference */
	tag_block vehicles;                           /* tag_reference */
	tag_reference multiplayer_text;
	tag_block multiplayer_sounds;                 /* tag_reference */
	tag_block general_events;                     /* s_multiplayer_event_response_definition */
	tag_block slayer_events;                      /* s_multiplayer_event_response_definition */
	tag_block ctf_events;                         /* s_multiplayer_event_response_definition */
	tag_block oddball_events;                     /* s_multiplayer_event_response_definition */
	tag_block race_events;                        /* s_multiplayer_event_response_definition */
	tag_block king_events;                        /* s_multiplayer_event_response_definition */
	tag_reference default_item_collections[2];
	long default_frag_grenade_count;
	long default_plasma_grenade_count;
	real dynamic_spawn_upper_height;
	real dynamic_spawn_lower_height;
	long unused1[10];
	s_dynamic_spawn_zone_definition dynamic_spawn_zones[k_number_of_stored_dynamic_spawn_zones];
	long unused2[12];
};

/* ---------- prototypes */

static bool convert_multiplayer_runtime_globals_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

extern tag_reference_definition global_sound_reference;
extern tag_block_definition g_null_block;

extern tag_reference_definition global_new_hud_definition_reference;

extern tag_reference_definition global_shader_reference;

TAG_REFERENCE_DEFINITION(item_reference, 'item');

extern tag_reference_definition global_damage_reference;

extern tag_reference_definition global_equipment_reference;

extern tag_reference_definition global_effect_reference;

extern tag_reference_definition global_multilingual_unicode_string_list_reference;

TAG_REFERENCE_DEFINITION(any_tag_reference, NONE);

extern tag_reference_definition global_bitmap_reference;

TAG_BLOCK(multiplayer_color_block, 32, sizeof(real_rgb_color), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	FIELD_TERMINATOR
};

TAG_BLOCK(multiplayer_universal_block, 1, sizeof(s_multiplayer_universal_globals_definition), NULL, NULL, NULL)
{
	{ _field_tag_reference, "random player names", &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, "team names", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "team colors", &multiplayer_color_block },
	{ _field_tag_reference, "multiplayer text", &global_multilingual_unicode_string_list_reference },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(vehicle_reference, VEHICLE_DEFINITION_TAG);

TAG_BLOCK(vehicles_block, 20, sizeof(struct tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "vehicle^", &vehicle_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapons_block, 20, sizeof(struct tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &item_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(grenade_block, 20, sizeof(struct tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &global_equipment_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(powerup_block, 20, sizeof(struct tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "weapon^", &global_equipment_reference },
	FIELD_TERMINATOR
};

static tag_field grenade_and_powerup_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field grenade_and_powerup_fields_v2[] =
{
	{ _field_block, "grenades", &grenade_block },
	{ _field_block, "powerups", &powerup_block },
	FIELD_TERMINATOR
};

static tag_field_set grenade_and_powerup_struct_block_field_sets[] =
{
	TAG_FIELD_SET(grenade_and_powerup_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(grenade_and_powerup_fields_v2, 0, NULL, sizeof(struct tag_block)*2)
};

static TAG_BLOCK_WITH_FIELD_SETS(grenade_and_powerup_struct_block, "grenade_and_powerup_struct", 1, grenade_and_powerup_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition grenade_and_powerup_struct = { "grenade_and_powerup_struct", 'gapu', "", &grenade_and_powerup_struct_block };

TAG_BLOCK(multiplayer_constants_block, 1, sizeof(struct s_multiplayer_constants), NULL, NULL, NULL)
{
	{ _field_real, "maximum random spawn bias" },
	{ _field_real, "teleporter recharge time:seconds" },
	{ _field_real, "grenade danger weight" },
	{ _field_real, "grenade danger inner radius" },
	{ _field_real, "grenade danger outer radius" },
	{ _field_real, "grenade danger lead time:seconds" },
	{ _field_real, "vehicle danger min speed:wu/sec" },
	{ _field_real, "vehicle danger weight" },
	{ _field_real, "vehicle danger radius" },
	{ _field_real, "vehicle danger lead time:seconds" },
	{ _field_real, "vehicle nearby player dist#how nearby a player is to count a vehicle as 'occupied'" },
	FIELD_PAD(84),
	FIELD_PAD(32),
	FIELD_PAD(32),
	{ _field_tag_reference, "hill shader", &global_shader_reference },
	FIELD_PAD(16),
	{ _field_real, "flag reset stop distance" },
	{ _field_tag_reference, "bomb explode effect", &global_effect_reference },
	{ _field_tag_reference, "bomb explode dmg effect", &global_damage_reference },
	{ _field_tag_reference, "bomb defuse effect", &global_effect_reference },
	{ _field_string_id, "bomb defusal string" },
	{ _field_string_id, "blocked teleporter string" },
	FIELD_PAD(4),
	FIELD_PAD(32),
	FIELD_PAD(32),
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_ENUM(game_engine_status_response_state_enum, 28)
{
	"waiting for space to clear",
	"observing",
	"respawning soon",
	"sitting out",
	"out of lives",
	"playing (winning)",
	"playing (tied)",
	"playing (losing)",
	"game over (won)",
	"game over (tied)",
	"game over (lost)",
	"you have flag",
	"enemy has flag",
	"flag not home",
	"carrying oddball",
	"you are juggy",
	"you control hill",
	"switching sides soon",
	"player recently started",
	"you have bomb",
	"flag contested",
	"bomb contested",
	"limited lives left (multiple)",
	"limited lives left (single)",
	"limited lives left (final)",
	"playing (winning, unlimited)",
	"playing (tied, unlimited)",
	"playing (losing, unlimited)"
};

TAG_FLAGS(game_engine_status_response_flags, 1)
{
	"unused"
};

TAG_BLOCK(game_engine_status_response_block, k_maximum_status_response_count, sizeof(struct s_game_engine_status_response), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &game_engine_status_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "state^", &game_engine_status_response_state_enum },
	FIELD_PAD(2),
	{ _field_string_id, "ffa message" },
	{ _field_string_id, "team message" },
	{ _field_tag_reference, "", &any_tag_reference },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(unit_reference, UNIT_DEFINITION_TAG);

TAG_BLOCK(sounds_block, 60, sizeof(struct tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &global_sound_reference },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(item_collection_reference, ITEM_COLLECTION_DEFINITION_TAG);

static tag_field multiplayer_runtime_global_fields_v1[] =
{
	{ _field_tag_reference, "flag", &item_reference },
	{ _field_tag_reference, "ball", &item_reference },
	{ _field_tag_reference, "unit", &unit_reference },
	{ _field_tag_reference, "flag shader", &global_shader_reference },
	{ _field_tag_reference, "hill shader", &global_shader_reference },
	{ _field_block, "weapons", &weapons_block },
	{ _field_block, "vehicles", &vehicles_block },
	{ _field_tag_reference, "in game text", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "sounds", &sounds_block },
	{ _field_block, "general events", &game_engine_general_event_block },
	{ _field_block, "slayer events", &game_engine_slayer_event_block },
	{ _field_block, "ctf events", &game_engine_ctf_event_block },
	{ _field_block, "oddball events", &game_engine_oddball_event_block },
	FIELD_PAD(12),
	{ _field_block, "king events", &game_engine_king_event_block },
	{ _field_tag_reference, "default item collection 1", &item_collection_reference },
	{ _field_tag_reference, "default item collection 2", &item_collection_reference },
	{ _field_long_integer, "default frag grenade count" },
	{ _field_long_integer, "default plasma grenade count" },
	FIELD_EXPLANATION("dynamic spawn zones", ""),
	{ _field_real, "dynamic zone upper height" },
	{ _field_real, "dynamic zone lower height" },
	FIELD_PAD(40),
	FIELD_EXPLANATION("enemy", ""),
	{ _field_real, "enemy inner radius" },
	{ _field_real, "enemy outer radius" },
	{ _field_real, "enemy weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("friend", ""),
	{ _field_real, "friend inner radius" },
	{ _field_real, "friend outer radius" },
	{ _field_real, "friend weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("enemy vehicle", ""),
	{ _field_real, "enemy vehicle inner radius" },
	{ _field_real, "enemy vehicle outer radius" },
	{ _field_real, "enemy vehicle weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("friendly vehicle", ""),
	{ _field_real, "friendly vehicle inner radius" },
	{ _field_real, "friendly vehicle outer radius" },
	{ _field_real, "friendly vehicle weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("empty vehicle", ""),
	{ _field_real, "empty vehicle inner radius" },
	{ _field_real, "empty vehicle outer radius" },
	{ _field_real, "empty vehicle weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("oddball inclusion", ""),
	{ _field_real, "oddball inclusion inner radius" },
	{ _field_real, "oddball inclusion outer radius" },
	{ _field_real, "oddball inclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("oddball exclusion", ""),
	{ _field_real, "oddball exclusion inner radius" },
	{ _field_real, "oddball exclusion outer radius" },
	{ _field_real, "oddball exclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("hill inclusion", ""),
	{ _field_real, "hill inclusion inner radius" },
	{ _field_real, "hill inclusion outer radius" },
	{ _field_real, "hill inclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("hill exclusion", ""),
	{ _field_real, "hill exclusion inner radius" },
	{ _field_real, "hill exclusion outer radius" },
	{ _field_real, "hill exclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("last race flag", ""),
	{ _field_real, "last race flag inner radius" },
	{ _field_real, "last race flag outer radius" },
	{ _field_real, "last race flag weight" },
	FIELD_PAD(16),
	FIELD_PAD(616),
	FIELD_PAD(48),
	FIELD_TERMINATOR
};

static tag_field multiplayer_runtime_global_fields_v2[] =
{
	{ _field_tag_reference, "flag", &item_reference },
	{ _field_tag_reference, "ball", &item_reference },
	{ _field_tag_reference, "unit", &unit_reference },
	{ _field_tag_reference, "flag shader", &global_shader_reference },
	{ _field_tag_reference, "hill shader", &global_shader_reference },
	{ _field_tag_reference, "head", &item_reference },
	{ _field_tag_reference, "juggernaut powerup", &item_reference },
	{ _field_tag_reference, "da bomb", &item_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	{ _field_block, "weapons", &weapons_block },
	{ _field_block, "vehicles", &vehicles_block },
	{ _field_struct, "arr!", &grenade_and_powerup_struct },
	{ _field_tag_reference, "in game text", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "sounds", &sounds_block },
	{ _field_block, "general events", &game_engine_general_event_block },
	{ _field_block, "flavor events", &game_engine_flavor_event_block },
	{ _field_block, "slayer events", &game_engine_slayer_event_block },
	{ _field_block, "ctf events", &game_engine_ctf_event_block },
	{ _field_block, "oddball events", &game_engine_oddball_event_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "king events", &game_engine_king_event_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "juggernaut events", &game_engine_juggernaut_event_block },
	{ _field_block, "territories events", &game_engine_territories_event_block },
	{ _field_block, "invasion events", &game_engine_assault_event_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "", &g_null_block },
	{ _field_tag_reference, "default item collection 1", &item_collection_reference },
	{ _field_tag_reference, "default item collection 2", &item_collection_reference },
	{ _field_long_integer, "default frag grenade count" },
	{ _field_long_integer, "default plasma grenade count" },
	FIELD_PAD(40),
	FIELD_EXPLANATION("dynamic spawn zones", ""),
	{ _field_real, "dynamic zone upper height" },
	{ _field_real, "dynamic zone lower height" },
	FIELD_PAD(40),
	FIELD_EXPLANATION("enemy", ""),
	{ _field_real, "enemy inner radius" },
	{ _field_real, "enemy outer radius" },
	{ _field_real, "enemy weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("friend", ""),
	{ _field_real, "friend inner radius" },
	{ _field_real, "friend outer radius" },
	{ _field_real, "friend weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("enemy vehicle", ""),
	{ _field_real, "enemy vehicle inner radius" },
	{ _field_real, "enemy vehicle outer radius" },
	{ _field_real, "enemy vehicle weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("friendly vehicle", ""),
	{ _field_real, "friendly vehicle inner radius" },
	{ _field_real, "friendly vehicle outer radius" },
	{ _field_real, "friendly vehicle weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("empty vehicle", ""),
	{ _field_real, "empty vehicle inner radius" },
	{ _field_real, "empty vehicle outer radius" },
	{ _field_real, "empty vehicle weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("oddball inclusion", ""),
	{ _field_real, "oddball inclusion inner radius" },
	{ _field_real, "oddball inclusion outer radius" },
	{ _field_real, "oddball inclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("oddball exclusion", ""),
	{ _field_real, "oddball exclusion inner radius" },
	{ _field_real, "oddball exclusion outer radius" },
	{ _field_real, "oddball exclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("hill inclusion", ""),
	{ _field_real, "hill inclusion inner radius" },
	{ _field_real, "hill inclusion outer radius" },
	{ _field_real, "hill inclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("hill exclusion", ""),
	{ _field_real, "hill exclusion inner radius" },
	{ _field_real, "hill exclusion outer radius" },
	{ _field_real, "hill exclusion weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("last race flag", ""),
	{ _field_real, "last race flag inner radius" },
	{ _field_real, "last race flag outer radius" },
	{ _field_real, "last race flag weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("dead ally", ""),
	{ _field_real, "dead ally inner radius" },
	{ _field_real, "dead ally outer radius" },
	{ _field_real, "dead ally weight" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("controlled territory", ""),
	{ _field_real, "controlled territory inner radius" },
	{ _field_real, "controlled territory outer radius" },
	{ _field_real, "controlled territory weight" },
	FIELD_PAD(16),
	FIELD_PAD(560),
	FIELD_PAD(48),
	{ _field_block, "multiplayer constants", &multiplayer_constants_block },
	{ _field_block, "state responses", &game_engine_status_response_block },
	{ _field_tag_reference, "scoreboard hud definition", &global_new_hud_definition_reference },
	{ _field_tag_reference, "scoreboard emblem shader", &global_shader_reference },
	{ _field_tag_reference, "scoreboard emblem bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "scoreboard dead emblem shader", &global_shader_reference },
	{ _field_tag_reference, "scoreboard dead emblem bitmap", &global_bitmap_reference },
	FIELD_TERMINATOR
};

static tag_field_set multiplayer_runtime_block_field_sets[] =
{
	TAG_FIELD_SET(multiplayer_runtime_global_fields_v1, 0, convert_multiplayer_runtime_globals_v1, sizeof(s_multiplayer_runtime_globals_definition_v1)),
	TAG_FIELD_SET(multiplayer_runtime_global_fields_v2, 0, NULL, sizeof(s_multiplayer_runtime_globals_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(multiplayer_runtime_block, "multiplayer_runtime_block", 1, multiplayer_runtime_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP(multiplayer_globals, MULTIPLAYER_GLOBALS_DEFINITION_TAG, 1, sizeof(s_multiplayer_globals_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_block, "universal", &multiplayer_universal_block },
	{ _field_block, "runtime", &multiplayer_runtime_block },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool convert_multiplayer_runtime_globals_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_multiplayer_runtime_globals_definition_v1 *old_globals = (s_multiplayer_runtime_globals_definition_v1 *)old_elements;
	s_multiplayer_runtime_globals_definition *new_globals = (s_multiplayer_runtime_globals_definition *)new_elements;

	tag_reference_copy(&old_globals->flag, &new_globals->flag);
	tag_reference_copy(&old_globals->ball, &new_globals->ball);
	tag_reference_copy(&old_globals->default_biped, &new_globals->default_biped);
	tag_reference_copy(&old_globals->flag_shader, &new_globals->flag_shader);
	tag_reference_copy(&old_globals->hill_shader, &new_globals->hill_shader);
	tag_block_move(&new_globals->weapons, &old_globals->weapons);
	tag_block_move(&new_globals->vehicles, &old_globals->vehicles);
	tag_reference_copy(&old_globals->multiplayer_text, &new_globals->multiplayer_text);
	tag_block_move(&new_globals->multiplayer_sounds, &old_globals->multiplayer_sounds);
	tag_block_move(&new_globals->general_events, &old_globals->general_events);
	tag_block_move(&new_globals->slayer_events, &old_globals->slayer_events);
	tag_block_move(&new_globals->ctf_events, &old_globals->ctf_events);
	tag_block_move(&new_globals->oddball_events, &old_globals->oddball_events);
	tag_block_move(&new_globals->race_events, &old_globals->race_events);
	tag_block_move(&new_globals->king_events, &old_globals->king_events);

	for (long collection_index = 0; collection_index < (long)NUMBEROF(new_globals->default_item_collections); collection_index++)
	{
		tag_reference_copy(&old_globals->default_item_collections[collection_index], &new_globals->default_item_collections[collection_index]);
	}

	new_globals->default_frag_grenade_count = old_globals->default_frag_grenade_count;
	new_globals->default_plasma_grenade_count = old_globals->default_plasma_grenade_count;
	new_globals->dynamic_spawn_upper_height = old_globals->dynamic_spawn_upper_height;
	new_globals->dynamic_spawn_lower_height = old_globals->dynamic_spawn_lower_height;

	for (long zone_index = 0; zone_index < k_number_of_stored_dynamic_spawn_zones; zone_index++)
	{
		new_globals->dynamic_spawn_zones[zone_index] = old_globals->dynamic_spawn_zones[zone_index];
	}

	return true;
}
