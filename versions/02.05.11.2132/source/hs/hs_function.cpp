/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "bink/bink_playback.h"
#include "cache/geometry_cache.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "devices/devices.h"
#include "effects/player_effects.h"
#include "errors/error_report_render.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_function.h"
#include "hs/hs_library_external.h"
#include "hs/hs_runtime.h"
#include "hs/object_lists.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/hud.h"
#include "interface/hud_messaging.h"
#include "interface/hud_nav_points.h"
#include "interface/hud_unit.h"
#include "interface/hud_weapon.h"
#include "interface/terminal.h"
#include "interface/user_interface.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_screenshot.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "networking/network_game_globals.h"
#include "networking/network_globals.h"
#include "networking/network_utilities.h"
#include "networking/tools/remote_command.h"
#include "objects/damage.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/breakable_surfaces.h"
#include "physics/physics.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shaders/old_shaders.h"
#include "sound/game_sound.h"
#include "sound/sound_classes.h"
#include "sound/platform_sound.h"
#include "sound/sound_manager.h"
#include "structures/structure_lens_flares.h"
#include "tag_files/tag_groups.h"
#include "units/unit_scripting_commands.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define HS_FUNCTION_H "..\\..\\source\\hs\\hs_function.h"

#undef random_range
#undef real_random_range
#define random_range(lower_bound, upper_bound) _random_range(get_global_random_seed_address(), HS_FUNCTION_H, 142, (lower_bound), (upper_bound))
#define real_random_range(lower_bound, upper_bound) _real_random_range(get_global_random_seed_address(), HS_FUNCTION_H, 143, (lower_bound), (upper_bound))

#define HS_C_TYPE(type) HS_C_TYPE_##type

#define HS_C_TYPE__hs_type_boolean bool
#define HS_C_TYPE__hs_type_real real
#define HS_C_TYPE__hs_type_short_integer short
#define HS_C_TYPE__hs_type_long_integer long
#define HS_C_TYPE__hs_type_string char const *
#define HS_C_TYPE__hs_type_script short
#define HS_C_TYPE__hs_type_trigger_volume short
#define HS_C_TYPE__hs_type_cutscene_flag short
#define HS_C_TYPE__hs_type_cutscene_camera_point short
#define HS_C_TYPE__hs_type_cutscene_title short
#define HS_C_TYPE__hs_type_cutscene_recording short
#define HS_C_TYPE__hs_type_device_group short
#define HS_C_TYPE__hs_type_ai long
#define HS_C_TYPE__hs_type_ai_command_list short
#define HS_C_TYPE__hs_type_ai_command_script short
#define HS_C_TYPE__hs_type_ai_behavior short
#define HS_C_TYPE__hs_type_ai_orders short
#define HS_C_TYPE__hs_type_starting_profile short
#define HS_C_TYPE__hs_type_conversation short
#define HS_C_TYPE__hs_type_navpoint short
#define HS_C_TYPE__hs_type_point_ref long
#define HS_C_TYPE__hs_type_style long
#define HS_C_TYPE__hs_type_hud_message short
#define HS_C_TYPE__hs_type_object_list long
#define HS_C_TYPE__hs_type_sound long
#define HS_C_TYPE__hs_type_effect long
#define HS_C_TYPE__hs_type_damage long
#define HS_C_TYPE__hs_type_looping_sound long
#define HS_C_TYPE__hs_type_animation_graph long
#define HS_C_TYPE__hs_type_actor_variant long
#define HS_C_TYPE__hs_type_damage_effect long
#define HS_C_TYPE__hs_type_object_definition long
#define HS_C_TYPE__hs_type_bitmap long
#define HS_C_TYPE__hs_type_enum_game_difficulty short
#define HS_C_TYPE__hs_type_enum_team short
#define HS_C_TYPE__hs_type_enum_actor_type short
#define HS_C_TYPE__hs_type_enum_hud_corner short
#define HS_C_TYPE__hs_type_enum_model_state short
#define HS_C_TYPE__hs_type_object long
#define HS_C_TYPE__hs_type_unit long
#define HS_C_TYPE__hs_type_vehicle long
#define HS_C_TYPE__hs_type_weapon long
#define HS_C_TYPE__hs_type_device long
#define HS_C_TYPE__hs_type_scenery long
#define HS_C_TYPE__hs_type_object_name short
#define HS_C_TYPE__hs_type_unit_name short
#define HS_C_TYPE__hs_type_vehicle_name short
#define HS_C_TYPE__hs_type_weapon_name short
#define HS_C_TYPE__hs_type_device_name short
#define HS_C_TYPE__hs_type_scenery_name short

#define HS_ARGUMENT(type, index) (*(HS_C_TYPE(type) *)&actual_parameters[(index)])

#define HS_EVALUATE_VOID(return_type, function, call) \
static void function##_evaluate( \
	short function_index, \
	long thread_index, \
	bool initialize) \
{ \
	long *actual_parameters = hs_macro_function_evaluate(function_index, thread_index, initialize); \
 \
	if (actual_parameters) \
	{ \
		call; \
		hs_return(thread_index, 0); \
	} \
 \
	return; \
}

#define HS_EVALUATE_VALUE(return_type, function, call) \
static void function##_evaluate( \
	short function_index, \
	long thread_index, \
	bool initialize) \
{ \
	long result = 0; \
	long *actual_parameters = hs_macro_function_evaluate(function_index, thread_index, initialize); \
 \
	if (actual_parameters) \
	{ \
		*(HS_C_TYPE(return_type) *)&result = (call); \
		hs_return(thread_index, result); \
	} \
 \
	return; \
}

#define HS_EVALUATE_VOID_0(return_type, function, call) \
static void function##_evaluate( \
	short function_index, \
	long thread_index, \
	bool initialize) \
{ \
	call; \
	hs_return(thread_index, 0); \
 \
	return; \
}

#define HS_EVALUATE_VALUE_0(return_type, function, call) \
static void function##_evaluate( \
	short function_index, \
	long thread_index, \
	bool initialize) \
{ \
	long result = 0; \
 \
	*(HS_C_TYPE(return_type) *)&result = (call); \
	hs_return(thread_index, result); \
 \
	return; \
}

/* A command script atom puts its thread to sleep until the actor has carried it out. */
#define HS_EVALUATE_COMMAND_SCRIPT(return_type, function, call) \
static void function##_evaluate( \
	short function_index, \
	long thread_index, \
	bool initialize) \
{ \
	long *actual_parameters = hs_macro_function_evaluate(function_index, thread_index, initialize); \
 \
	if (actual_parameters) \
	{ \
		hs_thread *thread; \
 \
		call; \
		hs_return(thread_index, 0); \
 \
		thread = DATUM_GET(hs_thread_data, thread_index, hs_thread); \
		thread->sleep_until = HS_SLEEP_COMMAND_SCRIPT_ATOM; \
	} \
 \
	return; \
}

#define HS_EVALUATE__hs_type_void HS_EVALUATE_VOID
#define HS_EVALUATE__hs_type_boolean HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_real HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_short_integer HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_long_integer HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_ai HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_object_list HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_enum_game_difficulty HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_object HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_unit HS_EVALUATE_VALUE
#define HS_EVALUATE__hs_type_vehicle HS_EVALUATE_VALUE

#define HS_EVALUATE_0__hs_type_void HS_EVALUATE_VOID_0
#define HS_EVALUATE_0__hs_type_boolean HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_real HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_short_integer HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_long_integer HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_ai HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_object_list HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_enum_game_difficulty HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_object HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_unit HS_EVALUATE_VALUE_0
#define HS_EVALUATE_0__hs_type_vehicle HS_EVALUATE_VALUE_0

#define HS_FUNCTION_0(return_type, name, function, documentation) \
HS_EVALUATE_0_##return_type(return_type, function, function()) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	0 \
}

#define HS_FUNCTION_1(return_type, name, function, documentation, type0) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	1, \
	{type0} \
}

#define HS_FUNCTION_2(return_type, name, function, documentation, type0, type1) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	2, \
	{type0, type1} \
}

#define HS_FUNCTION_3(return_type, name, function, documentation, type0, type1, type2) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	3, \
	{type0, type1, type2} \
}

#define HS_FUNCTION_4(return_type, name, function, documentation, type0, type1, type2, type3) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	4, \
	{type0, type1, type2, type3} \
}

#define HS_FUNCTION_5(return_type, name, function, documentation, type0, type1, type2, type3, type4) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	5, \
	{type0, type1, type2, type3, type4} \
}

#define HS_FUNCTION_6(return_type, name, function, documentation, type0, type1, type2, type3, type4, type5) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4), HS_ARGUMENT(type5, 5))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	6, \
	{type0, type1, type2, type3, type4, type5} \
}

#define HS_FUNCTION_7(return_type, name, function, documentation, type0, type1, type2, type3, type4, type5, type6) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4), HS_ARGUMENT(type5, 5), HS_ARGUMENT(type6, 6))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	7, \
	{type0, type1, type2, type3, type4, type5, type6} \
}

#define HS_FUNCTION_8(return_type, name, function, documentation, type0, type1, type2, type3, type4, type5, type6, type7) \
HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4), HS_ARGUMENT(type5, 5), HS_ARGUMENT(type6, 6), HS_ARGUMENT(type7, 7))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	8, \
	{type0, type1, type2, type3, type4, type5, type6, type7} \
}

#define HS_FUNCTION_COMMAND_SCRIPT_1(return_type, name, function, documentation, type0) \
HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	FLAG(_hs_function_flag_command_script_atom), \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	1, \
	{type0} \
}

#define HS_FUNCTION_COMMAND_SCRIPT_2(return_type, name, function, documentation, type0, type1) \
HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	FLAG(_hs_function_flag_command_script_atom), \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	2, \
	{type0, type1} \
}

#define HS_FUNCTION_COMMAND_SCRIPT_3(return_type, name, function, documentation, type0, type1, type2) \
HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	FLAG(_hs_function_flag_command_script_atom), \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	3, \
	{type0, type1, type2} \
}

#define HS_FUNCTION_COMMAND_SCRIPT_4(return_type, name, function, documentation, type0, type1, type2, type3) \
HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3))) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	FLAG(_hs_function_flag_command_script_atom), \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	4, \
	{type0, type1, type2, type3} \
}

/* Functions of the builds with tags; in the game they do nothing. */
#ifdef TAG_BUILD
#define HS_FUNCTION_TAG_BUILD_0 HS_FUNCTION_0
#define HS_FUNCTION_TAG_BUILD_1 HS_FUNCTION_1
#else
#define HS_EVALUATE_STUB(return_type, function) \
static void function##_evaluate( \
	short function_index, \
	long thread_index, \
	bool initialize) \
{ \
	hs_return(thread_index, 0); \
 \
	return; \
}

#define HS_FUNCTION_TAG_BUILD_0(return_type, name, function, documentation) \
HS_EVALUATE_STUB(return_type, function) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	0 \
}

#define HS_FUNCTION_TAG_BUILD_1(return_type, name, function, documentation, type0) \
HS_EVALUATE_STUB(return_type, function) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	0, \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	1, \
	{type0} \
}
#endif

/* ---------- globals */

static hs_function_definition const begin_definition =
{
	_hs_passthrough,
	"begin",
	FLAG(_hs_function_flag_internal),
	hs_parse_begin,
	hs_evaluate_begin,
	"returns the last expression in a sequence after evaluating the sequence in order.",
	"<expression(s)>",
	0
};

static hs_function_definition const begin_random_definition =
{
	_hs_passthrough,
	"begin_random",
	FLAG(_hs_function_flag_internal),
	hs_parse_begin,
	hs_evaluate_begin_random,
	"evaluates the sequence of expressions in random order and returns the last value evaluated.",
	"<expression(s)>",
	0
};

static hs_function_definition const if_definition =
{
	_hs_passthrough,
	"if",
	FLAG(_hs_function_flag_internal),
	hs_parse_if,
	hs_evaluate_if,
	"returns one of two values based on the value of a condition.",
	"<boolean> <then> [<else>]",
	0
};

static hs_function_definition const cond_definition =
{
	_hs_passthrough,
	"cond",
	FLAG(_hs_function_flag_internal),
	hs_parse_cond,
	NULL,
	"returns the value associated with the first true condition.",
	"(<boolean1> <result1>) [(<boolean2> <result2>) [...]]",
	0
};

static hs_function_definition const set_definition =
{
	_hs_passthrough,
	"set",
	FLAG(_hs_function_flag_internal),
	hs_parse_set,
	hs_evaluate_set,
	"set the value of a global variable.",
	"<variable name> <expression>",
	0
};

static hs_function_definition const and_definition =
{
	_hs_type_boolean,
	"and",
	FLAG(_hs_function_flag_internal),
	hs_parse_logical,
	hs_evaluate_logical,
	"returns true if all specified expressions are true.",
	"<boolean(s)>",
	0
};

static hs_function_definition const or_definition =
{
	_hs_type_boolean,
	"or",
	FLAG(_hs_function_flag_internal),
	hs_parse_logical,
	hs_evaluate_logical,
	"returns true if any specified expressions are true.",
	"<boolean(s)>",
	0
};

static hs_function_definition const add_definition =
{
	_hs_type_real,
	"+",
	FLAG(_hs_function_flag_internal),
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the sum of all specified expressions.",
	"<number(s)>",
	0
};

static hs_function_definition const subtract_definition =
{
	_hs_type_real,
	"-",
	FLAG(_hs_function_flag_internal),
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the difference of two expressions.",
	"<number> <number>",
	0
};

static hs_function_definition const multiply_definition =
{
	_hs_type_real,
	"*",
	FLAG(_hs_function_flag_internal),
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the product of all specified expressions.",
	"<number(s)>",
	0
};

static hs_function_definition const divide_definition =
{
	_hs_type_real,
	"/",
	FLAG(_hs_function_flag_internal),
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the quotient of two expressions.",
	"<number> <number>",
	0
};

static hs_function_definition const min_definition =
{
	_hs_type_real,
	"min",
	FLAG(_hs_function_flag_internal),
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the minimum of all specified expressions.",
	"<number(s)>",
	0
};

static hs_function_definition const max_definition =
{
	_hs_type_real,
	"max",
	FLAG(_hs_function_flag_internal),
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the maximum of all specified expressions.",
	"<number(s)>",
	0
};

static hs_function_definition const equal_definition =
{
	_hs_type_boolean,
	"=",
	FLAG(_hs_function_flag_internal),
	hs_parse_equality,
	hs_evaluate_equality,
	"returns true if two expressions are equal",
	"<expression> <expression>",
	0
};

static hs_function_definition const not_equal_definition =
{
	_hs_type_boolean,
	"!=",
	FLAG(_hs_function_flag_internal),
	hs_parse_equality,
	hs_evaluate_equality,
	"returns true if two expressions are not equal",
	"<expression> <expression>",
	0
};

static hs_function_definition const gt_definition =
{
	_hs_type_boolean,
	">",
	FLAG(_hs_function_flag_internal),
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is larger than the second.",
	"<number> <number>",
	0
};

static hs_function_definition const lt_definition =
{
	_hs_type_boolean,
	"<",
	FLAG(_hs_function_flag_internal),
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is smaller than the second.",
	"<number> <number>",
	0
};

static hs_function_definition const gte_definition =
{
	_hs_type_boolean,
	">=",
	FLAG(_hs_function_flag_internal),
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is larger than or equal to the second.",
	"<number> <number>",
	0
};

static hs_function_definition const lte_definition =
{
	_hs_type_boolean,
	"<=",
	FLAG(_hs_function_flag_internal),
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is smaller than or equal to the second.",
	"<number> <number>",
	0
};

static hs_function_definition const sleep_definition =
{
	_hs_type_void,
	"sleep",
	FLAG(_hs_function_flag_internal),
	hs_parse_sleep,
	hs_evaluate_sleep,
	"pauses execution of this script (or, optionally, another script) for the specified number of ticks.",
	"<short> [<script>]",
	0
};

static hs_function_definition const sleep_forever_definition =
{
	_hs_type_void,
	"sleep_forever",
	FLAG(_hs_function_flag_internal),
	hs_parse_sleep_forever,
	hs_evaluate_sleep_forever,
	"pauses execution of this script (or, optionally, another script) forever.",
	"[<script>]",
	0
};

static hs_function_definition const sleep_until_definition =
{
	_hs_type_void,
	"sleep_until",
	FLAG(_hs_function_flag_internal),
	hs_parse_sleep_until,
	hs_evaluate_sleep_until,
	"pauses execution of this script until the specified condition is true, checking once per second unless a different number of ticks is specified.",
	"<boolean> [<short>]",
	0
};

static hs_function_definition const wake_definition =
{
	_hs_type_void,
	"wake",
	FLAG(_hs_function_flag_internal),
	hs_parse_wake,
	hs_evaluate_wake,
	"wakes a sleeping script in the next update.",
	"<script name>",
	0
};

static hs_function_definition const inspect_definition =
{
	_hs_type_void,
	"inspect",
	FLAG(_hs_function_flag_internal),
	hs_parse_inspect,
	hs_evaluate_inspect,
	"prints the value of an expression to the screen for debugging purposes.",
	"<expression>",
	0
};

static hs_function_definition const object_to_unit_definition =
{
	_hs_type_unit,
	"unit",
	FLAG(_hs_function_flag_internal),
	hs_parse_object_cast_up,
	hs_evaluate_object_cast_up,
	"converts an object to a unit.",
	"<object>",
	0
};

static hs_function_definition const ai_debug_communication_suppress_definition =
{
	_hs_type_void,
	"ai_debug_communication_suppress",
	FLAG(_hs_function_flag_internal),
	hs_parse_debug_string,
	hs_evaluate_debug_string,
	"suppresses (or stops suppressing) a set of AI communication types.",
	"<string(s)>",
	0
};

static hs_function_definition const ai_debug_communication_ignore_definition =
{
	_hs_type_void,
	"ai_debug_communication_ignore",
	FLAG(_hs_function_flag_internal),
	hs_parse_debug_string,
	hs_evaluate_debug_string,
	"ignores (or stops ignoring) a set of AI communication types when printing out communications.",
	"<string(s)>",
	0
};

static hs_function_definition const ai_debug_communication_focus_definition =
{
	_hs_type_void,
	"ai_debug_communication_focus",
	FLAG(_hs_function_flag_internal),
	hs_parse_debug_string,
	hs_evaluate_debug_string,
	"focuses (or stops focusing) a set of unit vocalization types.",
	"<string(s)>",
	0
};

/* ---------- public code */

HS_FUNCTION_1(_hs_type_boolean, not, hs_not, "returns the opposite of the expression.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, print, hs_print, "prints a string to the console.", _hs_type_string);
HS_FUNCTION_0(_hs_type_object_list, players, hs_players, "returns a list of the players");
HS_FUNCTION_2(_hs_type_void, volume_teleport_players_not_inside, hs_teleport_players_not_in_trigger_volume, "moves all players outside a specified trigger volume to a specified flag.", _hs_type_trigger_volume, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_boolean, volume_test_object, scenario_trigger_volume_test_object, "returns true if the specified object is within the specified volume.", _hs_type_trigger_volume, _hs_type_object);
HS_FUNCTION_2(_hs_type_boolean, volume_test_objects, hs_trigger_volume_test_objects_any, "returns true if any of the specified objects are within the specified volume.", _hs_type_trigger_volume, _hs_type_object_list);
HS_FUNCTION_2(_hs_type_boolean, volume_test_objects_all, hs_trigger_volume_test_objects_all, "returns true if any of the specified objects are within the specified volume.", _hs_type_trigger_volume, _hs_type_object_list);
HS_FUNCTION_2(_hs_type_object, list_get, hs_object_list_get_element, "returns an item in an object list.", _hs_type_object_list, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_short_integer, list_count, object_list_count, "returns the number of objects in a list", _hs_type_object_list);
HS_FUNCTION_2(_hs_type_void, effect_new, hs_effect_new, "starts the specified effect at the specified flag.", _hs_type_effect, _hs_type_cutscene_flag);
HS_FUNCTION_3(_hs_type_void, effect_new_on_object_marker, hs_effect_new_from_object_marker, "starts the specified effect on the specified object at the specified marker.", _hs_type_effect, _hs_type_object, _hs_type_string);
HS_FUNCTION_2(_hs_type_void, damage_new, hs_damage_new, "causes the specified damage at the specified flag.", _hs_type_damage, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, damage_object, hs_damage_object, "causes the specified damage at the specified object.", _hs_type_damage, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, sound_set_gain, hs_sound_set_gain, "absolutely do not use this", _hs_type_string, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, sound_get_gain, hs_sound_get_gain, "absolutely do not use this either", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, object_create, hs_object_create, "creates an object from the scenario.", _hs_type_object_name);
HS_FUNCTION_1(_hs_type_void, object_create_clone, hs_object_create_clone, "creates an object, potentially resulting in multiple objects if it already exists.", _hs_type_object_name);
HS_FUNCTION_1(_hs_type_void, object_create_anew, hs_object_create_anew, "creates an object, destroying it first if it already exists.", _hs_type_object_name);
HS_FUNCTION_1(_hs_type_void, object_create_containing, hs_object_create_containing, "creates all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, object_create_clone_containing, hs_object_create_clone_containing, "creates clones for all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, object_create_anew_containing, hs_object_create_anew_containing, "creates anew all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, object_destroy, hs_object_destroy, "destroys an object.", _hs_type_object);
HS_FUNCTION_1(_hs_type_void, object_destroy_containing, hs_object_destroy_containing, "destroys all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, object_destroy_all, hs_object_destroy_all, "destroys all non player objects.");
HS_FUNCTION_1(_hs_type_void, objects_delete_by_definition, hs_objects_delete_by_definition, "deletes all objects of type <definition>", _hs_type_object_definition);
HS_FUNCTION_2(_hs_type_void, object_set_ranged_attack_inhibited, object_set_ranged_attack_inhibited, "FALSE prevents object from using ranged attack", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_set_melee_attack_inhibited, object_set_melee_attack_inhibited, "FALSE prevents object from using melee attack", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, objects_dump_memory, objects_dump_memory, "debugs object memory usage");
HS_FUNCTION_2(_hs_type_void, object_set_collideable, object_scripting_set_collideable, "FALSE prevents any object from colliding with the given object", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, object_set_shield_effect, object_scripting_set_shield_effect, "sets the shield response effect (not current shield amount) to a given value over the given number of seconds (cinematic use only, remember to call (object_set_shield_effect 0 0) after use!)", _hs_type_object, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, object_set_scale, objects_scripting_set_scale, "sets the scale for a given object and interpolates over the given number of frames to achieve that scale", _hs_type_object, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_4(_hs_type_void, objects_attach, objects_scripting_attach, "attaches the second object to the first both strings can be empty", _hs_type_object, _hs_type_string, _hs_type_object, _hs_type_string);
HS_FUNCTION_2(_hs_type_void, objects_detach, objects_scripting_detach, "detaches from the given parent object the given child object", _hs_type_object, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, object_set_velocity, object_scripting_set_velocity, "Sets the (object-relative) forward velocity of the given object", _hs_type_object, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, object_set_velocity, object_scripting_set_velocity2, "Sets the (object-relative) velocity of the given object", _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, garbage_collect_now, garbage_collect_now, "causes all garbage objects except those visible to a player to be collected immediately");
HS_FUNCTION_0(_hs_type_void, garbage_collect_unsafe, garbage_collect_unsafe, "forces all garbage objects to be collected immediately, even those visible to a player (dangerous!)");
HS_FUNCTION_1(_hs_type_void, object_cannot_take_damage, object_cannot_take_damage, "prevents an object from taking damage", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, object_can_take_damage, object_can_take_damage, "allows an object to take damage again", _hs_type_object_list);
HS_FUNCTION_2(_hs_type_void, object_cinematic_lod, object_cinematic_lod, "makes an object use the highest lod for the remainder of the levels' cutscenes.", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_cinematic_collision, object_cinematic_collision, "makes an object not collide with other cinematic collision objects.", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, objects_predict, hs_objects_predict, "loads textures necessary to draw a objects that are about to come on-screen.", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, object_type_predict, object_definition_predict, "loads textures necessary to draw an object that's about to come on-screen.", _hs_type_object_definition);
HS_FUNCTION_1(_hs_type_void, object_pvs_set_object, object_pvs_set_object, "sets the specified object as the special place that activates everything it sees.", _hs_type_object);
HS_FUNCTION_1(_hs_type_void, object_pvs_set_camera, object_pvs_set_camera_point, "sets the specified cutscene camera point as the special place that activates everything it sees.", _hs_type_cutscene_camera_point);
HS_FUNCTION_0(_hs_type_void, object_pvs_clear, object_pvs_clear, "removes the special place that activates everything it sees.");
HS_FUNCTION_1(_hs_type_void, object_pvs_activate, object_pvs_activate, "just another (old) name for object_pvs_set_object.", _hs_type_object);
HS_FUNCTION_2(_hs_type_void, object_teleport, hs_object_teleport, "moves the specified object to the specified flag.", _hs_type_object, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, object_set_facing, hs_object_set_facing, "turns the specified object in the direction of the specified flag.", _hs_type_object, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, object_set_shield, hs_object_set_shield, "sets the shield vitality of the specified object (between 0 and 1).", _hs_type_object, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, object_set_permutation, hs_object_set_permutation, "sets the desired region (use \"\" for all regions) to the permutation with the given name, e.g. (object_set_permutation flood \"right arm\" ~damaged)", _hs_type_object, _hs_type_string, _hs_type_string);
HS_FUNCTION_3(_hs_type_void, object_set_region_state, hs_object_set_region_state, "sets the desired region (use \"\" for all regions) to the model state with the given name, e.g. (object_set_region_state marine head destroyed)", _hs_type_object, _hs_type_string, _hs_type_enum_model_state);
HS_FUNCTION_3(_hs_type_boolean, objects_can_see_object, hs_objects_can_see_object, "returns true if any of the specified units are looking within the specified number of degrees of the object.", _hs_type_object_list, _hs_type_object, _hs_type_real);
HS_FUNCTION_3(_hs_type_boolean, objects_can_see_flag, hs_objects_can_see_flag, "returns true if any of the specified units are looking within the specified number of degrees of the flag.", _hs_type_object_list, _hs_type_cutscene_flag, _hs_type_real);
HS_FUNCTION_2(_hs_type_real, objects_distance_to_object, hs_objects_distance_to_object, "returns minimum distance from any of the specified objects to the specified destination object. (returns -1 if there are no objects to check)", _hs_type_object_list, _hs_type_object);
HS_FUNCTION_2(_hs_type_real, objects_distance_to_flag, hs_objects_distance_to_flag, "returns minimum distance from any of the specified objects to the specified flag. (returns -1 if there are no objects, or no flag, to check)", _hs_type_object_list, _hs_type_cutscene_flag);
HS_FUNCTION_0(_hs_type_void, script_recompile, hs_recompile, "recompiles scripts.");
HS_FUNCTION_0(_hs_type_void, script_doc, hs_doc, "saves a file called hs_doc.txt with parameters for all script commands.");
HS_FUNCTION_1(_hs_type_void, help, hs_help, "prints a description of the named function.", _hs_type_string);
HS_FUNCTION_2(_hs_type_short_integer, random_range, random_range, "returns a random value in the range [lower bound, upper bound)", _hs_type_short_integer, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_real, real_random_range, real_random_range, "returns a random value in the range [lower bound, upper bound)", _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, numeric_countdown_timer_set, numeric_countdown_timer_set, "<milliseconds>, <auto_start>", _hs_type_long_integer, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_short_integer, numeric_countdown_timer_get, numeric_countdown_timer_get, "<digit_index>", _hs_type_short_integer);
HS_FUNCTION_0(_hs_type_void, numeric_countdown_timer_stop, numeric_countdown_timer_stop, "");
HS_FUNCTION_0(_hs_type_void, numeric_countdown_timer_restart, numeric_countdown_timer_restart, "");
HS_FUNCTION_1(_hs_type_void, physics_set_gravity, physics_set_gravity_earth_relative, "set global gravity acceleration relative to earth", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, breakable_surfaces_enable, breakable_surfaces_enable, "enables or disables breakability of all breakable surfaces on level", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, breakable_surfaces_reset, breakable_surfaces_reset, "restores all breakable surfaces");
HS_FUNCTION_2(_hs_type_boolean, recording_play, recorded_animation_play, "make the specified unit run the specified cutscene recording.", _hs_type_unit, _hs_type_cutscene_recording);
HS_FUNCTION_2(_hs_type_boolean, recording_play_and_delete, recorded_animation_play_and_delete, "make the specified unit run the specified cutscene recording, deletes the unit when the animation finishes.", _hs_type_unit, _hs_type_cutscene_recording);
HS_FUNCTION_2(_hs_type_boolean, recording_play_and_hover, recorded_animation_play_and_hover, "make the specified vehicle run the specified cutscene recording, hovers the vehicle when the animation finishes.", _hs_type_vehicle, _hs_type_cutscene_recording);
HS_FUNCTION_1(_hs_type_void, recording_kill, recorded_animation_kill, "kill the specified unit's cutscene recording.", _hs_type_unit);
HS_FUNCTION_1(_hs_type_short_integer, recording_time, recorded_animation_get_time_left, "return the time remaining in the specified unit's cutscene recording.", _hs_type_unit);
HS_FUNCTION_1(_hs_type_boolean, render_lights, lights_enable, "enables/disables dynamic lights", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_short_integer, scenery_get_animation_time, scenery_get_animation_time, "returns the number of ticks remaining in a custom animation (or zero, if the animation is over).", _hs_type_scenery);
HS_FUNCTION_3(_hs_type_void, scenery_animation_start, scenery_animation_start, "starts a custom animation playing on a piece of scenery", _hs_type_scenery, _hs_type_animation_graph, _hs_type_string);
HS_FUNCTION_4(_hs_type_void, scenery_animation_start_at_frame, scenery_animation_start_at_frame, "starts a custom animation playing on a piece of scenery at a specific frame", _hs_type_scenery, _hs_type_animation_graph, _hs_type_string, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, scenery_animation_idle, scenery_animation_idle, "starts the idle animation for a piece of scenery (if any)", _hs_type_scenery);
HS_FUNCTION_1(_hs_type_void, render_effects, render_effects, "", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, debug_pvs, debug_pvs, "displays the current pvs.", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_can_blink, unit_scripting_can_blink, "allows a unit to blink or not (units never blink when they are dead)", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, unit_open, unit_scripting_open, "opens the hatches on the given unit", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_close, unit_scripting_close, "closes the hatches on a given unit", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_kill, unit_kill, "kills a given unit, no saving throw", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_kill_silent, unit_kill_silent, "kills a given unit silently (doesn't make them play their normal death animation or sound)", _hs_type_unit);
HS_FUNCTION_1(_hs_type_short_integer, unit_get_custom_animation_time, unit_get_custom_animation_time, "returns the number of ticks remaining in a unit's custom animation (or zero, if the animation is over).", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_stop_custom_animation, unit_scripting_stop_custom_animation, "stops the custom animation running on the given unit.", _hs_type_unit);
HS_FUNCTION_4(_hs_type_boolean, custom_animation, unit_start_user_animation, "starts a custom animation playing on a unit (interpolates into animation if last parameter is TRUE)", _hs_type_unit, _hs_type_animation_graph, _hs_type_string, _hs_type_boolean);
HS_FUNCTION_4(_hs_type_boolean, custom_animation_list, unit_scripting_start_user_animation_list, "starts a custom animation playing on a unit list (interpolates into animation if last parameter is TRUE)", _hs_type_object_list, _hs_type_animation_graph, _hs_type_string, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_set_actively_controlled, unit_scripting_actively_controlled, "sets unit's actively controlled flag", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_5(_hs_type_boolean, unit_custom_animation_at_frame, unit_custom_animation_at_frame, "starts a custom animation playing on a unit at a specific frame index(interpolates into animation if next to last parameter is TRUE)", _hs_type_unit, _hs_type_animation_graph, _hs_type_string, _hs_type_boolean, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_boolean, unit_is_playing_custom_animation, unit_is_playing_custom_animation, "returns TRUE if the given unit is still playing a custom animation", _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_aim_without_turning, unit_aim_without_turning, "allows a unit to aim in place without turning", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_set_emotion, unit_set_emotion, "sets a unit's facial expression (-1 is none, other values depend on unit)", _hs_type_unit, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, unit_set_enterable_by_player, unit_set_enterable_by_player, "can be used to prevent the player from entering a vehicle", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, unit_enter_vehicle, unit_scripting_enter_vehicle, "puts the specified unit in the specified vehicle (in the named seat)", _hs_type_unit, _hs_type_vehicle, _hs_type_string);
HS_FUNCTION_2(_hs_type_void, unit_board_vehicle, unit_scripting_board_vehicle, "Causes the given unit to attempt to board the named seat", _hs_type_unit, _hs_type_string);
HS_FUNCTION_3(_hs_type_boolean, vehicle_test_seat_list, unit_scripting_vehicle_test_seat_list, "tests whether the named seat has an object in the object list (use \"\" to test all seats for any unit in the list)", _hs_type_vehicle, _hs_type_string, _hs_type_object_list);
HS_FUNCTION_3(_hs_type_boolean, vehicle_test_seat, unit_scripting_vehicle_test_seat, "tests whether the named seat has a specified unit in it (use \"\" to test all seats for this unit)", _hs_type_vehicle, _hs_type_string, _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_set_emotion_animation, unit_scripting_set_emotion_animation, "sets the emotion animation to be used for the given unit", _hs_type_unit, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, unit_exit_vehicle, unit_scripting_exit_vehicle, "makes a unit exit its vehicle", _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_exit_vehicle, unit_scripting_exit_vehicle2, "makes a unit exit its vehicle (0 = normal exit, 1 = ejection, 2= ejection + death)", _hs_type_unit, _hs_type_short_integer);
HS_FUNCTION_3(_hs_type_void, unit_set_maximum_vitality, unit_scripting_set_maximum_vitality, "sets a unit's maximum body and shield vitality", _hs_type_unit, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, units_set_maximum_vitality, units_scripting_set_maximum_vitality, "sets a group of units' maximum body and shield vitality", _hs_type_object_list, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, unit_set_current_vitality, unit_scripting_set_current_vitality, "sets a unit's current body and shield vitality", _hs_type_unit, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, units_set_current_vitality, units_scripting_set_current_vitality, "sets a group of units' current body and shield vitality", _hs_type_object_list, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_short_integer, vehicle_load_magic, vehicle_scripting_load_magic, "makes a list of units (named or by encounter) magically get into a vehicle, in the substring-specified seats (e.g. CD-passenger... empty string matches all seats)", _hs_type_unit, _hs_type_string, _hs_type_object_list);
HS_FUNCTION_2(_hs_type_short_integer, vehicle_unload, vehicle_scripting_unload, "makes units get out of a vehicle from the substring-specified seats (e.g. CD-passenger... empty string matches all seats)", _hs_type_unit, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, magic_seat_name, scripting_set_magic_base_seat, "all units controlled by the player will assume the given seat name (valid values are 'asleep', 'alert', 'stand', 'crouch' and 'flee')", _hs_type_string);
HS_FUNCTION_2(_hs_type_void, unit_set_seat, unit_scripting_set_seat, "this unit will assume the named seat", _hs_type_unit, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, magic_melee_attack, scripting_magic_melee_attack, "causes player's unit to start a melee attack");
HS_FUNCTION_1(_hs_type_object_list, vehicle_riders, unit_scripting_unit_riders, "returns a list of all riders in a vehicle", _hs_type_unit);
HS_FUNCTION_1(_hs_type_unit, vehicle_driver, unit_scripting_unit_driver, "returns the driver of a vehicle", _hs_type_unit);
HS_FUNCTION_1(_hs_type_unit, vehicle_gunner, unit_scripting_unit_gunner, "returns the gunner of a vehicle", _hs_type_unit);
HS_FUNCTION_1(_hs_type_real, unit_get_health, unit_scripting_get_health, "returns the health [0,1] of the unit, returns -1 if the unit does not exists", _hs_type_unit);
HS_FUNCTION_1(_hs_type_real, unit_get_shield, unit_scripting_get_shield, "returns the shield [0,1] of the unit, returns -1 if the unit does not exists", _hs_type_unit);
HS_FUNCTION_1(_hs_type_short_integer, unit_get_total_grenade_count, unit_scripting_get_grenade_count, "returns the total number of grenades for the given unit, 0 if it does not exist", _hs_type_unit);
HS_FUNCTION_2(_hs_type_boolean, unit_has_weapon, unit_scripting_has_weapon, "returns TRUE if the <unit> has <object> as a weapon, FALSE otherwise", _hs_type_unit, _hs_type_object_definition);
HS_FUNCTION_2(_hs_type_boolean, unit_has_weapon_readied, unit_scripting_has_weapon_readied, "returns TRUE if the <unit> has <object> as the primary weapon, FALSE otherwise", _hs_type_unit, _hs_type_object_definition);
HS_FUNCTION_1(_hs_type_void, unit_doesnt_drop_items, unit_scripting_doesnt_drop_items, "prevents any of the given units from dropping weapons or grenades when they die", _hs_type_object_list);
HS_FUNCTION_2(_hs_type_void, unit_impervious, unit_scripting_impervious, "prevents any of the given units from being knocked around or playing ping animations", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_suspended, unit_scripting_suspended, "stops gravity from working on the given unit", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, units_set_desired_flashlight_state, units_set_desired_flashlight_state, "sets the units' desired flashlight state", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_set_desired_flashlight_state, unit_set_desired_flashlight_state, "sets the unit's desired flashlight state", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, unit_get_current_flashlight_state, unit_get_current_flashlight_state, "gets the unit's current flashlight state", _hs_type_unit);
HS_FUNCTION_3(_hs_type_void, unit_add_equipment, unit_add_starting_profile_equipment, "adds/resets the unit's health, shield, and inventory (weapons and grenades) to the named profile. resets if third parameter is true, adds if false.", _hs_type_unit, _hs_type_starting_profile, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_set_never_appears_locked, device_set_never_appears_locked, "changes a machine's never_appears_locked flag, but only if paul is a bastard", _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_set_power, device_set_power, "immediately sets the power of a named device to the given value", _hs_type_device, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, device_get_power, device_get_power, "gets the current power of a named device", _hs_type_device);
HS_FUNCTION_2(_hs_type_boolean, device_set_position, device_set_desired_position, "set the desired position of the given device (used for devices without explicit device groups)", _hs_type_device, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, device_get_position, device_get_position, "gets the current position of the given device (used for devices without explicit device groups)", _hs_type_device);
HS_FUNCTION_2(_hs_type_void, device_set_position_immediate, device_set_actual_position, "instantaneously changes the position of the given device (used for devices without explicit device groups", _hs_type_device, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, device_group_get, device_group_get_value, "returns the desired value of the specified device group.", _hs_type_device_group);
HS_FUNCTION_2(_hs_type_boolean, device_group_set, device_group_set_desired_value, "changes the desired value of the specified device group.", _hs_type_device_group, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, device_group_set_immediate, device_group_set_actual_value, "instantaneously changes the value of the specified device group.", _hs_type_device_group, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, device_one_sided_set, device_one_sided_set, "TRUE makes the given device one-sided (only able to be opened from one direction), FALSE makes it two-sided", _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_operates_automatically_set, device_operates_automatically_set, "TRUE makes the given device open automatically when any biped is nearby, FALSE makes it not", _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_group_change_only_once_more_set, device_group_change_only_once_more_set, "TRUE allows a device to change states only once", _hs_type_device_group, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, cheat_all_powerups, cheat_all_powerups, "drops all powerups near player");
HS_FUNCTION_0(_hs_type_void, cheat_all_weapons, cheat_all_weapons, "drops all weapons near player");
HS_FUNCTION_0(_hs_type_void, cheat_all_vehicles, cheat_all_vehicles, "drops all vehicles on player");
HS_FUNCTION_0(_hs_type_void, cheat_teleport_to_camera, cheat_teleport_to_camera, "teleports player to camera location");
HS_FUNCTION_0(_hs_type_void, cheat_active_camouflage, cheat_active_camouflage, "gives the player active camouflage");
HS_FUNCTION_1(_hs_type_void, cheat_active_camouflage_by_player, cheat_active_camouflage_by_user, "gives a specific player active camouflage", _hs_type_short_integer);
HS_FUNCTION_0(_hs_type_void, cheats_load, cheats_load, "reloads the cheats.txt file");
HS_FUNCTION_1(_hs_type_void, ai_enable, ai_globals_set_ai_active, "turns all AI on or off.", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_boolean, ai_enabled, ai_globals_get_ai_active, "returns whether AI is turned on or off.");
HS_FUNCTION_1(_hs_type_void, ai_dialogue_triggers, ai_globals_dialogue_triggers_enabled, "turns impromptu dialogue on or off.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ai_grenades, ai_globals_grenades_enabled, "turns grenade inventory on or off.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_object, ai_get_object, ai_scripting_get_object, "returns the unit/object corresponding to the given actor", _hs_type_ai);
HS_FUNCTION_1(_hs_type_unit, ai_get_unit, ai_scripting_get_unit, "returns the unit/object corresponding to the given actor", _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_attach, ai_scripting_attach_unit, "attaches the specified unit to the specified encounter.", _hs_type_unit, _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_attach_units, ai_scripting_attach_units, "attaches the specified list of units to the specified encounter.", _hs_type_object_list, _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_detach, ai_scripting_detach_unit, "detaches the specified unit from all AI.", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, ai_detach_units, ai_scripting_detach_units, "detaches the specified list of units from all AI.", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, ai_place, ai_scripting_place, "places the specified squad on the map.", _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_place_in_vehicle, ai_scripting_place_in_vehicle, "places the specified squad (1st arg) on the map in the vehicles belonging to the specified vehicle squad (2nd arg).", _hs_type_ai, _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_kill, ai_scripting_kill, "instantly kills the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_kill_silent, ai_scripting_kill_silent, "instantly and silently (no animation or sound played) kills the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_erase, ai_scripting_erase, "erases the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_0(_hs_type_void, ai_erase_all, ai_scripting_erase_all, "erases all AI.");
HS_FUNCTION_1(_hs_type_void, ai_select, ai_scripting_select_squad, "selects the specified squad.", _hs_type_ai);
HS_FUNCTION_0(_hs_type_void, ai_deselect, ai_scripting_deselect, "clears the selected encounter.");
HS_FUNCTION_2(_hs_type_void, ai_set_deaf, ai_scripting_set_deaf, "enables or disables hearing for actors in the specified encounter.", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_set_blind, ai_scripting_set_blind, "enables or disables sight for actors in the specified encounter.", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_magically_see_squad, ai_magically_see_squad, "Make one squad magically aware of another.", _hs_type_ai, _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_magically_see_object, ai_magically_see_object, "Make a squad magically aware of a particular object.", _hs_type_ai, _hs_type_object);
HS_FUNCTION_1(_hs_type_void, ai_timer_start, ai_scripting_timer_start, "makes a squad's delay timer start counting.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_timer_expire, ai_scripting_timer_expire, "makes a squad's delay timer expire and releases them to enter combat.", _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_migrate, ai_scripting_migrate, "makes all or part of an encounter move to another encounter.", _hs_type_ai, _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_allegiance, ai_scripting_allegiance, "creates an allegiance between two teams.", _hs_type_enum_team, _hs_type_enum_team);
HS_FUNCTION_2(_hs_type_void, ai_allegiance_remove, ai_scripting_allegiance_remove, "destroys an allegiance between two teams.", _hs_type_enum_team, _hs_type_enum_team);
HS_FUNCTION_3(_hs_type_void, ai_go_to_vehicle, ai_scripting_go_to_vehicle, "tells a group of actors to get into a vehicle, in the substring-specified seats (e.g. passenger for pelican)... does not interrupt any actors who are already going to vehicles", _hs_type_ai, _hs_type_unit, _hs_type_string);
HS_FUNCTION_3(_hs_type_void, ai_go_to_vehicle_override, ai_scripting_go_to_vehicle_override, "tells a group of actors to get into a vehicle, in the substring-specified seats (e.g. passenger for pelican)... NB: any actors who are already going to vehicles will stop and go to this one instead!", _hs_type_ai, _hs_type_unit, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, ai_exit_vehicle, ai_scripting_exit_vehicle, "tells a group of actors to get out of any vehicles that they are in", _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_braindead, ai_scripting_braindead, "makes a group of actors braindead, or restores them to life (in their initial state)", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_braindead_by_unit, ai_scripting_braindead_by_unit, "makes a list of objects braindead, or restores them to life. if you pass in a vehicle index, it makes all actors in that vehicle braindead (including any built-in guns)", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_disregard, ai_scripting_ignore, "if TRUE, forces all actors to completely disregard the specified units, otherwise lets them acknowledge the units again", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_prefer_target, ai_scripting_prefer_target, "if TRUE, *ALL* enemies will prefer to attack the specified units. if FALSE, removes the preference.", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ai_teleport_to_starting_location, ai_scripting_teleport_starting_location, "teleports a group of actors to the starting locations of their current squad(s)", _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_teleport_to_starting_location_if_unsupported, ai_scripting_teleport_starting_location_if_unsupported, "teleports a group of actors to the starting locations of their current squad(s), only if they are not supported by solid ground (i.e. if they are falling after switching BSPs)", _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_renew, ai_scripting_renew, "refreshes the health and grenade count of a group of actors, so they are as good as new", _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_force_active, ai_scripting_force_active, "forces an encounter to remain active (i.e. not freeze in place) even if there are no players nearby", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_force_active_by_unit, ai_scripting_force_active_by_unit, "forces a named actor that is NOT in an encounter to remain active (i.e. not freeze in place) even if there are no players nearby", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_playfight, ai_scripting_playfight, "sets an encounter to be playfighting or not", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, ai_reconnect, ai_scripting_reconnect, "reconnects all AI information to the current structure bsp (use this after you create encounters or command lists in sapien, or place new firing points or command list points)");
HS_FUNCTION_2(_hs_type_void, ai_vehicle_enterable_distance, ai_scripting_vehicle_enterable_distance, "sets a vehicle as being impulsively enterable for actors within a certain distance", _hs_type_unit, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, ai_vehicle_enterable_team, ai_scripting_vehicle_enterable_team, "sets a vehicle as being impulsively enterable for actors on a certain team", _hs_type_unit, _hs_type_enum_team);
HS_FUNCTION_2(_hs_type_void, ai_vehicle_enterable_actor_type, ai_scripting_vehicle_enterable_actor_type, "sets a vehicle as being impulsively enterable for actors of a certain type (grunt, elite, marine etc)", _hs_type_unit, _hs_type_enum_actor_type);
HS_FUNCTION_2(_hs_type_void, ai_vehicle_enterable_actors, ai_scripting_vehicle_enterable_actors, "sets a vehicle as being impulsively enterable for a certain encounter/squad of actors", _hs_type_unit, _hs_type_ai);
HS_FUNCTION_1(_hs_type_void, ai_vehicle_enterable_disable, ai_scripting_vehicle_enterable_disable, "disables actors from impulsively getting into a vehicle (this is the default state for newly placed vehicles)", _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, ai_look_at_object, ai_scripting_look_at_object, "tells an actor to look at an object until further notice", _hs_type_unit, _hs_type_object);
HS_FUNCTION_1(_hs_type_void, ai_stop_looking, ai_scripting_stop_looking, "tells an actor to stop looking at whatever it's looking at", _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, ai_automatic_migration_target, ai_scripting_automatic_migration_target, "enables or disables a squad as being an automatic migration target", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ai_conversation_stop, ai_scripting_conversation_stop, "stops a conversation from playing or trying to play", _hs_type_conversation);
HS_FUNCTION_1(_hs_type_void, ai_conversation_advance, ai_scripting_conversation_advance, "tells a conversation that it may advance", _hs_type_conversation);
HS_FUNCTION_2(_hs_type_void, ai_berserk, ai_scripting_berserk, "forces a group of actors to start or stop berserking", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, ai_set_team, ai_scripting_set_team, "makes an encounter change to a new team", _hs_type_ai, _hs_type_enum_team);
HS_FUNCTION_2(_hs_type_void, ai_allow_dormant, ai_scripting_allow_dormant, "either enables or disables automatic dormancy for a group of actors", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, ai_is_attacking, ai_scripting_is_attacking, "returns whether a platoon is in the attacking mode (or if an encounter is specified, returns whether any platoon in that encounter is attacking)", _hs_type_ai);
HS_FUNCTION_1(_hs_type_short_integer, ai_going_to_vehicle, ai_scripting_going_to_vehicle, "return the number of actors that are still trying to get into the specified vehicle", _hs_type_unit);
HS_FUNCTION_1(_hs_type_short_integer, ai_living_count, ai_scripting_living_count, "return the number of living actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_real, ai_living_fraction, ai_scripting_living_fraction, "return the fraction [0-1] of living actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_real, ai_strength, ai_scripting_strength, "return the current strength (average body vitality from 0-1) of the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_short_integer, ai_swarm_count, ai_scripting_swarm_count, "return the number of swarm actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_short_integer, ai_nonswarm_count, ai_scripting_nonswarm_count, "return the number of non-swarm actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_object_list, ai_actors, object_list_from_ai_reference, "converts an ai reference to an object list.", _hs_type_ai);
HS_FUNCTION_1(_hs_type_boolean, ai_conversation, ai_scripting_conversation, "tries to add an entry to the list of conversations waiting to play. returns FALSE if the required units could not be found to play the conversation, or if the player is too far away and the 'delay' flag is not set.", _hs_type_conversation);
HS_FUNCTION_1(_hs_type_short_integer, ai_conversation_line, ai_scripting_conversation_line, "returns which line the conversation is currently playing, or 999 if the conversation is not currently playing", _hs_type_conversation);
HS_FUNCTION_1(_hs_type_short_integer, ai_conversation_status, ai_scripting_conversation_status, "returns the status of a conversation (0=none, 1=trying to begin, 2=waiting for guys to get in position, 3=playing, 4=waiting to advance, 5=could not begin, 6=finished successfully, 7=aborted midway", _hs_type_conversation);
HS_FUNCTION_2(_hs_type_boolean, ai_allegiance_broken, ai_scripting_allegiance_broken, "returns whether two teams have an allegiance that is currently broken by traitorous behavior", _hs_type_enum_team, _hs_type_enum_team);
HS_FUNCTION_2(_hs_type_void, ai_set_orders, ai_scripting_set_orders, "Takes the squad or squad group (arg1) and gives it the order (arg3) in zone (arg2). Use the zone_name/order_name format", _hs_type_ai, _hs_type_ai_orders);
HS_FUNCTION_0(_hs_type_boolean, generate_pathfinding, pathfinding_data_generate_all, "Generate pathfinding info for all structure bsps in the current scenario");
HS_FUNCTION_2(_hs_type_boolean, ai_sectors_intersect, console_intersect_sectors, "Intersect two sectors (for debugging)", _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_2(_hs_type_long_integer, ai_sector_link_between, sector_link_between, "Returns the link that connects the two given sectors", _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_boolean, vehicle_overturned, ai_vehicle_overturned, "Returns true if the vehicle is overturned", _hs_type_vehicle);
HS_FUNCTION_1(_hs_type_void, vehicle_flip, ai_vehicle_flip, "Flips an overturned vehicle", _hs_type_vehicle);
HS_FUNCTION_1(_hs_type_vehicle, ai_vehicle_get, ai_vehicle_get, "Returns the vehicle that the given actor is in.", _hs_type_ai);
HS_FUNCTION_0(_hs_type_void, ai_render_paths_all, ai_scripting_render_paths_all, "Turns on raw, smoothed, avoided paths and avoidance obstacles");
HS_FUNCTION_3(_hs_type_void, ai_load_magic, ai_scripting_load_magic, "makes an ai magically get into a vehicle, in the substring-specified seat (e.g. CD-passenger... empty string matches all seats)", _hs_type_unit, _hs_type_string, _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, cs_run_command_script, ai_attach_cs, "Causes the specified actor(s) to start executing a command script immediately (discarding any other command scripts in the queue)", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_2(_hs_type_void, cs_queue_command_script, ai_queue_cs, "Add a command script onto the end of an actor's command script queue", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_2(_hs_type_void, cs_stack_command_script, ai_stack_cs, "Push a command script to the top of the actor's command script queue", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_3(_hs_type_void, cs_run_joint_command_script, ai_attach_joint_cs2, "Causes the specified actor(s) to start executing a command script immediately (discarding any other command scripts in the queue)", _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai);
HS_FUNCTION_4(_hs_type_void, cs_run_joint_command_script, ai_attach_joint_cs3, "Causes the specified actor(s) to start executing a command script immediately (discarding any other command scripts in the queue)", _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai, _hs_type_ai);
HS_FUNCTION_2(_hs_type_boolean, cs_command_script_running, cs_command_script_running, "Returns true if the ai is running the command script in question", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_2(_hs_type_boolean, cs_command_script_queued, cs_command_script_queued, "Returns true if the command script is in the ai's cs queue", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_1(_hs_type_short_integer, cs_number_queued, cs_number_queued, "Returns the number of queued command scripts", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_switch, cs_switch, "Switch control of the joint command script to the given member", _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_transfer, cs_transfer_replace, "Transfer control of the command script to the given actor (replacing what he has)", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_transfer_stack, cs_transfer_stack, "Transfer control of the command script to the given actor (stacking it)", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_transfer_queue, cs_transfer_queue, "Transfer control of the command script to the given actor (queueing it)", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_fly_to, cs_fly_to, "Flies the actor to the given point", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_fly_to, cs_fly_to2, "Flies the actor to the given point (within the given tolerance)", _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_fly_to_and_face, cs_fly_to_and_face, "Flies the actor to the given point and orients him in the appropriate direction", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_fly_to_and_face, cs_fly_to_and_face2, "Flies the actor to the given point and orients him in the appropriate direction (within the given tolerance)", _hs_type_point_ref, _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_fly_by, cs_fly_by, "Flies the actor through the given point", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_fly_by, cs_fly_by2, "Flies the actor through the given point (within the given tolerance)", _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_go_to, cs_go_to, "Moves the actor to a specified point", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_go_to, cs_go_to2, "Moves the actor to a specified point, attenuating throttle by the given amount when near the goal", _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_go_by, cs_go_by, "Actor moves toward the point, and considers it hit when it breaks the indicated plane", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_go_by, cs_go_by2, "Actor moves toward the point, and considers it hit when it breaks the indicated plane, attenuating throttle by the given amount when near the goal", _hs_type_point_ref, _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_go_to_and_face, cs_go_to_and_face, "Moves the actor to a specified point and has him face the second point", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_2(_hs_type_void, cs_look, cs_look, "Actor looks at the point for the remainder of the cs, or until overridden", _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_1(_hs_type_void, cs_look_player, cs_look_player, "Actor looks at nearest player for the duration of the cs, or until overridden", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_look_object, cs_look_object, "Actor looks at the object for the duration of the cs, or until overridden", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, cs_aim, cs_aim, "Actor aims at the point for the remainder of the cs, or until overridden (overrides look)", _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_1(_hs_type_void, cs_aim_player, cs_aim_player, "Actor aims at nearest player for the duration of the cs, or until overridden (overrides look)", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_aim_object, cs_aim_object, "Actor aims at the object for the duration of the cs, or until overridden (overrides look)", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, cs_face, cs_face, "Actor faces exactly the point for the remainder of the cs, or until overridden (overrides aim, look)", _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_1(_hs_type_void, cs_face_player, cs_face_player, "Actor faces exactly the nearest player for the duration of the cs, or until overridden (overrides aim, look)", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_face_object, cs_face_object, "Actor faces exactly the given object for the duration of the cs, or until overridden (overrides aim, look)", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_move_in_direction, cs_move_in_direction, "Actor moves at given angle, for the given distance, optionally with the given facing (angle, distance, facing)", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_pause, cs_pause, "The actor does nothing for the given number of seconds", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cs_shoot, cs_shoot_at_target, "Actor is allowed to shoot at its target or not", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_shoot, cs_shoot_at_target2, "Actor shoots at given target", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_1(_hs_type_void, cs_vehicle_speed, cs_vehicle_speed, "Set the speed at which the actor will drive a vehicle, expressed as a multiplier 0-1", _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_grenade, cs_grenade, "Actor throws a grenade, either by tossing (arg2=0), lobbing (1) or bouncing (2)", _hs_type_point_ref, _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_jump, cs_jump, "Actor jumps in direction of angle at the given velocity (angle, velocity)", _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_jump_to_point, cs_jump_to_point, "Actor jumps with given horizontal and vertical velocity", _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_vocalize, cs_vocalize, "Actor emits vocalization of given type", _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_play_sound, cs_play_sound, "Actor plays an impulse sound", _hs_type_sound);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_play_sound, cs_play_sound2, "Actor plays an impulse sound and the atom blocks for the given percentage of the sound's total length", _hs_type_sound, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_play_sound, cs_play_sound3, "Actor plays an impulse sound and the atom blocks for the given percentage of the sound's total length, at the given volume (0..1)", _hs_type_sound, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_stop_sound, cs_stop_sound, "Stops the specified impulse sound.", _hs_type_sound);
HS_FUNCTION_COMMAND_SCRIPT_4(_hs_type_void, cs_custom_animation, cs_start_custom_animation, "starts a custom animation playing on the unit (interpolates into animation if last parameter is TRUE)", _hs_type_animation_graph, _hs_type_string, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, cs_stop_custom_animation, cs_stop_custom_animation, "Stop running a custom animation");
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_die, cs_die, "Actor dies in specified manner", _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, cs_teleport, cs_teleport, "Actor teleports to point1 facing point2", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_animate, cs_animate, "Actor performs animation with given modifier (anim-ref, modifier)", _hs_type_long_integer, _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_animation_mode, cs_animation_mode, "Actor switches to given animation mode", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, cs_crouch, cs_crouch, "Actor crouches for the remainder of the command script, or until overridden", _hs_type_boolean);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_set_pathfinding_radius, cs_set_pathfinding_radius, "Sets the actor's pathfinding radius (this distance at which a destination is considered to have been reached) for the remainder of the command script", _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_go_to_vehicle, cs_go_to_vehicle, "Actor gets in the appropriate vehicle", _hs_type_vehicle);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_set_behavior, cs_set_behavior, "Actor performs the indicated behavior", _hs_type_ai_behavior);
HS_FUNCTION_COMMAND_SCRIPT_4(_hs_type_void, cs_formation, cs_formation, "Actor initiates a formation of the given type at the given point, facing (initially) at the given other point. Formation types are (0) 1x column (1) 2x column ... (4) wall (5) wedge.", _hs_type_short_integer, _hs_type_ai, _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_1(_hs_type_void, cs_ignore_obstacles, cs_ignore_obstacles, "Actor does not avoid obstacles when true", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_turn_sharpness, cs_turn_sharpness, "Set the sharpness of a vehicle turn (values 0 -> 1). Only applicable to nondirectional flying vehicles (e.g. dropships)", _hs_type_boolean, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cs_vehicle_speed_instantaneous, cs_vehicle_speed_instantaneous, "Set the instantaneous speed of the vehicle we're driving", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cs_abort_on_alert, cs_abort_on_alert, "Command script ends prematurely when actor's combat status raises to 'alert' or higher", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_abort_on_damage, cs_abort_on_damage, "Command script ends prematurely when actor is damaged", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_enable_targeting, cs_enable_targeting, "Actor autonomous target selection disabled.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_enable_looking, cs_enable_looking, "Actor autonomous looking disabled.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_enable_moving, cs_enable_moving, "Actor autonomous moving disabled.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_set_style, cs_set_style, "Override the actor's style", _hs_type_style);
HS_FUNCTION_1(_hs_type_void, cs_force_combat_status, cs_force_combat_status, "Force the actor's combat status (0= no override, 1= asleep, 2=idle, 3= alert, 4= active)", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, cs_enable_pathfinding_failsafe, cs_enable_pathfinding_failsafe, "Actor blocks until pathfinding calls succeed", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, camera_control, director_script_camera, "toggles script control of the camera.", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, camera_set, scripted_camera_set_absolute, "moves the camera to the specified camera point over the specified number of ticks.", _hs_type_cutscene_camera_point, _hs_type_short_integer);
HS_FUNCTION_3(_hs_type_void, camera_set_relative, scripted_camera_set, "moves the camera to the specified camera point over the specified number of ticks (position is relative to the specified object).", _hs_type_cutscene_camera_point, _hs_type_short_integer, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, camera_set_animation, scripted_camera_set_animation, "begins a prerecorded camera animation.", _hs_type_animation_graph, _hs_type_string);
HS_FUNCTION_4(_hs_type_void, camera_set_animation_relative, scripted_camera_set_animation_relative, "begins a prerecorded camera animation synchronized to unit relative to cutscene flag.", _hs_type_animation_graph, _hs_type_string, _hs_type_unit, _hs_type_cutscene_flag);
HS_FUNCTION_1(_hs_type_void, camera_set_first_person, scripted_camera_set_first_person, "makes the scripted camera follow a unit.", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, camera_set_dead, scripted_camera_set_dead, "makes the scripted camera zoom out around a unit as if it were dead.", _hs_type_unit);
HS_FUNCTION_TAG_BUILD_1(_hs_type_void, camera_place_relative, scripted_camera_set_placement_relative, "all subsequent camera placement in sapien be marked as relative to this object", _hs_type_object);
HS_FUNCTION_TAG_BUILD_0(_hs_type_void, camera_place_worldspace, scripted_camera_set_placement_absolute, "all subsequent camera placement in sapien will be marked as worldspace");
HS_FUNCTION_0(_hs_type_short_integer, camera_time, scripted_camera_time, "returns the number of ticks remaining in the current camera interpolation.");
HS_FUNCTION_0(_hs_type_void, debug_camera_save, director_save_camera, "saves the camera position and facing.");
HS_FUNCTION_0(_hs_type_void, debug_camera_load, director_load_camera, "loads the saved camera position and facing.");
HS_FUNCTION_2(_hs_type_void, camera_set_pan, scripted_camera_set_pan, "moves the camera to the specified camera point over the specified number of ticks with a constant speed.", _hs_type_cutscene_camera_point, _hs_type_short_integer);
HS_FUNCTION_7(_hs_type_void, camera_pan, scripted_camera_pan, "camera_pan <start point> <end point> <ticks> <ease-in ticks> <start velocity scale> <ease-out ticks> <end velocity scale>", _hs_type_cutscene_camera_point, _hs_type_cutscene_camera_point, _hs_type_short_integer, _hs_type_short_integer, _hs_type_real, _hs_type_short_integer, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, game_speed, game_time_set_speed, "changes the game speed.", _hs_type_real);
HS_FUNCTION_0(_hs_type_long_integer, game_time, game_time_get, "gets ticks elapsed since the start of the game.");
HS_FUNCTION_0(_hs_type_enum_game_difficulty, game_difficulty_get, game_difficulty_level_get_ignore_easy, "returns the current difficulty setting, but lies to you and will never return easy, instead returning normal");
HS_FUNCTION_0(_hs_type_enum_game_difficulty, game_difficulty_get_real, game_difficulty_level_get, "returns the actual current difficulty setting without lying");
HS_FUNCTION_0(_hs_type_void, players_unzoom_all, player_control_unzoom_all, "resets zoom levels on all players");
HS_FUNCTION_1(_hs_type_void, player_enable_input, player_input_enable, "toggle player input. the player can still free-look, but nothing else.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, player_camera_control, scripted_player_control_set_camera_control, "enables/disables camera control globally", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, player_action_test_reset, player_control_action_test_reset, "resets the player action test state so that all tests will return false.");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_jump, player_control_action_test_jump, "returns true if any player has jumped since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_primary_trigger, player_control_action_test_primary_trigger, "returns true if any player has used primary trigger since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_grenade_trigger, player_control_action_test_grenade_trigger, "returns true if any player has used grenade trigger since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_zoom, player_control_action_test_zoom, "returns true if any player has hit the zoom button since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_rotate_weapons, player_control_action_test_rotate_weapons, "returns true if any player has hit the rotate-weapon button since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_rotate_grenades, player_control_action_test_rotate_grenades, "returns true if any player has hit the rotate-grenades button since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_action, player_control_action_test_action, "returns true if any player has hit the action key since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_accept, player_control_action_test_accept, "returns true if any player has hit accept since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_cancel, player_control_action_test_cancel, "returns true if any player has hit cancel key since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_look_relative_up, player_control_action_test_look_relative_up, "returns true if any player has looked up since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_look_relative_down, player_control_action_test_look_relative_down, "returns true if any player has looked down since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_look_relative_left, player_control_action_test_look_relative_left, "returns true if any player has looked left since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_look_relative_right, player_control_action_test_look_relative_right, "returns true if any player has looked right since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_look_relative_all_directions, player_control_action_test_look_relative_all_directions, "returns true if any player has looked up, down, left, and right since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_move_relative_all_directions, player_control_action_test_move_relative_all_directions, "returns true if any player has moved forward, backward, left, and right since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_start, player_control_action_test_start, "returns true if any player has pressed the start button since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_back, player_control_action_test_back, "returns true if any player has pressed the back button since the last call to (player_action_test_reset).");
HS_FUNCTION_2(_hs_type_void, debug_teleport_player, test_player_teleport, "for testing: teleports one player to another's location", _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, map_reset, main_reset_map, "starts the map from the beginning.");
HS_FUNCTION_1(_hs_type_void, switch_bsp, scenario_switch_structure_bsp, "takes off your condom and changes to a different structure bsp", _hs_type_short_integer);
HS_FUNCTION_0(_hs_type_short_integer, structure_bsp_index, global_structure_bsp_index_get, "returns the current structure bsp index");
HS_FUNCTION_1(_hs_type_void, crash, main_crash, "crashes (for debugging).", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, version, main_print_version, "prints the build version.");
HS_FUNCTION_3(_hs_type_void, record_movie, movie_record, "<frame rate> <seconds> <screen size>", _hs_type_short_integer, _hs_type_long_integer, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, screenshot, screenshot_single, "takes a screenshot and saves as <name>.tif", _hs_type_string);
HS_FUNCTION_2(_hs_type_void, screenshot_big, screenshot_multiple, "takes an NxN multiple-page screenshot and saves as <name>.tif", _hs_type_short_integer, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, main_menu, main_menu_launch, "goes back to the main menu");
HS_FUNCTION_1(_hs_type_void, map_name, main_game_launch_legacy, "the same as game_start: launches a game for debugging purposes", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, game_halt, main_game_halt, "debug map launching: goes to a halted pregame state");
HS_FUNCTION_1(_hs_type_void, game_multiplayer, main_game_launch_set_multiplayer_variant, "debug map launching: sets the multiplayer variant for the next map.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, game_splitscreen, main_game_launch_set_multiplayer_splitscreen_count, "debug map launching: sets the number of multiplayer splitscreen players for the next map.", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, game_difficulty, main_game_launch_set_difficulty, "debug map launching: sets the difficulty of the next map.", _hs_type_enum_game_difficulty);
HS_FUNCTION_1(_hs_type_void, game_coop_players, main_game_launch_set_coop_player_count, "debug map launching: sets the number of coop players for the next map.", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, game_start, main_game_launch, "debug map launching: starts a game on the specified map.", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, texture_cache_flush, texture_cache_flush, "don't make me kick your ass");
HS_FUNCTION_0(_hs_type_void, geometry_cache_flush, geometry_cache_flush, "we fear change");
HS_FUNCTION_0(_hs_type_void, sound_cache_flush, sound_cache_flush, "i'm a rebel!");
HS_FUNCTION_0(_hs_type_void, debug_memory, debug_dump_memory, "dumps memory leaks.");
HS_FUNCTION_0(_hs_type_void, debug_memory_by_file, debug_dump_memory_by_file, "dumps memory leaks by source file.");
HS_FUNCTION_1(_hs_type_void, debug_memory_for_file, debug_dump_memory_for_file, "dumps memory leaks from the specified source file.", _hs_type_string);
HS_FUNCTION_TAG_BUILD_0(_hs_type_void, debug_tags, tag_groups_dump_memory, "writes all memory being used by tag files into tag_dump.txt");
HS_FUNCTION_TAG_BUILD_0(_hs_type_void, tags_verify_all, tags_verify_all, "verifies usage of infidel fields is correct");
HS_FUNCTION_0(_hs_type_void, profile_reset, profile_reset, "resets profiling data.");
HS_FUNCTION_1(_hs_type_void, profile_activate, profile_sections_activate, "activates profile sections based on a substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, profile_deactivate, profile_sections_deactivate, "deactivates profile sections based on a substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, profile_mode, profile_set_mode_by_name, "sets the current profiling mode.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, damage_control_get, damage_control_get, "gets a damage control setting by string", _hs_type_string);
HS_FUNCTION_2(_hs_type_void, damage_control_set, damage_control_set, "sets a damage control setting by string", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, ai_lines, ai_profile_change_render_spray, "cycles through AI line-spray modes");
HS_FUNCTION_0(_hs_type_void, ai_debug_sound_point_set, ai_debug_sound_point_set, "drops the AI debugging sound point at the camera location");
HS_FUNCTION_2(_hs_type_void, ai_debug_vocalize, ai_debug_vocalize, "makes the selected AI vocalize", _hs_type_string, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, ai_debug_teleport_to, ai_debug_teleport_to, "teleports all players to the specified zone", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, ai_debug_speak, ai_debug_speak, "makes the currently selected AI speak a vocalization (e.g. ai_speak \"pain minor\")", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, ai_debug_speak_list, ai_debug_speak_list, "makes the currently selected AI speak a list of vocalizations (e.g. ai_speak_list \"involuntary\")", _hs_type_string);
HS_FUNCTION_4(_hs_type_void, fade_in, player_effect_screen_fade_in, "does a screen fade in from a particular color", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_4(_hs_type_void, fade_out, player_effect_screen_fade_out, "does a screen fade out to a particular color", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_0(_hs_type_void, cinematic_start, cinematic_start, "initializes game to start a cinematic (interruptive) cutscene");
HS_FUNCTION_0(_hs_type_void, cinematic_stop, cinematic_stop, "initializes the game to end a cinematic (interruptive) cutscene");
HS_FUNCTION_0(_hs_type_void, cinematic_skip_start_internal, cinematic_skip_start, "");
HS_FUNCTION_0(_hs_type_void, cinematic_skip_stop_internal, cinematic_skip_stop, "");
HS_FUNCTION_1(_hs_type_void, cinematic_show_letterbox, cinematic_show_letterbox, "sets or removes the letterbox bars", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cinematic_set_title, cinematic_set_title, "activates the chapter title", _hs_type_cutscene_title);
HS_FUNCTION_2(_hs_type_void, cinematic_set_title_delayed, cinematic_set_title_delayed, "activates the chapter title, delayed by <real> seconds", _hs_type_cutscene_title, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_suppress_bsp_object_creation, cinematic_suppress_bsp_object_creation, "suppresses or enables the automatic creation of objects during cutscenes due to a bsp switch", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cinematic_dolly_start, cinematic_dolly_start, "lock dolly-zoom onto object marker", _hs_type_object, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, cinematic_dolly_stop, cinematic_dolly_stop, "unlock dolly-zoom <seconds>", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, attract_mode_start, attract_mode_start, "starts an attract mode movie");
HS_FUNCTION_0(_hs_type_void, game_won, main_won_map, "causes the player to successfully finish the current level and move to the next");
HS_FUNCTION_0(_hs_type_void, game_lost, game_lost, "causes the player to revert to his previous saved game");
HS_FUNCTION_0(_hs_type_boolean, game_is_cooperative, game_is_cooperative, "returns TRUE if the game is cooperative");
HS_FUNCTION_1(_hs_type_void, game_skip_ticks, main_skip_time, "skips some amount of game ticks. only usable in cutscenes, for durations less than 1/2 second.", _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, game_revert, main_revert_map, "reverts to last saved game, if any (for testing, the first bastard that does this to me gets it in the head)");
HS_FUNCTION_0(_hs_type_void, game_save_unsafe, main_save_map, "saves right now, even if the game is in an immediate-loss state (NEVER USE THIS! EVER!)");
HS_FUNCTION_0(_hs_type_void, core_load, main_load_core, "loads debug game state from core\\core.bin");
HS_FUNCTION_1(_hs_type_void, core_load_name, main_load_core_name, "loads debug game state from core\\<path>", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, core_save, main_save_core, "saves debug game state to core\\core.bin");
HS_FUNCTION_1(_hs_type_void, core_save_name, main_save_core_name, "saves debug game state to core\\<path>", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, core_load_game, main_game_load_from_core, "loads level and game state from core\\core.bin");
HS_FUNCTION_1(_hs_type_void, core_load_game_name, main_game_load_from_core_name, "loads level and game state from core\\<path>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, core_regular_upload_to_debug_server, game_state_toggle_periodic_uploading_to_debug_server, "toggle periodic core uploading to debug server", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, core_upload, game_state_upload_core, "saves the game state to disk core\\core.bin and uploads it to the debug server");
HS_FUNCTION_1(_hs_type_void, core_upload_name, game_state_upload_core_name, "saves the game state to disk core\\<path> and uploads it to the debug server", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, core_set_upload_option, game_state_set_test_options, "sets options for game state uploading (current options are 'default', 'repro', and 'stress'", _hs_type_string);
HS_FUNCTION_0(_hs_type_boolean, game_safe_to_save, game_safe_to_save, "returns FALSE if it would be a bad idea to save the player's game right now");
HS_FUNCTION_0(_hs_type_boolean, game_all_quiet, game_all_quiet, "returns FALSE if there are bad guys around, projectiles in the air, etc.");
HS_FUNCTION_0(_hs_type_boolean, game_safe_to_speak, game_safe_to_speak, "returns FALSE if it would be a bad idea to save the player's game right now");
HS_FUNCTION_0(_hs_type_void, game_save, game_save_safe, "checks to see if it is safe to save game, then saves (gives up after 8 seconds)");
HS_FUNCTION_0(_hs_type_void, game_save_cancel, game_save_cancel, "cancels any pending game_save, timeout or not");
HS_FUNCTION_0(_hs_type_void, game_save_no_timeout, game_save_no_timeout, "checks to see if it is safe to save game, then saves (this version never gives up)");
HS_FUNCTION_0(_hs_type_void, game_save_immediate, game_save_immediate, "disregards player's current situation and saves (BE VERY CAREFUL!)");
HS_FUNCTION_0(_hs_type_boolean, game_saving, game_saving, "checks to see if the game is trying to save the map.");
HS_FUNCTION_0(_hs_type_boolean, game_reverted, game_state_reverted, "don't use this for anything, you black-hearted bastards.");
HS_FUNCTION_1(_hs_type_void, sound_impulse_predict, scripted_sound_predict, "your mom part 2.", _hs_type_sound);
HS_FUNCTION_3(_hs_type_void, sound_impulse_start, scripted_sound_new, "plays an impulse sound from the specified source object (or \"none\"), with the specified scale.", _hs_type_sound, _hs_type_object, _hs_type_real);
HS_FUNCTION_1(_hs_type_long_integer, sound_impulse_time, scripted_sound_time, "returns the time remaining for the specified impulse sound.", _hs_type_sound);
HS_FUNCTION_1(_hs_type_void, sound_impulse_stop, scripted_sound_stop, "stops the specified impulse sound.", _hs_type_sound);
HS_FUNCTION_1(_hs_type_void, sound_looping_predict, scripted_foley_predict, "your mom.", _hs_type_looping_sound);
HS_FUNCTION_3(_hs_type_void, sound_looping_start, scripted_looping_sound_start, "plays a looping sound from the specified source object (or \"none\"), with the specified scale.", _hs_type_looping_sound, _hs_type_object, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, sound_looping_stop, scripted_looping_sound_stop, "stops the specified looping sound.", _hs_type_looping_sound);
HS_FUNCTION_2(_hs_type_void, sound_looping_set_scale, scripted_looping_sound_set_scale, "changes the scale of the sound (which should affect the volume) within the range 0 to 1.", _hs_type_looping_sound, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, sound_looping_set_alternate, scripted_looping_sound_set_alternate, "enables or disables the alternate loop/alternate end for a looping sound.", _hs_type_looping_sound, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, debug_sounds_enable, debug_sound_classes_enable, "enables or disabled all sound classes matching the substring.", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, debug_sounds_distances, debug_sound_classes_set_distances, "changes the minimum and maximum distances for all sound classes matching the substring.", _hs_type_string, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, debug_sounds_wet, debug_sound_classes_set_wet, "changes the reverb level for all sound classes matching the substring.", _hs_type_string, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, sound_class_set_gain, sound_class_set_gain, "changes the gain on the specified sound class(es) to the specified game over the specified number of ticks.", _hs_type_string, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, sound_enable, sound_enable, "enables or disables all sound.", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, vehicle_hover, vehicle_hover, "stops the vehicle from running real physics and runs fake hovering physics instead.", _hs_type_vehicle, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_long_integer, vehicle_count_bipeds_killed, vehicle_count_bipeds_killed, "returns how many people this vehicle has killed", _hs_type_vehicle);
HS_FUNCTION_1(_hs_type_boolean, show_hud, scripted_show_hud, "shows or hides the hud", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, show_hud_help_text, scripted_show_hud_help_text, "shows or hides the hud help text", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, show_hud_messages, scripted_show_hud_messages, "shows or hides the hud messages", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, enable_hud_help_flash, scripted_hud_set_flashing_state, "starts/stops the help text flashing", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, hud_help_flash_restart, scripted_hud_restart_flashing, "resets the timer for the help text flashing");
HS_FUNCTION_4(_hs_type_void, activate_nav_point_flag, hud_unit_activate_nav_point_with_flag, "activates a nav point type <string> attached to (local) player <unit> anchored to a flag with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_unit, _hs_type_cutscene_flag, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, activate_nav_point_object, hud_unit_activate_nav_point_with_object, "activates a nav point type <string> attached to (local) player <unit> anchored to an object with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_unit, _hs_type_object, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, activate_team_nav_point_flag, hud_activate_team_nav_point_with_flag, "activates a nav point type <string> attached to a team anchored to a flag with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_enum_team, _hs_type_cutscene_flag, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, activate_team_nav_point_object, hud_activate_team_nav_point_with_object, "activates a nav point type <string> attached to a team anchored to an object with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_enum_team, _hs_type_object, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, deactivate_nav_point_flag, hud_unit_deactivate_nav_point_with_flag, "deactivates a nav point type attached to a player <unit> anchored to a flag", _hs_type_unit, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, deactivate_nav_point_object, hud_unit_deactivate_nav_point_with_object, "deactivates a nav point type attached to a player <unit> anchored to an object", _hs_type_unit, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, deactivate_team_nav_point_flag, hud_deactivate_team_nav_point_with_flag, "deactivates a nav point type attached to a team anchored to a flag", _hs_type_enum_team, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, deactivate_team_nav_point_object, hud_deactivate_team_nav_point_with_object, "deactivates a nav point type attached to a team anchored to an object", _hs_type_enum_team, _hs_type_object);
HS_FUNCTION_0(_hs_type_void, cls, terminal_clear, "clears console text from the screen");
HS_FUNCTION_1(_hs_type_void, error_overflow_suppression, errors_overflow_suppression_enable, "enables or disables the suppression of error spamming", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, error_geometry_show, error_report_show_substring, "highlights all error geometry with a name that includes the given substring", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, error_geometry_hide, error_report_hide_substring, "hides all error geometry with a name that includes the given substring", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, error_geometry_show_all, error_report_show_all, "highlights all error geometry");
HS_FUNCTION_0(_hs_type_void, error_geometry_hide_all, error_report_hide_all, "hides all error geometry");
HS_FUNCTION_0(_hs_type_void, error_geometry_list, error_report_list, "prints out a list of all error geometry types and counts");
HS_FUNCTION_0(_hs_type_void, structure_lens_flares_place, structure_lens_flares_place, "places lens flares in the structure bsp");
HS_FUNCTION_3(_hs_type_void, player_effect_set_max_translation, scripted_player_effect_set_translation, "<x> <y> <z>", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, player_effect_set_max_rotation, scripted_player_effect_set_rotation, "<yaw> <pitch> <roll>", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, player_effect_set_max_rumble, scripted_player_effect_set_rumble, "<left> <right>", _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, player_effect_start, scripted_player_effect_start, "<max_intensity> <attack time>", _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, player_effect_stop, scripted_player_effect_stop, "<decay>", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, hud_show_health, scripted_hud_show_health, "hides/shows the health panel", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_blink_health, scripted_hud_blink_health, "starts/stops manual blinking of the health panel", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_show_shield, scripted_hud_show_shield, "hides/shows the shield panel", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_blink_shield, scripted_hud_blink_shield, "starts/stops manual blinking of the shield panel", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_show_motion_sensor, scripted_hud_show_motion_sensor, "hides/shows the motion sensor panel", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_blink_motion_sensor, scripted_hud_blink_motion_sensor, "starts/stops manual blinking of the motion sensor panel", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_show_crosshair, scripted_hud_show_crosshair, "hides/shows the weapon crosshair", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_show_ammo, scripted_hud_show_ammo, "hides/shows the weapon/grenade ammo counter", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, hud_clear_messages, scripted_hud_messages_clear, "clears all non-state messages on the hud");
HS_FUNCTION_1(_hs_type_void, hud_set_help_text, scripted_hud_set_state_message, "displays <message> as the help text", _hs_type_hud_message);
HS_FUNCTION_1(_hs_type_void, hud_set_objective_text, scripted_hud_set_objective, "sets <message> as the current objective", _hs_type_hud_message);
HS_FUNCTION_2(_hs_type_void, hud_set_timer_time, scripted_hud_set_timer_time, "sets the time for the timer to <short> minutes and <short> seconds, and starts and displays timer", _hs_type_short_integer, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, hud_set_timer_warning_time, scripted_hud_set_timer_warning_cutoff, "sets the warning time for the timer to <short> minutes and <short> seconds", _hs_type_short_integer, _hs_type_short_integer);
HS_FUNCTION_3(_hs_type_void, hud_set_timer_position, scripted_hud_set_timer_position, "sets the timer upper left position to (x, y)=>(<short>, <short>)", _hs_type_short_integer, _hs_type_short_integer, _hs_type_enum_hud_corner);
HS_FUNCTION_1(_hs_type_void, show_hud_timer, scripted_hud_show_timer, "displays the hud timer", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, pause_hud_timer, scripted_hud_pause_timer, "pauses or unpauses the hud timer", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_short_integer, hud_get_timer_ticks, scripted_hud_get_timer_ticks, "returns the ticks left on the hud timer");
HS_FUNCTION_1(_hs_type_void, time_code_show, scripted_hud_time_code_show, "shows the time code timer", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, time_code_start, scripted_hud_time_code_start, "starts/stops the time code timer", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, time_code_reset, scripted_hud_time_code_reset, "resets the time code timer");
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_include, rasterizer_profile_shaders_include, "", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_include_all, rasterizer_profile_shaders_include_all, "");
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_include_all_except, rasterizer_profile_shaders_include_all_except, "", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_exclude, rasterizer_profile_shaders_exclude, "", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_exclude_all, rasterizer_profile_shaders_exclude_all, "");
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_exclude_all_except, rasterizer_profile_shaders_exclude_all_except, "", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, rasterizer_debug_display_bitmap, rasterizer_debug_display_bitmap, "displays a bitmap", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, rasterizer_decals_flush, rasterizer_decals_flush, "flush all decals");
HS_FUNCTION_0(_hs_type_void, rasterizer_lens_flares_reset_for_new_map, rasterizer_lens_flares_reset_for_new_map, "");
HS_FUNCTION_2(_hs_type_void, script_screen_effect_set_value, rasterizer_script_screen_effect_set_value, "sets a screen effect script value", _hs_type_short_integer, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_screen_effect_start, rasterizer_screen_effect_start, "starts screen effect pass TRUE to clear", _hs_type_boolean);
HS_FUNCTION_5(_hs_type_void, cinematic_screen_effect_set_convolution, rasterizer_screen_effect_set_convolution, "sets the convolution effect", _hs_type_short_integer, _hs_type_short_integer, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_6(_hs_type_void, cinematic_screen_effect_set_filter, rasterizer_screen_effect_set_filter, "sets the filter effect", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_boolean, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, cinematic_screen_effect_set_filter_desaturation_tint, rasterizer_screen_effect_set_filter_desaturation_tint, "sets the desaturation filter tint color", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, cinematic_screen_effect_set_video, rasterizer_screen_effect_set_video, "sets the video effect: <noise intensity[0,1]>, <overbright: 0=none, 1=2x, 2=4x>", _hs_type_short_integer, _hs_type_real);
HS_FUNCTION_7(_hs_type_void, cinematic_screen_effect_set_depth_of_field, rasterizer_screen_effect_set_depth_of_field, "sets dof: <seperation dist>, <near blur lower bound> <upper bound> <time> <far blur lower bound> <upper bound> <time>", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, cinematic_screen_effect_bloom, rasterizer_screen_effect_bloom, "ALL-YOUR-BASE-ARE-BELONG-TO-US", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, cinematic_screen_effect_stop, rasterizer_screen_effect_stop, "returns control of the screen effects to the rest of the game");
HS_FUNCTION_1(_hs_type_void, cinematic_set_near_clip_distance, rasterizer_set_near_clip_distance, "", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_set_far_clip_distance, rasterizer_set_far_clip_distance, "", _hs_type_real);
HS_FUNCTION_3(_hs_type_void, cinematic_set_environment_map_attenuation, rasterizer_set_cinematic_environment_map_attenuation, "interpolates environment-map attenuation (on flagged shaders) from <low> to <high> over <time>", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_set_environment_map_bitmap, rasterizer_set_cinematic_environment_map_bitmap, "sets environment-map bitmap (on flagged shaders) instantly", _hs_type_bitmap);
HS_FUNCTION_0(_hs_type_void, cinematic_reset_environment_map_bitmap, rasterizer_reset_cinematic_environment_map_bitmap, "resets environment-map bitmap (on flagged shaders) to default instantly");
HS_FUNCTION_8(_hs_type_void, cinematic_set_environment_map_tint, rasterizer_set_cinematic_environment_map_tint, "perpendicular color: (red green blue brightness), parallel color: (red green blue brightness)... sets environment-map tint (on flagged shaders) instantly", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, cinematic_reset_environment_map_tint, rasterizer_reset_cinematic_environment_map_tint, "resets environment-map tint (on flagged shaders) to default instantly");
HS_FUNCTION_3(_hs_type_void, cinematic_layer, rasterizer_set_cinematic_layer, "interpolates the value of <cinematic layer x> from current position to <value> over <time>", _hs_type_long_integer, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, cinematic_dynamic_reflections, rasterizer_dynamic_reflect_set_state, "sets up dynamic reflections: <enabled: [true, false]> <filtering enabled: [true, false]>", _hs_type_boolean, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, enumerate_memory_units, enumerate_memory_units_test, "enumerate memory units");
HS_FUNCTION_0(_hs_type_void, delete_save_game_files, saved_game_files_delete_all_custom_profiles, "delete all custom profile files");
HS_FUNCTION_4(_hs_type_void, create_player_profile, player_profile_create_from_command_line, "create a player profile", _hs_type_string, _hs_type_short_integer, _hs_type_short_integer, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, ui_debug_load_main_menu, debug_user_interface_load_main_menu, "loads the main menu screen");
HS_FUNCTION_1(_hs_type_void, ui_debug_text_bounds, debug_enable_text_bounds, "toggle rendering of widget text boundaries", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, ui_dispose, user_interface_dispose_all_active_ui, "dispose of halo2 gameshell ui");
HS_FUNCTION_1(_hs_type_void, ui_debug_screen_tag, user_interface_test_screen, "test a ui screen", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, ui_transition_out_console_window, user_interface_test_transition_out_console_screen, "transition out any ui on the console window");
HS_FUNCTION_1(_hs_type_void, input_suppress_rumble, input_feedback_suppress, "disable the friggin' rumble", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, network_game_start_now, network_game_client_request_immediate_start, "another one for zach");
HS_FUNCTION_1(_hs_type_void, network_game_set_map_name, network_game_set_map_name_direct, "manually override the currently selected multiplayer map", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, update_remote_camera, remote_camera_force_update, "force synchronization of remote machine camera");
HS_FUNCTION_0(_hs_type_void, net_sim_reset, network_simulation_reset, "network simulation: resets the simulation state");
HS_FUNCTION_0(_hs_type_void, net_sim_spike_now, network_simulation_start_latency_spike, "network simulation: starts a latency spike immediately");
HS_FUNCTION_0(_hs_type_void, net_sim_dropspike_now, network_simulation_start_loss_spike, "network simulation: starts a packet loss spike immediately");
HS_FUNCTION_0(_hs_type_void, net_test_ping, network_test_ping, "network test: sends a ping");
HS_FUNCTION_0(_hs_type_void, net_test_channel_loopback, network_test_channels_loopback, "network test: creates loopback channels");
HS_FUNCTION_0(_hs_type_void, net_test_channel_delete, network_test_channels_delete, "network test: deletes all channels");
HS_FUNCTION_1(_hs_type_void, net_set_machine_name, network_set_machine_name_ascii, "sets the nickname of your xbox", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, play_bink_movie, play_bink_movie, "XYZZY", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, set_global_doppler_factor, platform_sound_set_global_doppler_factor, "new doppler factor: <real>", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, runtime_state_load, runtime_state_load_default, "loads runtime state from core\\runtime_state");
HS_FUNCTION_0(_hs_type_void, runtime_state_save, runtime_state_save_default, "saves runtime state to core\\runtime_state");
HS_FUNCTION_1(_hs_type_void, runtime_state_load_name, runtime_state_load_core, "loads runtime state from core\\<path>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, runtime_state_save_name, runtime_state_save_core, "saves runtime state to core\\<path>", _hs_type_string);

/* ---------- globals */

hs_function_definition const *hs_function_table[] =
{
	&begin_definition,
	&begin_random_definition,
	&if_definition,
	&cond_definition,
	&set_definition,
	&and_definition,
	&or_definition,
	&add_definition,
	&subtract_definition,
	&multiply_definition,
	&divide_definition,
	&min_definition,
	&max_definition,
	&equal_definition,
	&not_equal_definition,
	&gt_definition,
	&lt_definition,
	&gte_definition,
	&lte_definition,
	&sleep_definition,
	&sleep_forever_definition,
	&sleep_until_definition,
	&wake_definition,
	&inspect_definition,
	&object_to_unit_definition,
	&ai_debug_communication_suppress_definition,
	&ai_debug_communication_ignore_definition,
	&ai_debug_communication_focus_definition,
	&hs_not_definition,
	&hs_print_definition,
	&hs_players_definition,
	&hs_teleport_players_not_in_trigger_volume_definition,
	&scenario_trigger_volume_test_object_definition,
	&hs_trigger_volume_test_objects_any_definition,
	&hs_trigger_volume_test_objects_all_definition,
	&hs_object_list_get_element_definition,
	&object_list_count_definition,
	&hs_effect_new_definition,
	&hs_effect_new_from_object_marker_definition,
	&hs_damage_new_definition,
	&hs_damage_object_definition,
	&hs_sound_set_gain_definition,
	&hs_sound_get_gain_definition,
	&hs_object_create_definition,
	&hs_object_create_clone_definition,
	&hs_object_create_anew_definition,
	&hs_object_create_containing_definition,
	&hs_object_create_clone_containing_definition,
	&hs_object_create_anew_containing_definition,
	&hs_object_destroy_definition,
	&hs_object_destroy_containing_definition,
	&hs_object_destroy_all_definition,
	&hs_objects_delete_by_definition_definition,
	&object_set_ranged_attack_inhibited_definition,
	&object_set_melee_attack_inhibited_definition,
	&objects_dump_memory_definition,
	&object_scripting_set_collideable_definition,
	&object_scripting_set_shield_effect_definition,
	&objects_scripting_set_scale_definition,
	&objects_scripting_attach_definition,
	&objects_scripting_detach_definition,
	&object_scripting_set_velocity_definition,
	&object_scripting_set_velocity2_definition,
	&garbage_collect_now_definition,
	&garbage_collect_unsafe_definition,
	&object_cannot_take_damage_definition,
	&object_can_take_damage_definition,
	&object_cinematic_lod_definition,
	&object_cinematic_collision_definition,
	&hs_objects_predict_definition,
	&object_definition_predict_definition,
	&object_pvs_set_object_definition,
	&object_pvs_set_camera_point_definition,
	&object_pvs_clear_definition,
	&object_pvs_activate_definition,
	&hs_object_teleport_definition,
	&hs_object_set_facing_definition,
	&hs_object_set_shield_definition,
	&hs_object_set_permutation_definition,
	&hs_object_set_region_state_definition,
	&hs_objects_can_see_object_definition,
	&hs_objects_can_see_flag_definition,
	&hs_objects_distance_to_object_definition,
	&hs_objects_distance_to_flag_definition,
	&hs_recompile_definition,
	&hs_doc_definition,
	&hs_help_definition,
	&random_range_definition,
	&real_random_range_definition,
	&numeric_countdown_timer_set_definition,
	&numeric_countdown_timer_get_definition,
	&numeric_countdown_timer_stop_definition,
	&numeric_countdown_timer_restart_definition,
	&physics_set_gravity_earth_relative_definition,
	&breakable_surfaces_enable_definition,
	&breakable_surfaces_reset_definition,
	&recorded_animation_play_definition,
	&recorded_animation_play_and_delete_definition,
	&recorded_animation_play_and_hover_definition,
	&recorded_animation_kill_definition,
	&recorded_animation_get_time_left_definition,
	&lights_enable_definition,
	&scenery_get_animation_time_definition,
	&scenery_animation_start_definition,
	&scenery_animation_start_at_frame_definition,
	&scenery_animation_idle_definition,
	&render_effects_definition,
	&debug_pvs_definition,
	&unit_scripting_can_blink_definition,
	&unit_scripting_open_definition,
	&unit_scripting_close_definition,
	&unit_kill_definition,
	&unit_kill_silent_definition,
	&unit_get_custom_animation_time_definition,
	&unit_scripting_stop_custom_animation_definition,
	&unit_start_user_animation_definition,
	&unit_scripting_start_user_animation_list_definition,
	&unit_scripting_actively_controlled_definition,
	&unit_custom_animation_at_frame_definition,
	&unit_is_playing_custom_animation_definition,
	&unit_aim_without_turning_definition,
	&unit_set_emotion_definition,
	&unit_set_enterable_by_player_definition,
	&unit_scripting_enter_vehicle_definition,
	&unit_scripting_board_vehicle_definition,
	&unit_scripting_vehicle_test_seat_list_definition,
	&unit_scripting_vehicle_test_seat_definition,
	&unit_scripting_set_emotion_animation_definition,
	&unit_scripting_exit_vehicle_definition,
	&unit_scripting_exit_vehicle2_definition,
	&unit_scripting_set_maximum_vitality_definition,
	&units_scripting_set_maximum_vitality_definition,
	&unit_scripting_set_current_vitality_definition,
	&units_scripting_set_current_vitality_definition,
	&vehicle_scripting_load_magic_definition,
	&vehicle_scripting_unload_definition,
	&scripting_set_magic_base_seat_definition,
	&unit_scripting_set_seat_definition,
	&scripting_magic_melee_attack_definition,
	&unit_scripting_unit_riders_definition,
	&unit_scripting_unit_driver_definition,
	&unit_scripting_unit_gunner_definition,
	&unit_scripting_get_health_definition,
	&unit_scripting_get_shield_definition,
	&unit_scripting_get_grenade_count_definition,
	&unit_scripting_has_weapon_definition,
	&unit_scripting_has_weapon_readied_definition,
	&unit_scripting_doesnt_drop_items_definition,
	&unit_scripting_impervious_definition,
	&unit_scripting_suspended_definition,
	&units_set_desired_flashlight_state_definition,
	&unit_set_desired_flashlight_state_definition,
	&unit_get_current_flashlight_state_definition,
	&unit_add_starting_profile_equipment_definition,
	&device_set_never_appears_locked_definition,
	&device_set_power_definition,
	&device_get_power_definition,
	&device_set_desired_position_definition,
	&device_get_position_definition,
	&device_set_actual_position_definition,
	&device_group_get_value_definition,
	&device_group_set_desired_value_definition,
	&device_group_set_actual_value_definition,
	&device_one_sided_set_definition,
	&device_operates_automatically_set_definition,
	&device_group_change_only_once_more_set_definition,
	&cheat_all_powerups_definition,
	&cheat_all_weapons_definition,
	&cheat_all_vehicles_definition,
	&cheat_teleport_to_camera_definition,
	&cheat_active_camouflage_definition,
	&cheat_active_camouflage_by_user_definition,
	&cheats_load_definition,
	&ai_globals_set_ai_active_definition,
	&ai_globals_get_ai_active_definition,
	&ai_globals_dialogue_triggers_enabled_definition,
	&ai_globals_grenades_enabled_definition,
	&ai_scripting_get_object_definition,
	&ai_scripting_get_unit_definition,
	&ai_scripting_attach_unit_definition,
	&ai_scripting_attach_units_definition,
	&ai_scripting_detach_unit_definition,
	&ai_scripting_detach_units_definition,
	&ai_scripting_place_definition,
	&ai_scripting_place_in_vehicle_definition,
	&ai_scripting_kill_definition,
	&ai_scripting_kill_silent_definition,
	&ai_scripting_erase_definition,
	&ai_scripting_erase_all_definition,
	&ai_scripting_select_squad_definition,
	&ai_scripting_deselect_definition,
	&ai_scripting_set_deaf_definition,
	&ai_scripting_set_blind_definition,
	&ai_magically_see_squad_definition,
	&ai_magically_see_object_definition,
	&ai_scripting_timer_start_definition,
	&ai_scripting_timer_expire_definition,
	&ai_scripting_migrate_definition,
	&ai_scripting_allegiance_definition,
	&ai_scripting_allegiance_remove_definition,
	&ai_scripting_go_to_vehicle_definition,
	&ai_scripting_go_to_vehicle_override_definition,
	&ai_scripting_exit_vehicle_definition,
	&ai_scripting_braindead_definition,
	&ai_scripting_braindead_by_unit_definition,
	&ai_scripting_ignore_definition,
	&ai_scripting_prefer_target_definition,
	&ai_scripting_teleport_starting_location_definition,
	&ai_scripting_teleport_starting_location_if_unsupported_definition,
	&ai_scripting_renew_definition,
	&ai_scripting_force_active_definition,
	&ai_scripting_force_active_by_unit_definition,
	&ai_scripting_playfight_definition,
	&ai_scripting_reconnect_definition,
	&ai_scripting_vehicle_enterable_distance_definition,
	&ai_scripting_vehicle_enterable_team_definition,
	&ai_scripting_vehicle_enterable_actor_type_definition,
	&ai_scripting_vehicle_enterable_actors_definition,
	&ai_scripting_vehicle_enterable_disable_definition,
	&ai_scripting_look_at_object_definition,
	&ai_scripting_stop_looking_definition,
	&ai_scripting_automatic_migration_target_definition,
	&ai_scripting_conversation_stop_definition,
	&ai_scripting_conversation_advance_definition,
	&ai_scripting_berserk_definition,
	&ai_scripting_set_team_definition,
	&ai_scripting_allow_dormant_definition,
	&ai_scripting_is_attacking_definition,
	&ai_scripting_going_to_vehicle_definition,
	&ai_scripting_living_count_definition,
	&ai_scripting_living_fraction_definition,
	&ai_scripting_strength_definition,
	&ai_scripting_swarm_count_definition,
	&ai_scripting_nonswarm_count_definition,
	&object_list_from_ai_reference_definition,
	&ai_scripting_conversation_definition,
	&ai_scripting_conversation_line_definition,
	&ai_scripting_conversation_status_definition,
	&ai_scripting_allegiance_broken_definition,
	&ai_scripting_set_orders_definition,
	&pathfinding_data_generate_all_definition,
	&console_intersect_sectors_definition,
	&sector_link_between_definition,
	&ai_vehicle_overturned_definition,
	&ai_vehicle_flip_definition,
	&ai_vehicle_get_definition,
	&ai_scripting_render_paths_all_definition,
	&ai_scripting_load_magic_definition,
	&ai_attach_cs_definition,
	&ai_queue_cs_definition,
	&ai_stack_cs_definition,
	&ai_attach_joint_cs2_definition,
	&ai_attach_joint_cs3_definition,
	&cs_command_script_running_definition,
	&cs_command_script_queued_definition,
	&cs_number_queued_definition,
	&cs_switch_definition,
	&cs_transfer_replace_definition,
	&cs_transfer_stack_definition,
	&cs_transfer_queue_definition,
	&cs_fly_to_definition,
	&cs_fly_to2_definition,
	&cs_fly_to_and_face_definition,
	&cs_fly_to_and_face2_definition,
	&cs_fly_by_definition,
	&cs_fly_by2_definition,
	&cs_go_to_definition,
	&cs_go_to2_definition,
	&cs_go_by_definition,
	&cs_go_by2_definition,
	&cs_go_to_and_face_definition,
	&cs_look_definition,
	&cs_look_player_definition,
	&cs_look_object_definition,
	&cs_aim_definition,
	&cs_aim_player_definition,
	&cs_aim_object_definition,
	&cs_face_definition,
	&cs_face_player_definition,
	&cs_face_object_definition,
	&cs_move_in_direction_definition,
	&cs_pause_definition,
	&cs_shoot_at_target_definition,
	&cs_shoot_at_target2_definition,
	&cs_vehicle_speed_definition,
	&cs_grenade_definition,
	&cs_jump_definition,
	&cs_jump_to_point_definition,
	&cs_vocalize_definition,
	&cs_play_sound_definition,
	&cs_play_sound2_definition,
	&cs_play_sound3_definition,
	&cs_stop_sound_definition,
	&cs_start_custom_animation_definition,
	&cs_stop_custom_animation_definition,
	&cs_die_definition,
	&cs_teleport_definition,
	&cs_animate_definition,
	&cs_animation_mode_definition,
	&cs_crouch_definition,
	&cs_set_pathfinding_radius_definition,
	&cs_go_to_vehicle_definition,
	&cs_set_behavior_definition,
	&cs_formation_definition,
	&cs_ignore_obstacles_definition,
	&cs_turn_sharpness_definition,
	&cs_vehicle_speed_instantaneous_definition,
	&cs_abort_on_alert_definition,
	&cs_abort_on_damage_definition,
	&cs_enable_targeting_definition,
	&cs_enable_looking_definition,
	&cs_enable_moving_definition,
	&cs_set_style_definition,
	&cs_force_combat_status_definition,
	&cs_enable_pathfinding_failsafe_definition,
	&director_script_camera_definition,
	&scripted_camera_set_absolute_definition,
	&scripted_camera_set_definition,
	&scripted_camera_set_animation_definition,
	&scripted_camera_set_animation_relative_definition,
	&scripted_camera_set_first_person_definition,
	&scripted_camera_set_dead_definition,
	&scripted_camera_set_placement_relative_definition,
	&scripted_camera_set_placement_absolute_definition,
	&scripted_camera_time_definition,
	&director_save_camera_definition,
	&director_load_camera_definition,
	&scripted_camera_set_pan_definition,
	&scripted_camera_pan_definition,
	&game_time_set_speed_definition,
	&game_time_get_definition,
	&game_difficulty_level_get_ignore_easy_definition,
	&game_difficulty_level_get_definition,
	&player_control_unzoom_all_definition,
	&player_input_enable_definition,
	&scripted_player_control_set_camera_control_definition,
	&player_control_action_test_reset_definition,
	&player_control_action_test_jump_definition,
	&player_control_action_test_primary_trigger_definition,
	&player_control_action_test_grenade_trigger_definition,
	&player_control_action_test_zoom_definition,
	&player_control_action_test_rotate_weapons_definition,
	&player_control_action_test_rotate_grenades_definition,
	&player_control_action_test_action_definition,
	&player_control_action_test_accept_definition,
	&player_control_action_test_cancel_definition,
	&player_control_action_test_look_relative_up_definition,
	&player_control_action_test_look_relative_down_definition,
	&player_control_action_test_look_relative_left_definition,
	&player_control_action_test_look_relative_right_definition,
	&player_control_action_test_look_relative_all_directions_definition,
	&player_control_action_test_move_relative_all_directions_definition,
	&player_control_action_test_start_definition,
	&player_control_action_test_back_definition,
	&test_player_teleport_definition,
	&main_reset_map_definition,
	&scenario_switch_structure_bsp_definition,
	&global_structure_bsp_index_get_definition,
	&main_crash_definition,
	&main_print_version_definition,
	&movie_record_definition,
	&screenshot_single_definition,
	&screenshot_multiple_definition,
	&main_menu_launch_definition,
	&main_game_launch_legacy_definition,
	&main_game_halt_definition,
	&main_game_launch_set_multiplayer_variant_definition,
	&main_game_launch_set_multiplayer_splitscreen_count_definition,
	&main_game_launch_set_difficulty_definition,
	&main_game_launch_set_coop_player_count_definition,
	&main_game_launch_definition,
	&texture_cache_flush_definition,
	&geometry_cache_flush_definition,
	&sound_cache_flush_definition,
	&debug_dump_memory_definition,
	&debug_dump_memory_by_file_definition,
	&debug_dump_memory_for_file_definition,
	&tag_groups_dump_memory_definition,
	&tags_verify_all_definition,
	&profile_reset_definition,
	&profile_sections_activate_definition,
	&profile_sections_deactivate_definition,
	&profile_set_mode_by_name_definition,
	&damage_control_get_definition,
	&damage_control_set_definition,
	&ai_profile_change_render_spray_definition,
	&ai_debug_sound_point_set_definition,
	&ai_debug_vocalize_definition,
	&ai_debug_teleport_to_definition,
	&ai_debug_speak_definition,
	&ai_debug_speak_list_definition,
	&player_effect_screen_fade_in_definition,
	&player_effect_screen_fade_out_definition,
	&cinematic_start_definition,
	&cinematic_stop_definition,
	&cinematic_skip_start_definition,
	&cinematic_skip_stop_definition,
	&cinematic_show_letterbox_definition,
	&cinematic_set_title_definition,
	&cinematic_set_title_delayed_definition,
	&cinematic_suppress_bsp_object_creation_definition,
	&cinematic_dolly_start_definition,
	&cinematic_dolly_stop_definition,
	&attract_mode_start_definition,
	&main_won_map_definition,
	&game_lost_definition,
	&game_is_cooperative_definition,
	&main_skip_time_definition,
	&main_revert_map_definition,
	&main_save_map_definition,
	&main_load_core_definition,
	&main_load_core_name_definition,
	&main_save_core_definition,
	&main_save_core_name_definition,
	&main_game_load_from_core_definition,
	&main_game_load_from_core_name_definition,
	&game_state_toggle_periodic_uploading_to_debug_server_definition,
	&game_state_upload_core_definition,
	&game_state_upload_core_name_definition,
	&game_state_set_test_options_definition,
	&game_safe_to_save_definition,
	&game_all_quiet_definition,
	&game_safe_to_speak_definition,
	&game_save_safe_definition,
	&game_save_cancel_definition,
	&game_save_no_timeout_definition,
	&game_save_immediate_definition,
	&game_saving_definition,
	&game_state_reverted_definition,
	&scripted_sound_predict_definition,
	&scripted_sound_new_definition,
	&scripted_sound_time_definition,
	&scripted_sound_stop_definition,
	&scripted_foley_predict_definition,
	&scripted_looping_sound_start_definition,
	&scripted_looping_sound_stop_definition,
	&scripted_looping_sound_set_scale_definition,
	&scripted_looping_sound_set_alternate_definition,
	&debug_sound_classes_enable_definition,
	&debug_sound_classes_set_distances_definition,
	&debug_sound_classes_set_wet_definition,
	&sound_class_set_gain_definition,
	&sound_enable_definition,
	&vehicle_hover_definition,
	&vehicle_count_bipeds_killed_definition,
	&scripted_show_hud_definition,
	&scripted_show_hud_help_text_definition,
	&scripted_show_hud_messages_definition,
	&scripted_hud_set_flashing_state_definition,
	&scripted_hud_restart_flashing_definition,
	&hud_unit_activate_nav_point_with_flag_definition,
	&hud_unit_activate_nav_point_with_object_definition,
	&hud_activate_team_nav_point_with_flag_definition,
	&hud_activate_team_nav_point_with_object_definition,
	&hud_unit_deactivate_nav_point_with_flag_definition,
	&hud_unit_deactivate_nav_point_with_object_definition,
	&hud_deactivate_team_nav_point_with_flag_definition,
	&hud_deactivate_team_nav_point_with_object_definition,
	&terminal_clear_definition,
	&errors_overflow_suppression_enable_definition,
	&error_report_show_substring_definition,
	&error_report_hide_substring_definition,
	&error_report_show_all_definition,
	&error_report_hide_all_definition,
	&error_report_list_definition,
	&structure_lens_flares_place_definition,
	&scripted_player_effect_set_translation_definition,
	&scripted_player_effect_set_rotation_definition,
	&scripted_player_effect_set_rumble_definition,
	&scripted_player_effect_start_definition,
	&scripted_player_effect_stop_definition,
	&scripted_hud_show_health_definition,
	&scripted_hud_blink_health_definition,
	&scripted_hud_show_shield_definition,
	&scripted_hud_blink_shield_definition,
	&scripted_hud_show_motion_sensor_definition,
	&scripted_hud_blink_motion_sensor_definition,
	&scripted_hud_show_crosshair_definition,
	&scripted_hud_show_ammo_definition,
	&scripted_hud_messages_clear_definition,
	&scripted_hud_set_state_message_definition,
	&scripted_hud_set_objective_definition,
	&scripted_hud_set_timer_time_definition,
	&scripted_hud_set_timer_warning_cutoff_definition,
	&scripted_hud_set_timer_position_definition,
	&scripted_hud_show_timer_definition,
	&scripted_hud_pause_timer_definition,
	&scripted_hud_get_timer_ticks_definition,
	&scripted_hud_time_code_show_definition,
	&scripted_hud_time_code_start_definition,
	&scripted_hud_time_code_reset_definition,
	&rasterizer_profile_shaders_include_definition,
	&rasterizer_profile_shaders_include_all_definition,
	&rasterizer_profile_shaders_include_all_except_definition,
	&rasterizer_profile_shaders_exclude_definition,
	&rasterizer_profile_shaders_exclude_all_definition,
	&rasterizer_profile_shaders_exclude_all_except_definition,
	&rasterizer_debug_display_bitmap_definition,
	&rasterizer_decals_flush_definition,
	&rasterizer_lens_flares_reset_for_new_map_definition,
	&rasterizer_script_screen_effect_set_value_definition,
	&rasterizer_screen_effect_start_definition,
	&rasterizer_screen_effect_set_convolution_definition,
	&rasterizer_screen_effect_set_filter_definition,
	&rasterizer_screen_effect_set_filter_desaturation_tint_definition,
	&rasterizer_screen_effect_set_video_definition,
	&rasterizer_screen_effect_set_depth_of_field_definition,
	&rasterizer_screen_effect_bloom_definition,
	&rasterizer_screen_effect_stop_definition,
	&rasterizer_set_near_clip_distance_definition,
	&rasterizer_set_far_clip_distance_definition,
	&rasterizer_set_cinematic_environment_map_attenuation_definition,
	&rasterizer_set_cinematic_environment_map_bitmap_definition,
	&rasterizer_reset_cinematic_environment_map_bitmap_definition,
	&rasterizer_set_cinematic_environment_map_tint_definition,
	&rasterizer_reset_cinematic_environment_map_tint_definition,
	&rasterizer_set_cinematic_layer_definition,
	&rasterizer_dynamic_reflect_set_state_definition,
	&enumerate_memory_units_test_definition,
	&saved_game_files_delete_all_custom_profiles_definition,
	&player_profile_create_from_command_line_definition,
	&debug_user_interface_load_main_menu_definition,
	&debug_enable_text_bounds_definition,
	&user_interface_dispose_all_active_ui_definition,
	&user_interface_test_screen_definition,
	&user_interface_test_transition_out_console_screen_definition,
	&input_feedback_suppress_definition,
	&network_game_client_request_immediate_start_definition,
	&network_game_set_map_name_direct_definition,
	&remote_camera_force_update_definition,
	&network_simulation_reset_definition,
	&network_simulation_start_latency_spike_definition,
	&network_simulation_start_loss_spike_definition,
	&network_test_ping_definition,
	&network_test_channels_loopback_definition,
	&network_test_channels_delete_definition,
	&network_set_machine_name_ascii_definition,
	&play_bink_movie_definition,
	&platform_sound_set_global_doppler_factor_definition,
	&runtime_state_load_default_definition,
	&runtime_state_save_default_definition,
	&runtime_state_load_core_definition,
	&runtime_state_save_core_definition
};

long const hs_function_table_count = NUMBEROF(hs_function_table);
