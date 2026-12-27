/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "animations/animation_definitions.h"
#include "bink/bink_playback.h"
#include "cache/animation_cache.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_platform.h"
#include "cseries/upload_debug.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "data_mining/data_mining.h"
#include "devices/devices.h"
#include "editor/editor_flags.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_king.h"
#include "game/game_engine_spawning.h"
#include "game/game_results.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_training.h"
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
#include "interface/new_hud.h"
#include "interface/terminal.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_objectives.h"
#include "items/weapons.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_screenshot.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_utilities.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/voice_xbox.h"
#include "networking/tools/network_debug_dump.h"
#include "networking/tools/network_webstats.h"
#include "networking/tools/remote_command.h"
#include "objects/damage.h"
#include "objects/lights.h"
#include "objects/object_scripting.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/havok.h"
#include "physics/havok_debug.h"
#include "physics/havok_dump.h"
#include "physics/physics_constants.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "render/render.h"
#include "render/render_debug_structure.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_texture_camera.h"
#include "render/render_weather.h"
#include "camera/observer.h"
#include "decorators/decorators.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "scenario/scenario_interpolators.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "simulation/simulation.h"
#include "sound/game_sound.h"
#include "sound/game_sound_player_effects.h"
#include "sound/sound_classes.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_manager.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_groups.h"
#include "test/memory_profiling.h"
#include "test/test_video.h"
#include "test/test_xcr.h"
#include "test/web_functions.h"
#include "text/font_cache.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicles.h"

#ifdef _XBOX
#include "sound/platform_sound_effects_xbox.h"
#endif

/* ---------- constants */

#define HS_FUNCTION_H "e:\\h2v\\main\\source\\hs\\hs_function.h"

#define hs_random_range(lower_bound, upper_bound) _random_range(get_random_seed_address(), "hs-random-range", HS_FUNCTION_H, 175, (lower_bound), (upper_bound))
#define hs_real_random_range(lower_bound, upper_bound) _real_random_range(get_random_seed_address(), "hs-real-random-range", HS_FUNCTION_H, 176, (lower_bound), (upper_bound))
#define main_switch_structure_bsp_alias(structure_bsp_index) main_switch_structure_bsp(structure_bsp_index)

#define HS_C_TYPE(type) HS_C_TYPE_##type

#define HS_C_TYPE__hs_type_boolean bool
#define HS_C_TYPE__hs_type_real real
#define HS_C_TYPE__hs_type_short_integer short
#define HS_C_TYPE__hs_type_long_integer long
#define HS_C_TYPE__hs_type_string char const *
#define HS_C_TYPE__hs_type_script short
#define HS_C_TYPE__hs_type_string_id string_id
#define HS_C_TYPE__hs_type_unit_seat_mapping long
#define HS_C_TYPE__hs_type_trigger_volume short
#define HS_C_TYPE__hs_type_cutscene_flag short
#define HS_C_TYPE__hs_type_cutscene_camera_point short
#define HS_C_TYPE__hs_type_cutscene_title short
#define HS_C_TYPE__hs_type_cutscene_recording short
#define HS_C_TYPE__hs_type_device_group long
#define HS_C_TYPE__hs_type_ai long
#define HS_C_TYPE__hs_type_ai_command_list short
#define HS_C_TYPE__hs_type_ai_command_script short
#define HS_C_TYPE__hs_type_ai_behavior short
#define HS_C_TYPE__hs_type_ai_orders short
#define HS_C_TYPE__hs_type_starting_profile short
#define HS_C_TYPE__hs_type_conversation short
#define HS_C_TYPE__hs_type_structure_bsp short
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
#define HS_C_TYPE__hs_type_damage_effect long
#define HS_C_TYPE__hs_type_object_definition long
#define HS_C_TYPE__hs_type_bitmap long
#define HS_C_TYPE__hs_type_shader long
#define HS_C_TYPE__hs_type_render_model_definition long
#define HS_C_TYPE__hs_type_structure_bsp_definition long
#define HS_C_TYPE__hs_type_structure_lightmap_definition long
#define HS_C_TYPE__hs_type_enum_game_difficulty short
#define HS_C_TYPE__hs_type_enum_team short
#define HS_C_TYPE__hs_type_enum_actor_type short
#define HS_C_TYPE__hs_type_enum_hud_corner short
#define HS_C_TYPE__hs_type_enum_model_state short
#define HS_C_TYPE__hs_type_enum_network_event short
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

#define HS_EVALUATE_COMMAND_SCRIPT_0(return_type, function, call) \
static void function##_evaluate( \
	short function_index, \
	long thread_index, \
	bool initialize) \
{ \
	hs_thread *thread; \
 \
	call; \
	hs_return(thread_index, 0); \
 \
	thread = DATUM_GET(hs_thread_data, thread_index, hs_thread); \
	thread->sleep_until = HS_SLEEP_COMMAND_SCRIPT_ATOM; \
 \
	return; \
}

/* Functions that do nothing in this build. */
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

#define HS_FUNCTION_COMMAND_SCRIPT_0(return_type, name, function, documentation) \
HS_EVALUATE_COMMAND_SCRIPT_0(return_type, function, function()) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	FLAG(_hs_function_flag_command_script_atom), \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	0 \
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

#define HS_FUNCTION_STUB_0(return_type, name, function, documentation) \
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

#define HS_FUNCTION_STUB_1(return_type, name, function, documentation, type0) \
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

#define HS_FUNCTION_STUB_2(return_type, name, function, documentation, type0, type1) \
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
	2, \
	{type0, type1} \
}

#define HS_FUNCTION_STUB_3(return_type, name, function, documentation, type0, type1, type2) \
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
	3, \
	{type0, type1, type2} \
}

#define HS_FUNCTION_STUB_4(return_type, name, function, documentation, type0, type1, type2, type3) \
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
	4, \
	{type0, type1, type2, type3} \
}

#define HS_FUNCTION_STUB_5(return_type, name, function, documentation, type0, type1, type2, type3, type4) \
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
	5, \
	{type0, type1, type2, type3, type4} \
}

#define HS_FUNCTION_COMMAND_SCRIPT_STUB_0(return_type, name, function, documentation) \
HS_EVALUATE_STUB(return_type, function) \
static hs_function_definition const function##_definition = \
{ \
	return_type, \
	#name, \
	FLAG(_hs_function_flag_command_script_atom), \
	hs_macro_function_parse, \
	function##_evaluate, \
	documentation, \
	NULL, \
	0 \
}

#define HS_FUNCTION_COMMAND_SCRIPT_STUB_1(return_type, name, function, documentation, type0) \
HS_EVALUATE_STUB(return_type, function) \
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

#define HS_FUNCTION_COMMAND_SCRIPT_STUB_2(return_type, name, function, documentation, type0, type1) \
HS_EVALUATE_STUB(return_type, function) \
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

#define HS_FUNCTION_COMMAND_SCRIPT_STUB_3(return_type, name, function, documentation, type0, type1, type2) \
HS_EVALUATE_STUB(return_type, function) \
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

#define HS_FUNCTION_COMMAND_SCRIPT_STUB_4(return_type, name, function, documentation, type0, type1, type2, type3) \
HS_EVALUATE_STUB(return_type, function) \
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

/* Functions that only the debug build has: elsewhere they do nothing. */
#ifdef DEBUG
#define HS_FUNCTION_DEBUG_0 HS_FUNCTION_0
#define HS_FUNCTION_DEBUG_1 HS_FUNCTION_1
#define HS_FUNCTION_DEBUG_2 HS_FUNCTION_2
#else
#define HS_FUNCTION_DEBUG_0 HS_FUNCTION_STUB_0
#define HS_FUNCTION_DEBUG_1 HS_FUNCTION_STUB_1
#define HS_FUNCTION_DEBUG_2 HS_FUNCTION_STUB_2
#endif

/* These do something only in the tag builds. */
#ifdef TAG_BUILD
#define HS_FUNCTION_TAG_0 HS_FUNCTION_0
#define HS_FUNCTION_TAG_1 HS_FUNCTION_1
#else
#define HS_FUNCTION_TAG_0 HS_FUNCTION_STUB_0
#define HS_FUNCTION_TAG_1 HS_FUNCTION_STUB_1
#endif

/* These do something only in the game. */
#ifdef TAG_BUILD
#define HS_FUNCTION_GAME_0 HS_FUNCTION_STUB_0
#define HS_FUNCTION_GAME_1 HS_FUNCTION_STUB_1
#define HS_FUNCTION_GAME_2 HS_FUNCTION_STUB_2
#define HS_FUNCTION_GAME_3 HS_FUNCTION_STUB_3
#define HS_FUNCTION_GAME_4 HS_FUNCTION_STUB_4
#define HS_FUNCTION_GAME_5 HS_FUNCTION_STUB_5
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_0 HS_FUNCTION_COMMAND_SCRIPT_STUB_0
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_1 HS_FUNCTION_COMMAND_SCRIPT_STUB_1
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_2 HS_FUNCTION_COMMAND_SCRIPT_STUB_2
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_3 HS_FUNCTION_COMMAND_SCRIPT_STUB_3
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_4 HS_FUNCTION_COMMAND_SCRIPT_STUB_4
#else
#define HS_FUNCTION_GAME_0 HS_FUNCTION_0
#define HS_FUNCTION_GAME_1 HS_FUNCTION_1
#define HS_FUNCTION_GAME_2 HS_FUNCTION_2
#define HS_FUNCTION_GAME_3 HS_FUNCTION_3
#define HS_FUNCTION_GAME_4 HS_FUNCTION_4
#define HS_FUNCTION_GAME_5 HS_FUNCTION_5
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_0 HS_FUNCTION_COMMAND_SCRIPT_0
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_1 HS_FUNCTION_COMMAND_SCRIPT_1
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_2 HS_FUNCTION_COMMAND_SCRIPT_2
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_3 HS_FUNCTION_COMMAND_SCRIPT_3
#define HS_FUNCTION_COMMAND_SCRIPT_GAME_4 HS_FUNCTION_COMMAND_SCRIPT_4
#endif

/* These do something only on the Xbox. */
#ifdef _XBOX
#define HS_FUNCTION_XBOX_0 HS_FUNCTION_0
#else
#define HS_FUNCTION_XBOX_0 HS_FUNCTION_STUB_0
#endif

/* ---------- prototypes */

void hs_object_definition_predict_old(long definition_index);
void rasterizer_disable_lightmap_shadows(bool disable);
void hs_weather_start(real transition_time);
void hs_weather_stop(real transition_time);
void hs_weather_set_intensity(real transition_time, real intensity);
void scripting_game_sound_suppress_ambience_update_on_revert(void);
void user_interface_test_error_ok(short error_code);
void user_interface_test_error_ok_cancel(short error_code);
void user_interface_test_confirmation(short error_code);
void clan_data_cache_flush(void);
// 2007: the names of these are ours, after the names that the scripts use; the functions are in the files of sound, rasterizer, render, main and interface
void sound_set_trace_callback_level(long level);
void sound_dump_miles_debug(void);
void rasterizer_decal_depth_bias(real bias);
void rasterizer_decal_depth_bias_slope_scale(real scale);
void rasterizer_hud_ten_foot(short hud_type);
void rasterizer_blur(short quality);
void scenario_dump_scenario_signature_enable(void);
void scenario_force_signature_failure_enable(void);
void scenario_force_name_failure_enable(void);
void scenario_ignore_failures_enable(void);
void scenario_dump_scenario_signature_disable(void);
void scenario_force_signature_failure_disable(void);
void scenario_force_name_failure_disable(void);
void scenario_ignore_failures_disable(void);
void loading_screen_fade_to_white(void);
void rasterizer_debug_frame_usage(bool enable);
void rasterizer_debug_crap_pixel_shader(bool enable);
void enable_render_light_suppressor(void);
void disable_render_light_suppressor(void);
#ifndef TAG_BUILD
void ai_scripting_overcomes_oversteer(long ai_index, bool overcomes_oversteer);
bool bink_playback_done(void);
void hopper_verify_force_failures_enable(void);
void hopper_verify_ignore_failures_enable(void);
void hopper_verify_force_failures_disable(void);
void hopper_verify_ignore_failures_disable(void);
void network_webstats_test_submit(char const *player_name);
void test_cheating_detect(void);
void test_network_storage_simulate(char const *file, char const *mode);
void test_web_event_local_cheater(void);
void test_web_event_remote_cheater(char const *gamertag);
void user_interface_set_automation_desired_controller_player_profile(short controller, char const *profile_name, char const *gamertag);
#endif
#ifdef TAG_BUILD
void decorator_rebuild_all(void);
void dump_loaded_tags(void);
void error_report_hide_all(void);
void error_report_hide_substring(char const *substring);
void error_report_list(void);
void error_report_show_all(void);
void error_report_show_substring(char const *substring);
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

/* ---------- public code */

void online_message_send_test(long controller_from, long controller_to, char const *message)
{
}

HS_FUNCTION_1(_hs_type_boolean, not, hs_not, "returns the opposite of the expression.", _hs_type_boolean);
HS_FUNCTION_3(_hs_type_real, pin, hs_pin, "returns the first value pinned between the second two", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, print, hs_print, "prints a string to the console.", _hs_type_string);
HS_FUNCTION_0(_hs_type_object_list, players, hs_players, "returns a list of the players");
HS_FUNCTION_1(_hs_type_void, kill_volume_enable, scenario_kill_trigger_volume_enable, "enables a kill volume", _hs_type_trigger_volume);
HS_FUNCTION_1(_hs_type_void, kill_volume_disable, scenario_kill_trigger_volume_disable, "disables a kill volume", _hs_type_trigger_volume);
HS_FUNCTION_2(_hs_type_void, volume_teleport_players_not_inside, hs_teleport_players_not_in_trigger_volume, "moves all players outside a specified trigger volume to a specified flag.", _hs_type_trigger_volume, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_boolean, volume_test_object, scenario_trigger_volume_test_object, "returns true if the specified object is within the specified volume.", _hs_type_trigger_volume, _hs_type_object);
HS_FUNCTION_2(_hs_type_boolean, volume_test_objects, hs_trigger_volume_test_objects_any, "returns true if any of the specified objects are within the specified volume. trigger volume must have been postprocessed", _hs_type_trigger_volume, _hs_type_object_list);
HS_FUNCTION_2(_hs_type_boolean, volume_test_objects_all, hs_trigger_volume_test_objects_all, "returns true if any of the specified objects are within the specified volume. trigger volume must have been postprocessed", _hs_type_trigger_volume, _hs_type_object_list);
HS_FUNCTION_1(_hs_type_object_list, volume_return_objects, scenario_trigger_volume_return_objects, "returns list of objects in volume or (max 128).", _hs_type_trigger_volume);
HS_FUNCTION_2(_hs_type_object_list, volume_return_objects_by_type, scenario_trigger_volume_return_objects_by_type, "returns list of objects in volume or (max 128).", _hs_type_trigger_volume, _hs_type_long_integer);
HS_FUNCTION_2(_hs_type_object, list_get, hs_object_list_get_element, "returns an item in an object list.", _hs_type_object_list, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_short_integer, list_count, object_list_count, "returns the number of objects in a list", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_short_integer, list_count_not_dead, object_list_count_not_dead, "returns the number of objects in a list that aren't dead", _hs_type_object_list);
HS_FUNCTION_2(_hs_type_void, effect_new, hs_effect_new, "starts the specified effect at the specified flag.", _hs_type_effect, _hs_type_cutscene_flag);
HS_FUNCTION_3(_hs_type_void, effect_new_on_object_marker, hs_effect_new_from_object_marker, "starts the specified effect on the specified object at the specified marker.", _hs_type_effect, _hs_type_object, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_void, damage_new, hs_damage_new, "causes the specified damage at the specified flag.", _hs_type_damage, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, damage_object, hs_damage_object, "causes the specified damage at the specified object.", _hs_type_damage, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, damage_objects, hs_damage_object_list, "causes the specified damage at the specified object list.", _hs_type_damage, _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, damage_players, hs_damage_players, "damages all players with the given damage effect", _hs_type_damage);
HS_FUNCTION_1(_hs_type_void, object_create, hs_object_create, "creates an object from the scenario.", _hs_type_object_name);
HS_FUNCTION_1(_hs_type_void, object_create_clone, hs_object_create_clone, "creates an object, potentially resulting in multiple objects if it already exists.", _hs_type_object_name);
HS_FUNCTION_1(_hs_type_void, object_create_anew, hs_object_create_anew, "creates an object, destroying it first if it already exists.", _hs_type_object_name);
HS_FUNCTION_1(_hs_type_void, object_create_containing, hs_object_create_containing, "creates all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, object_create_clone_containing, hs_object_create_clone_containing, "creates clones for all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, object_create_anew_containing, hs_object_create_anew_containing, "creates anew all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, object_destroy, hs_object_destroy, "destroys an object.", _hs_type_object);
HS_FUNCTION_1(_hs_type_void, object_destroy_containing, hs_object_destroy_containing, "destroys all objects from the scenario whose names contain the given substring.", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, object_destroy_all, hs_object_destroy_all, "destroys all non player objects.");
HS_FUNCTION_1(_hs_type_void, object_destroy_type_mask, hs_object_destroy_all_type_mask, "destroys all objects matching the type mask", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, objects_delete_by_definition, hs_objects_delete_by_definition, "deletes all objects of type <definition>", _hs_type_object_definition);
HS_FUNCTION_2(_hs_type_void, object_hide, hs_object_hide, "hides or shows the object passed in", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_set_shadowless, hs_object_set_shadowless, "set/reset shadow castingness of object", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_function_set, scripted_object_function_set, "sets a global object function (0-3) to value", _hs_type_long_integer, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, object_set_function_variable, object_scripting_set_function_variable, "sets funciton variable for sin-o-matic use", _hs_type_object, _hs_type_string_id, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, object_clear_function_variable, object_scripting_clear_function_variable, "clears one funciton variables for sin-o-matic use", _hs_type_object, _hs_type_string_id);
HS_FUNCTION_1(_hs_type_void, object_clear_all_function_variables, object_scripting_clear_all_function_variables, "clears all funciton variables for sin-o-matic use", _hs_type_object);
HS_FUNCTION_2(_hs_type_void, object_dynamic_simulation_disable, object_scripting_dynamic_simulation_disable, "disabled dynamic simulation for this object (makes it fixed)", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_set_phantom_power, object_scripting_set_phantom_power, "sets phantom power to be latched at 1.0f or 0.0f", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, object_wake_physics, object_scripting_wake_physics, "wakes physics of an object.  For example it would make an usupported crate fall", _hs_type_object);
HS_FUNCTION_2(_hs_type_void, object_set_ranged_attack_inhibited, object_set_ranged_attack_inhibited, "FALSE prevents object from using ranged attack", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_set_melee_attack_inhibited, object_set_melee_attack_inhibited, "FALSE prevents object from using melee attack", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, objects_dump_memory, objects_dump_memory, "debugs object memory usage");
HS_FUNCTION_1(_hs_type_real, object_get_health, object_scripting_get_health, "returns the health [0,1] of the object, returns -1 if the object does not exist", _hs_type_object);
HS_FUNCTION_1(_hs_type_real, object_get_shield, object_scripting_get_shield, "returns the shield [0,1] of the object, returns -1 if the object does not exist", _hs_type_object);
HS_FUNCTION_3(_hs_type_void, object_set_shield_effect, object_scripting_set_shield_effect, "sets the shield response effect (not current shield amount) to a given value over the given number of seconds (cinematic use only, remember to call (object_set_shield_effect 0 0) after use!)", _hs_type_object, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, object_set_physics, object_scripting_set_physics, "prevents an object from running physics or colliding with any other objects", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_object, object_get_parent, object_scripting_get_parent, "returns the parent of the given object", _hs_type_object);
HS_FUNCTION_4(_hs_type_void, objects_attach, objects_scripting_attach, "attaches the second object to the first both strings can be empty", _hs_type_object, _hs_type_string_id, _hs_type_object, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_object, object_at_marker, object_at_marker, "returns the object attached to the marker of the given parent object", _hs_type_object, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_void, objects_detach, objects_scripting_detach, "detaches from the given parent object the given child object", _hs_type_object, _hs_type_object);
HS_FUNCTION_3(_hs_type_void, object_set_scale, objects_scripting_set_scale, "sets the scale for a given object and interpolates over the given number of frames to achieve that scale", _hs_type_object, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, object_set_velocity, object_scripting_set_velocity, "Sets the (object-relative) forward velocity of the given object", _hs_type_object, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, object_set_velocity, object_scripting_set_velocity2, "Sets the (object-relative) velocity of the given object", _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, object_set_deleted_when_deactivated, object_scripting_set_deleted_when_deactivated, "when this object deactivates it will be deleted", _hs_type_object);
HS_FUNCTION_2(_hs_type_void, object_copy_player_appearance, object_scripting_copy_player_appearance, "copy appearance into object from player n (starts counting from 0)", _hs_type_object, _hs_type_long_integer);
HS_FUNCTION_2(_hs_type_boolean, object_model_target_destroyed, object_model_target_destroyed, "returns TRUE if the specified model target is destroyed", _hs_type_object, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_short_integer, object_model_targets_destroyed, object_model_targets_destroyed, "returns TRUE if the specified model target is destroyed", _hs_type_object, _hs_type_string_id);
HS_FUNCTION_3(_hs_type_void, object_damage_damage_section, object_damage_damage_section, "applies damage to a damage section, causing all manner of effects/constraint breakage to occur", _hs_type_object, _hs_type_string_id, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, object_cannot_die, object_scripting_cannot_die, "Set whether the object can die from damage or not (as opposed to by scripting)", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, object_vitality_pinned, object_scripting_vitality_pinned, "returns TRUE if the object's vitality is currently pinned at some minimum value because it cannot die.", _hs_type_object);
HS_FUNCTION_0(_hs_type_void, garbage_collect_now, garbage_collect_now, "causes all garbage objects except those visible to a player to be collected immediately");
HS_FUNCTION_0(_hs_type_void, garbage_collect_unsafe, garbage_collect_unsafe, "forces all garbage objects to be collected immediately, even those visible to a player (dangerous!)");
HS_FUNCTION_0(_hs_type_void, garbage_collect_multiplayer, game_engine_garbage_collect, "runs multiplayer garbage collection");
HS_FUNCTION_1(_hs_type_void, object_cannot_take_damage, object_cannot_take_damage, "prevents an object from taking damage", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, object_can_take_damage, object_can_take_damage, "allows an object to take damage again", _hs_type_object_list);
HS_FUNCTION_2(_hs_type_void, object_cinematic_lod, object_cinematic_lod, "makes an object use the highest lod for the remainder of the levels' cutscenes.", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_cinematic_collision, object_cinematic_collision, "makes an object not collide with other cinematic collision objects.", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_cinematic_visibility, object_cinematic_visibility, "makes an object bypass visibility and always render during cinematics.", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_uses_cinematic_lighting, object_uses_cinematic_lighting, "makes an object use the cinematic directional and ambient lights instead of sampling the lightmap.", _hs_type_object, _hs_type_boolean);
HS_FUNCTION_5(_hs_type_void, cinematic_lighting_set_primary_light, cinematic_lighting_set_primary_light, "sets the pitch, yaw, and color (red, green, blue) of the cinematic shadowing diffuse and specular directional light.", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_5(_hs_type_void, cinematic_lighting_set_secondary_light, cinematic_lighting_set_secondary_light, "sets the pitch, yaw, and color (red, green, blue) of the cinematic non-shadowing diffuse directional light.", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, cinematic_lighting_set_ambient_light, cinematic_lighting_set_ambient_light, "sets the color (red, green, blue) of the cinematic ambient light.", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, objects_predict, hs_objects_predict_old, "loads textures/geometry/sounds necessary to present objects that are about to come on-screen", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, objects_predict_high, hs_objects_predict_high, "loads textures/geometry/sounds necessary to present objects that are about to come on-screen", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, objects_predict_low, hs_objects_predict_low, "loads textures/geometry/sounds necessary to present objects that are about to come on-screen", _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, object_type_predict_high, hs_object_definition_predict_all, "loads textures necessary to draw an object that's about to come on-screen.", _hs_type_object_definition);
HS_FUNCTION_1(_hs_type_void, object_type_predict_low, hs_object_definition_predict_low, "loads textures necessary to draw an object that's about to come on-screen.", _hs_type_object_definition);
HS_FUNCTION_1(_hs_type_void, object_type_predict, hs_object_definition_predict_old, "loads textures necessary to draw an object that's about to come on-screen.", _hs_type_object_definition);

void hs_object_definition_predict_old(long definition_index)
{
	hs_object_definition_predict_all(definition_index);
}

HS_FUNCTION_2(_hs_type_void, object_teleport, hs_object_teleport, "moves the specified object to the specified flag.", _hs_type_object, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, object_set_facing, hs_object_set_facing, "turns the specified object in the direction of the specified flag.", _hs_type_object, _hs_type_cutscene_flag);
HS_FUNCTION_2(_hs_type_void, object_set_shield, hs_object_set_shield, "sets the shield vitality of the specified object (between 0 and 1).", _hs_type_object, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, object_set_shield_stun, hs_object_set_shield_stun, "set how long the shield will be stunned for, 0 is unstunned", _hs_type_object, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, object_set_shield_stun_infinite, hs_object_set_shield_stun_infinite, "make this objects shield be stunned permanently", _hs_type_object);
HS_FUNCTION_3(_hs_type_void, object_set_permutation, hs_object_set_permutation, "sets the desired region (use \"\" for all regions) to the permutation with the given name, e.g. (object_set_permutation flood \"right arm\" ~damaged)", _hs_type_object, _hs_type_string_id, _hs_type_string_id);
HS_FUNCTION_3(_hs_type_void, object_set_region_state, hs_object_set_region_state, "sets the desired region (use \"\" for all regions) to the model state with the given name, e.g. (object_set_region_state marine head destroyed)", _hs_type_object, _hs_type_string_id, _hs_type_enum_model_state);
HS_FUNCTION_3(_hs_type_boolean, objects_can_see_object, hs_objects_can_see_object, "returns true if any of the specified units are looking within the specified number of degrees of the object.", _hs_type_object_list, _hs_type_object, _hs_type_real);
HS_FUNCTION_3(_hs_type_boolean, objects_can_see_flag, hs_objects_can_see_flag, "returns true if any of the specified units are looking within the specified number of degrees of the flag.", _hs_type_object_list, _hs_type_cutscene_flag, _hs_type_real);
HS_FUNCTION_2(_hs_type_real, objects_distance_to_object, hs_objects_distance_to_object, "returns minimum distance from any of the specified objects to the specified destination object. (returns -1 if there are no objects to check)", _hs_type_object_list, _hs_type_object);
HS_FUNCTION_2(_hs_type_real, objects_distance_to_flag, hs_objects_distance_to_flag, "returns minimum distance from any of the specified objects to the specified flag. (returns -1 if there are no objects, or no flag, to check)", _hs_type_object_list, _hs_type_cutscene_flag);
HS_FUNCTION_0(_hs_type_void, map_info, hs_map_info, "prints the current map and bsp name and index");
HS_FUNCTION_3(_hs_type_void, position_predict, hs_position_predict, "in: x, y, z position. loads textures/geometry/sounds necessary to present locations that are about to come on-screen.", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, shader_predict, hs_shader_predict, "in: shader name. loads textures necessary for a shader.", _hs_type_shader);
HS_FUNCTION_1(_hs_type_void, bitmap_predict, hs_bitmap_predict, "in: bitmap name. loads all the bitmaps in that bitmap group", _hs_type_bitmap);
HS_FUNCTION_0(_hs_type_void, script_recompile, hs_recompile, "recompiles scripts.");
HS_FUNCTION_0(_hs_type_void, script_doc, hs_doc, "saves a file called hs_doc.txt with parameters for all script commands.");
HS_FUNCTION_1(_hs_type_void, help, hs_help, "prints a description of the named function.", _hs_type_string);
HS_FUNCTION_0(_hs_type_object_list, game_engine_objects, game_engine_get_game_object_list, "returns a list of the special game engine objects");
HS_FUNCTION_2(_hs_type_short_integer, random_range, hs_random_range, "returns a random value in the range [lower bound, upper bound)", _hs_type_short_integer, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_real, real_random_range, hs_real_random_range, "returns a random value in the range [lower bound, upper bound)", _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, physics_constants_reset, physics_constants_reset, "resets all physics constants to earthly values");
HS_FUNCTION_1(_hs_type_void, physics_set_gravity, physics_constants_set_gravity_halo_relative, "set global gravity acceleration relative to halo standard gravity", _hs_type_real);
HS_FUNCTION_3(_hs_type_void, physics_set_velocity_frame, global_physics_velocity_frame_set, "sets a local frame of motion for updating physics of things that wish to respect it", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, physics_disable_character_ground_adhesion_forces, disable_character_ground_adhesion_forces, "turn off ground adhesion forces so you can play tricks with gravity", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, havok_debug_start, havok_debug_start, "start up the havok visual debugger");
HS_FUNCTION_DEBUG_2(_hs_type_void, havok_dump_world, havok_dump_world, "dump the state of the havok world, with our without a movie", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_DEBUG_0(_hs_type_void, havok_dump_world_close_movie, havok_dump_world_close_movie, "end the capture of a havok dump movie");
HS_FUNCTION_DEBUG_0(_hs_type_void, havok_profile_start, havok_profile_start, "start profiling havok");
HS_FUNCTION_DEBUG_0(_hs_type_void, havok_profile_end, havok_profile_end, "start profiling havok");
HS_FUNCTION_0(_hs_type_void, havok_reset_allocated_state, havok_reset_allocated_state, "strips down and builds back up all allocated havok memory");
HS_FUNCTION_1(_hs_type_void, breakable_surfaces_enable, breakable_surfaces_enable, "enables or disables breakability of all breakable surfaces on level", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, breakable_surfaces_reset, breakable_surfaces_reset, "restores all breakable surfaces");
HS_FUNCTION_2(_hs_type_boolean, recording_play, recorded_animation_play, "make the specified unit run the specified cutscene recording.", _hs_type_unit, _hs_type_cutscene_recording);
HS_FUNCTION_2(_hs_type_boolean, recording_play_and_delete, recorded_animation_play_and_delete, "make the specified unit run the specified cutscene recording, deletes the unit when the animation finishes.", _hs_type_unit, _hs_type_cutscene_recording);
HS_FUNCTION_2(_hs_type_boolean, recording_play_and_hover, recorded_animation_play_and_hover, "make the specified vehicle run the specified cutscene recording, hovers the vehicle when the animation finishes.", _hs_type_vehicle, _hs_type_cutscene_recording);
HS_FUNCTION_1(_hs_type_void, recording_kill, recorded_animation_kill, "kill the specified unit's cutscene recording.", _hs_type_unit);
HS_FUNCTION_1(_hs_type_short_integer, recording_time, recorded_animation_get_time_left_for_scripting, "return the time remaining in the specified unit's cutscene recording.", _hs_type_unit);
HS_FUNCTION_1(_hs_type_boolean, render_lights, lights_enable, "enables/disables dynamic lights", _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, texture_camera_set_object_marker, render_texture_camera_set_object_marker, "sets the render texture camera to a given object marker", _hs_type_object, _hs_type_string_id, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, texture_camera_off, render_texture_camera_off, "turns off the render texture camera");
HS_FUNCTION_4(_hs_type_void, render_lights_enable_cinematic_shadow, render_light_set_cinematic_shadow, "enable/disable the specified unit to receive cinematic shadows where the shadow is focused about a radius around a marker name", _hs_type_boolean, _hs_type_object, _hs_type_string_id, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_report, scenario_fog_report, "");
HS_FUNCTION_0(_hs_type_void, fog_report_summary, scenario_fog_report_summary, "");
HS_FUNCTION_0(_hs_type_void, fog_report_verbose, scenario_fog_report_verbose, "");
HS_FUNCTION_4(_hs_type_void, fog_mode_control, scenario_fog_mode_control, "", _hs_type_boolean, _hs_type_boolean, _hs_type_boolean, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, fog_override_off, scenario_fog_override_off, "");
HS_FUNCTION_1(_hs_type_void, fog_override_mode, scenario_fog_override_mode, "", _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, fog_override_mode_off, scenario_fog_override_mode_off, "");
HS_FUNCTION_4(_hs_type_void, fog_override_atmospheric_fog, scenario_fog_override_atmospheric_fog, "", _hs_type_real, _hs_type_string, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_atmospheric_fog_off, scenario_fog_override_atmospheric_fog_off, "");
HS_FUNCTION_4(_hs_type_void, fog_override_secondary_fog, scenario_fog_override_secondary_fog, "", _hs_type_real, _hs_type_string, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_secondary_fog_off, scenario_fog_override_secondary_fog_off, "");
HS_FUNCTION_2(_hs_type_void, fog_override_sky_fog, scenario_fog_override_sky_fog, "", _hs_type_real, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, fog_override_sky_fog_off, scenario_fog_override_sky_fog_off, "");
HS_FUNCTION_5(_hs_type_void, fog_override_planar_fog, scenario_fog_override_planar_fog, "", _hs_type_real, _hs_type_string, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_planar_fog_off, scenario_fog_override_planar_fog_off, "");
HS_FUNCTION_3(_hs_type_void, fog_override_planar_fog_plane, scenario_fog_override_planar_fog_plane, "", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_planar_fog_plane_off, scenario_fog_override_planar_fog_plane_off, "");
HS_FUNCTION_1(_hs_type_void, fog_override_planar_max_atmospheric_depth, scenario_fog_override_planar_max_atmospheric_depth, "", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_planar_max_atmospheric_depth_off, scenario_fog_override_planar_max_atmospheric_depth_off, "");
HS_FUNCTION_1(_hs_type_void, fog_override_planar_planar_eye_density, scenario_fog_override_planar_eye_density, "", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_planar_planar_eye_density_off, scenario_fog_override_planar_eye_density_off, "");
HS_FUNCTION_1(_hs_type_void, fog_override_atmospheric_secondary_blend, scenario_fog_override_atmospheric_secondary_blend, "", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_atmospheric_secondary_blend_off, scenario_fog_override_atmospheric_secondary_blend_off, "");
HS_FUNCTION_1(_hs_type_void, fog_override_atmospheric_planar_blend, scenario_fog_override_atmospheric_planar_blend, "", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, fog_override_atmospheric_planar_blend_off, scenario_fog_override_atmospheric_planar_blend_off, "");
HS_FUNCTION_1(_hs_type_void, render_debug_structure_cluster_visibility, render_debug_structure_cluster_visibility, "enables cluster visibility debugging", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_cluster_fog, render_debug_structure_cluster_fog, "enables cluster fog debugging", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_plane, render_debug_structure_fog_plane, "enables fog plane debugging", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_plane_infinite_extent, render_debug_structure_fog_plane_infinite_extent, "enables fog plane debugging", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_zone, render_debug_structure_fog_zone, "enabled fog zone debugging", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_zone_floodfill, render_debug_structure_fog_zone_floodfill, "enables fog zone debugging", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_all_fog_planes, render_debug_structure_all_fog_planes, "enables fog plane debugging (all)", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_all_cluster_errors, render_debug_structure_all_cluster_errors, "enables cluster error debugging (all)", _hs_type_boolean);
HS_FUNCTION_4(_hs_type_void, render_debug_structure_line_opacity, render_debug_structure_line_opacity, "sets the opacity (0 is default)", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, render_debug_structure_text_opacity, render_debug_structure_text_opacity, "sets the opacity (0 is default)", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, render_debug_structure_opacity, render_debug_structure_opacity, "sets the opacity (0 is default)", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_non_occluded_fog_planes, render_debug_structure_non_occluded_fog_planes, "controls non-occluded fog plane debugging", _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, scenery_animation_start, scenery_animation_start, "starts a custom animation playing on a piece of scenery", _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id);
HS_FUNCTION_3(_hs_type_void, scenery_animation_start_loop, scenery_animation_start_loop, "starts a custom looping animation playing on a piece of scenery", _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id);
HS_FUNCTION_4(_hs_type_void, scenery_animation_start_relative, scenery_animation_start_relative, "starts a custom animation playing on a piece of scenery relative to a parent object", _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id, _hs_type_object);
HS_FUNCTION_4(_hs_type_void, scenery_animation_start_relative_loop, scenery_animation_start_relative_loop, "starts a custom looping animation playing on a piece of scenery relative to a parent object", _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id, _hs_type_object);
HS_FUNCTION_4(_hs_type_void, scenery_animation_start_at_frame, scenery_animation_start_at_frame, "starts a custom animation playing on a piece of scenery at a specific frame", _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, scenery_animation_idle, scenery_animation_start_idle, "starts the idle animation (if any) for a piece of scenery", _hs_type_scenery);
HS_FUNCTION_1(_hs_type_short_integer, scenery_get_animation_time, scenery_animation_get_ticks_remaining_for_scripting, "returns the number of ticks remaining in a custom animation (or zero, if the animation is over).", _hs_type_scenery);
HS_FUNCTION_1(_hs_type_void, render_effects, render_effects, "", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_can_blink, unit_scripting_can_blink, "allows a unit to blink or not (units never blink when they are dead)", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, unit_set_active_camo, unit_scripting_set_active_camo, "enable or disable active camo for the given unit over the specified number of seconds", _hs_type_unit, _hs_type_boolean, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, unit_open, unit_scripting_open, "opens the hatches on the given unit", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_close, unit_scripting_close, "closes the hatches on a given unit", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_kill, unit_kill, "kills a given unit, no saving throw", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_kill_silent, unit_kill_silent, "kills a given unit silently (doesn't make them play their normal death animation or sound)", _hs_type_unit);
HS_FUNCTION_1(_hs_type_boolean, unit_is_emitting, unit_scripting_is_emitting, "returns whether or not the given unit is current emitting an ai", _hs_type_unit);
HS_FUNCTION_1(_hs_type_short_integer, unit_get_custom_animation_time, unit_get_custom_animation_scripting_ticks_remaining, "returns the number of ticks remaining in a unit's custom animation (or zero, if the animation is over).", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_stop_custom_animation, unit_scripting_stop_custom_animation, "stops the custom animation running on the given unit.", _hs_type_unit);
HS_FUNCTION_4(_hs_type_boolean, custom_animation, unit_start_user_animation, "starts a custom animation playing on a unit (interpolates into animation if last parameter is TRUE)", _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_4(_hs_type_boolean, custom_animation_loop, unit_start_user_animation_loop, "starts a custom animation playing on a unit (interpolates into animation if last parameter is TRUE)", _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_5(_hs_type_boolean, custom_animation_relative, unit_start_user_animation_relative, "starts a custom animation relative to some other object (interpolates into animation if last parameter is TRUE)", _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean, _hs_type_object);
HS_FUNCTION_5(_hs_type_boolean, custom_animation_relative_loop, unit_start_user_animation_relative_loop, "starts a custom animation relative to some other object (interpolates into animation if last parameter is TRUE)", _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean, _hs_type_object);
HS_FUNCTION_4(_hs_type_boolean, custom_animation_list, unit_scripting_start_user_animation_list, "starts a custom animation playing on a unit list (interpolates into animation if last parameter is TRUE)", _hs_type_object_list, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_5(_hs_type_boolean, unit_custom_animation_at_frame, unit_custom_animation_at_frame, "starts a custom animation playing on a unit at a specific frame index(interpolates into animation if next to last parameter is TRUE)", _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_boolean, unit_is_playing_custom_animation, unit_is_playing_custom_animation, "returns TRUE if the given unit is still playing a custom animation", _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, object_set_custom_animations_hold_on_last_frame, object_set_custom_animations_hold_on_last_frame, "changes the default behavior for custom animations", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, object_set_custom_animations_prevent_lipsync_head_movement, object_set_custom_animations_prevent_lipsync_head_movement, "when true, prevents lipsync from bobbing the head during custom animations. default is true.", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_set_actively_controlled, unit_scripting_actively_controlled, "sets unit's actively controlled flag", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_short_integer, unit_get_team_index, unit_get_team_index, "returns the team index of the unit, returns -1 if the unit does not have a team", _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_aim_without_turning, unit_scripting_aim_without_turning, "allows a unit to aim in place without turning", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_set_enterable_by_player, unit_scripting_set_enterable_by_player, "can be used to prevent the player from entering a vehicle", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, unit_get_enterable_by_player, unit_scripting_get_enterable_by_player, "returns true if a player may enter the vehicle", _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_only_takes_damage_from_players_team, unit_scripting_set_only_takes_damage_from_players_team_bit, "used for the tartarus boss fight", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, unit_enter_vehicle, unit_scripting_enter_vehicle, "puts the specified unit in the specified vehicle (in the named seat)", _hs_type_unit, _hs_type_vehicle, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_void, unit_board_vehicle, unit_scripting_board_vehicle, "Causes the given unit to attempt to board the named seat", _hs_type_unit, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_void, unit_set_emotion, unit_scripting_set_emotion, "sets a unit's facial expression (-1 is none, other values depend on unit)", _hs_type_unit, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, unit_set_emotion_animation, unit_scripting_set_emotion_animation, "sets the emotion animation to be used for the given unit", _hs_type_unit, _hs_type_string_id);
HS_FUNCTION_4(_hs_type_void, unit_set_emotional_state, unit_scripting_set_emotional_state, "sets a unit's facial expression by name with weight and transition time", _hs_type_unit, _hs_type_string_id, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, unit_enable_eye_tracking, unit_enable_eye_tracking, "enable/disable eye aiming on a unit", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, unit_in_vehicle, unit_scripting_in_vehicle, "returns true if the given unit is seated on a parent unit", _hs_type_unit);
HS_FUNCTION_3(_hs_type_boolean, vehicle_test_seat_list, unit_scripting_vehicle_test_seat_list, "tests whether the named seat has an object in the object list (use \"\" to test all seats for any unit in the list)", _hs_type_vehicle, _hs_type_string_id, _hs_type_object_list);
HS_FUNCTION_3(_hs_type_boolean, vehicle_test_seat, unit_scripting_vehicle_test_seat, "tests whether the named seat has a specified unit in it (use \"\" to test all seats for this unit)", _hs_type_vehicle, _hs_type_string_id, _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_set_prefer_tight_camera_track, unit_set_prefer_tight_camera_track, "sets the unit to prefer a tight camera track", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, unit_exit_vehicle, unit_scripting_exit_vehicle, "makes a unit exit its vehicle", _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_exit_vehicle, unit_scripting_exit_vehicle2, "makes a unit exit its vehicle (0 = normal exit to airborne, 1 = ejection, 2 = ejection + death, 3 = exit to ground)", _hs_type_unit, _hs_type_short_integer);
HS_FUNCTION_3(_hs_type_void, unit_set_maximum_vitality, unit_scripting_set_maximum_vitality, "sets a unit's maximum body and shield vitality", _hs_type_unit, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, units_set_maximum_vitality, units_scripting_set_maximum_vitality, "sets a group of units' maximum body and shield vitality", _hs_type_object_list, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, unit_set_current_vitality, unit_scripting_set_current_vitality, "sets a unit's current body and shield vitality", _hs_type_unit, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, units_set_current_vitality, units_scripting_set_current_vitality, "sets a group of units' current body and shield vitality", _hs_type_object_list, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_short_integer, vehicle_load_magic, vehicle_scripting_load_magic, "makes a list of units (named or by encounter) magically get into a vehicle, in the substring-specified seats (e.g. CD-passenger... empty string matches all seats)", _hs_type_object, _hs_type_unit_seat_mapping, _hs_type_object_list);
HS_FUNCTION_2(_hs_type_short_integer, vehicle_unload, vehicle_scripting_unload, "makes units get out of an object from the substring-specified seats (e.g. CD-passenger... empty string matches all seats)", _hs_type_object, _hs_type_unit_seat_mapping);
HS_FUNCTION_2(_hs_type_void, unit_set_animation_mode, unit_scripting_set_animation_mode, "this unit will assume the named animation mode", _hs_type_unit, _hs_type_string_id);
HS_FUNCTION_0(_hs_type_void, magic_melee_attack, unit_scripting_magic_melee_attack, "causes player's unit to start a melee attack");
HS_FUNCTION_1(_hs_type_object_list, vehicle_riders, unit_scripting_unit_riders, "returns a list of all riders in a vehicle", _hs_type_unit);
HS_FUNCTION_1(_hs_type_unit, vehicle_driver, unit_scripting_unit_driver, "returns the driver of a vehicle", _hs_type_unit);
HS_FUNCTION_1(_hs_type_unit, vehicle_gunner, unit_scripting_unit_gunner, "returns the gunner of a vehicle", _hs_type_unit);
HS_FUNCTION_1(_hs_type_real, unit_get_health, unit_scripting_get_health, "returns the health [0,1] of the unit, returns -1 if the unit does not exist", _hs_type_unit);
HS_FUNCTION_1(_hs_type_real, unit_get_shield, unit_scripting_get_shield, "returns the shield [0,1] of the unit, returns -1 if the unit does not exist", _hs_type_unit);
HS_FUNCTION_1(_hs_type_short_integer, unit_get_total_grenade_count, unit_scripting_get_grenade_count, "returns the total number of grenades for the given unit, 0 if it does not exist", _hs_type_unit);
HS_FUNCTION_2(_hs_type_boolean, unit_has_weapon, unit_scripting_has_weapon, "returns TRUE if the <unit> has <object> as a weapon, FALSE otherwise", _hs_type_unit, _hs_type_object_definition);
HS_FUNCTION_2(_hs_type_boolean, unit_has_weapon_readied, unit_scripting_has_weapon_readied, "returns TRUE if the <unit> has <object> as the primary weapon, FALSE otherwise", _hs_type_unit, _hs_type_object_definition);
HS_FUNCTION_2(_hs_type_void, unit_lower_weapon, unit_scripting_lower_weapon, "lower the units weapon over x ticks", _hs_type_unit, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, unit_raise_weapon, unit_scripting_raise_weapon, "raises the units weapon over x ticks", _hs_type_unit, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, unit_animation_forced_seat, unit_animation_set_forced_seat, "all units controlled by the player will assume the given seat name (valid values are 'asleep', 'alert', 'stand', 'crouch' and 'flee')", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_void, unit_doesnt_drop_items, unit_scripting_doesnt_drop_items, "prevents any of the given units from dropping weapons or grenades when they die", _hs_type_object_list);
HS_FUNCTION_2(_hs_type_void, unit_impervious, unit_scripting_impervious, "prevents any of the given units from being knocked around or playing ping animations", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_suspended, unit_scripting_suspended, "stops gravity from working on the given unit", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_4(_hs_type_void, unit_add_equipment, unit_add_starting_profile_equipment, "adds/resets the unit's health, shield, and inventory (weapons and grenades) to the named profile. resets if third parameter is true, adds if false. weapons will be marked as garbage if fourth parameter is true (for respawning equipment).", _hs_type_unit, _hs_type_starting_profile, _hs_type_boolean, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, weapon_hold_trigger, weapon_hold_trigger_hs, "turns the trigger for a weapon  on/off", _hs_type_weapon, _hs_type_long_integer, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, weapon_enable_warthog_chaingun_light, objects_enable_warthog_chaingun_light, "turns the trigger for a weapon  on/off", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_set_never_appears_locked, device_set_never_appears_locked, "changes a machine's never_appears_locked flag, but only if paul is a bastard", _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_set_power, device_set_power, "immediately sets the power of a named device to the given value", _hs_type_device, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, device_get_power, device_get_power, "gets the current power of a named device", _hs_type_device);
HS_FUNCTION_2(_hs_type_boolean, device_set_position, device_set_desired_position, "set the desired position of the given device (used for devices without explicit device groups)", _hs_type_device, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, device_get_position, device_get_position, "gets the current position of the given device (used for devices without explicit device groups)", _hs_type_device);
HS_FUNCTION_2(_hs_type_void, device_set_position_immediate, device_set_actual_position, "instantaneously changes the position of the given device (used for devices without explicit device groups", _hs_type_device, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, device_group_get, device_group_get_value, "returns the desired value of the specified device group.", _hs_type_device_group);
HS_FUNCTION_3(_hs_type_boolean, device_group_set, device_group_set_desired_value, "changes the desired value of the specified device group.", _hs_type_device, _hs_type_device_group, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, device_group_set_immediate, device_group_set_actual_value, "instantaneously changes the value of the specified device group.", _hs_type_device_group, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, device_one_sided_set, device_one_sided_set, "TRUE makes the given device one-sided (only able to be opened from one direction), FALSE makes it two-sided", _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_operates_automatically_set, device_operates_automatically_set, "TRUE makes the given device open automatically when any biped is nearby, FALSE makes it not", _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_closes_automatically_set, device_closes_automatically_set, "TRUE makes the given device close automatically after it has opened, FALSE makes it not", _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_group_change_only_once_more_set, device_group_change_only_once_more_set, "TRUE allows a device to change states only once", _hs_type_device_group, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_boolean, device_set_position_track, device_set_position_track, "set the desired position track animation to use (optional interpolation time onto track)", _hs_type_device, _hs_type_string_id, _hs_type_real);
HS_FUNCTION_2(_hs_type_boolean, device_set_overlay_track, device_set_overlay_track, "set the desired overlay animation to use", _hs_type_device, _hs_type_string_id);
HS_FUNCTION_6(_hs_type_void, device_animate_position, device_animate_position, "animate the position over time", _hs_type_device, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_5(_hs_type_void, device_animate_overlay, device_animate_overlay, "animate the overlay over time", _hs_type_device, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, cheat_all_powerups, cheat_all_powerups, "drops all powerups near player");
HS_FUNCTION_0(_hs_type_void, cheat_all_weapons, cheat_all_weapons, "drops all weapons near player");
HS_FUNCTION_0(_hs_type_void, cheat_all_vehicles, cheat_all_vehicles, "drops all vehicles on player");
HS_FUNCTION_0(_hs_type_void, cheat_teleport_to_camera, cheat_teleport_to_camera, "teleports player to camera location");
HS_FUNCTION_1(_hs_type_void, cheat_active_camouflage, cheat_active_camouflage, "gives the player active camouflage", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cheat_active_camouflage_by_player, cheat_active_camouflage_by_user, "gives a specific player active camouflage", _hs_type_short_integer, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, cheats_load, cheats_load, "reloads the cheats.txt file");
HS_FUNCTION_1(_hs_type_void, drop, cheat_drop_tag_name, "drops the named tag e.g. objects\\vehicles\\banshee\\banshee.vehicle", _hs_type_string);
HS_FUNCTION_GAME_1(_hs_type_void, ai_enable, ai_globals_set_ai_active, "turns all AI on or off.", _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_boolean, ai_enabled, ai_globals_get_ai_active, "returns whether AI is turned on or off.");
HS_FUNCTION_GAME_1(_hs_type_void, ai_grenades, ai_globals_grenades_enabled, "turns grenade inventory on or off.", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, ai_dialogue_enable, ai_globals_dialogue_enable, "turn combat dialogue on/off", _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_void, ai_dialogue_log_reset, ai_dialogue_log_reset, "reset the dialogue log");
HS_FUNCTION_GAME_1(_hs_type_void, ai_dialogue_log_dump, ai_dialogue_log_dump, "dump a file of the given name with csv statistics on vocalizations", _hs_type_string);
HS_FUNCTION_GAME_1(_hs_type_object, ai_get_object, ai_scripting_get_object, "returns the unit/object corresponding to the given actor", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_unit, ai_get_unit, ai_scripting_get_unit, "returns the unit/object corresponding to the given actor", _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_attach, ai_scripting_attach_unit, "attaches the specified unit to the specified encounter.", _hs_type_unit, _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_attach_units, ai_scripting_attach_units, "attaches the specified list of units to the specified encounter.", _hs_type_object_list, _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_void, ai_detach, ai_scripting_detach_unit, "detaches the specified unit from all AI.", _hs_type_unit);
HS_FUNCTION_GAME_1(_hs_type_void, ai_detach_units, ai_scripting_detach_units, "detaches the specified list of units from all AI.", _hs_type_object_list);
HS_FUNCTION_GAME_1(_hs_type_void, ai_place, ai_scripting_place, "places the specified squad on the map.", _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_place, ai_scripting_place2, "places the given number of members of the specified squad.", _hs_type_ai, _hs_type_short_integer);
HS_FUNCTION_GAME_2(_hs_type_void, ai_place_in_vehicle, ai_scripting_place_in_vehicle, "places the specified squad (1st arg) on the map in the vehicles belonging to the specified vehicle squad (2nd arg).", _hs_type_ai, _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_cannot_die, ai_scripting_cannot_die, "AI cannot die from damage (as opposed to by scripting)", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_boolean, ai_vitality_pinned, ai_scripting_vitality_pinned, "Returns true if the ai's units are ALL vitality pinned (see object_vitality_pinned)", _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_overcomes_oversteer, ai_scripting_overcomes_oversteer, "Don't use this for anything other than bug 3926.  AI magically cancels vehicle oversteer.", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, ai_kill, ai_scripting_kill, "instantly kills the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_void, ai_kill_silent, ai_scripting_kill_silent, "instantly and silently (no animation or sound played) kills the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_void, ai_erase, ai_scripting_erase, "erases the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_0(_hs_type_void, ai_erase_all, ai_scripting_erase_all, "erases all AI.");
HS_FUNCTION_GAME_2(_hs_type_void, ai_disposable, ai_scripting_disposable, "enables or disables automatic garbage collection for actors in the specified encounter and/or squad.", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, ai_select, ai_scripting_select_squad, "selects the specified squad.", _hs_type_ai);
HS_FUNCTION_GAME_0(_hs_type_void, ai_deselect, ai_scripting_deselect, "clears the selected encounter.");
HS_FUNCTION_GAME_2(_hs_type_void, ai_set_deaf, ai_scripting_set_deaf, "enables or disables hearing for actors in the specified encounter.", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_set_blind, ai_scripting_set_blind, "enables or disables sight for actors in the specified encounter.", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_magically_see, ai_magically_see, "Make one squad magically aware of another.", _hs_type_ai, _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_magically_see_object, ai_magically_see_object, "Make a squad magically aware of a particular object.", _hs_type_ai, _hs_type_object);
HS_FUNCTION_GAME_2(_hs_type_void, ai_set_active_camo, ai_scripting_set_active_camo, "Turn on active camoflage on actor/squad/squad-group", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_suppress_combat, ai_scripting_suppress_combat, "Turn on/off combat suppression on actor/squad/squad-group", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_migrate, ai_scripting_migrate, "makes all or part of an encounter move to another encounter.", _hs_type_ai, _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_allegiance, ai_scripting_allegiance, "creates an allegiance between two teams.", _hs_type_enum_team, _hs_type_enum_team);
HS_FUNCTION_GAME_2(_hs_type_void, ai_allegiance_remove, ai_scripting_allegiance_remove, "destroys an allegiance between two teams.", _hs_type_enum_team, _hs_type_enum_team);
HS_FUNCTION_GAME_2(_hs_type_void, ai_braindead, ai_scripting_braindead, "makes a group of actors braindead, or restores them to life (in their initial state)", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_braindead_by_unit, ai_scripting_braindead_by_unit, "makes a list of objects braindead, or restores them to life. if you pass in a vehicle index, it makes all actors in that vehicle braindead (including any built-in guns)", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_disregard, ai_scripting_ignore, "if TRUE, forces all actors to completely disregard the specified units, otherwise lets them acknowledge the units again", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_prefer_target, ai_scripting_prefer_target, "if TRUE, *ALL* enemies will prefer to attack the specified units. if FALSE, removes the preference.", _hs_type_object_list, _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, ai_teleport_to_starting_location_if_outside_bsp, ai_scripting_teleport_to_starting_location_if_outside_bsp, "teleports a group of actors to the starting locations of their current squad(s) if they are currently outside the world.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_void, ai_renew, ai_scripting_renew, "refreshes the health and grenade count of a group of actors, so they are as good as new", _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_force_active, ai_scripting_force_active, "forces an encounter to remain active (i.e. not freeze in place) even if there are no players nearby", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_force_active_by_unit, ai_scripting_force_active_by_unit, "forces a named actor that is NOT in an encounter to remain active (i.e. not freeze in place) even if there are no players nearby", _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_playfight, ai_scripting_playfight, "sets an encounter to be playfighting or not", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_void, ai_reconnect, ai_scripting_reconnect, "reconnects all AI information to the current structure bsp (use this after you create encounters or command lists in sapien, or place new firing points or command list points)");
HS_FUNCTION_GAME_2(_hs_type_void, ai_berserk, ai_scripting_berserk, "forces a group of actors to start or stop berserking", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, ai_set_team, ai_scripting_set_team, "makes an encounter change to a new team", _hs_type_ai, _hs_type_enum_team);
HS_FUNCTION_GAME_2(_hs_type_void, ai_allow_dormant, ai_scripting_allow_dormant, "either enables or disables automatic dormancy for a group of actors", _hs_type_ai, _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_boolean, ai_is_attacking, ai_scripting_is_attacking, "returns whether a platoon is in the attacking mode (or if an encounter is specified, returns whether any platoon in that encounter is attacking)", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_short_integer, ai_fighting_count, ai_fighting_count, "return the number of actors that are fighting in a squad or squad_group", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_short_integer, ai_living_count, ai_scripting_living_count, "return the number of living actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_real, ai_living_fraction, ai_scripting_living_fraction, "return the fraction [0-1] of living actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_real, ai_strength, ai_scripting_strength, "return the current strength (average body vitality from 0-1) of the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_short_integer, ai_swarm_count, ai_scripting_swarm_count, "return the number of swarm actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_short_integer, ai_nonswarm_count, ai_scripting_nonswarm_count, "return the number of non-swarm actors in the specified encounter and/or squad.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_object_list, ai_actors, object_list_from_ai_reference, "converts an ai reference to an object list.", _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_boolean, ai_allegiance_broken, ai_scripting_allegiance_broken, "returns whether two teams have an allegiance that is currently broken by traitorous behavior", _hs_type_enum_team, _hs_type_enum_team);
HS_FUNCTION_GAME_2(_hs_type_void, ai_set_orders, ai_scripting_set_orders, "Takes the squad or squad group (arg1) and gives it the order (arg3) in zone (arg2). Use the zone_name/order_name format", _hs_type_ai, _hs_type_ai_orders);
HS_FUNCTION_GAME_1(_hs_type_short_integer, ai_spawn_count, ai_spawn_count, "returns the number of actors spawned in the given squad or squad group", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_ai, object_get_ai, object_get_ai, "returns the ai attached to this object, if any", _hs_type_object);
HS_FUNCTION_GAME_2(_hs_type_boolean, ai_trigger_test, ai_scripting_trigger_test, "Tests the named trigger on the named squad", _hs_type_string, _hs_type_ai);
HS_FUNCTION_GAME_0(_hs_type_boolean, generate_pathfinding, ai_scripting_pathfinding_generate_all, "Generate pathfinding info for all structure bsps in the current scenario");
HS_FUNCTION_GAME_0(_hs_type_void, ai_render_paths_all, ai_scripting_render_paths_all, "Turns on raw, smoothed, avoided paths and avoidance obstacles");
HS_FUNCTION_GAME_1(_hs_type_vehicle, ai_vehicle_get, ai_vehicle_get, "Returns the vehicle that the given actor is in.", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_vehicle, ai_vehicle_get_from_starting_location, ai_vehicle_get_from_starting_location, "Returns the vehicle that was spawned at the given starting location.", _hs_type_ai);
HS_FUNCTION_GAME_3(_hs_type_boolean, ai_vehicle_reserve_seat, ai_vehicle_reserve_seat, "Reserves the given seat on the given vehicle (so that AI may not enter it", _hs_type_vehicle, _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_boolean, ai_vehicle_reserve, ai_vehicle_reserve, "Reserves the given vehicle (so that AI may not enter it", _hs_type_vehicle, _hs_type_boolean);
HS_FUNCTION_GAME_3(_hs_type_void, ai_vehicle_enter, ai_vehicle_enter, "tells a group of actors to get into a vehicle, in the substring-specified seats (e.g. passenger for pelican)... does not interrupt any actors who are already going to vehicles", _hs_type_ai, _hs_type_unit, _hs_type_unit_seat_mapping);
HS_FUNCTION_GAME_2(_hs_type_void, ai_vehicle_enter, ai_vehicle_enter2, "tells a group of actors to get into a vehicle... does not interrupt any actors who are already going to vehicles", _hs_type_ai, _hs_type_unit);
HS_FUNCTION_GAME_3(_hs_type_void, ai_vehicle_enter_immediate, ai_vehicle_enter_immediate, "the given group of actors is snapped into a vehicle, in the substring-specified seats (e.g. passenger for pelican)... does not interrupt any actors who are already going to vehicles", _hs_type_ai, _hs_type_unit, _hs_type_unit_seat_mapping);
HS_FUNCTION_GAME_2(_hs_type_void, ai_vehicle_enter_immediate, ai_vehicle_enter_immediate2, "the given group of actors is snapped into a vehicle", _hs_type_ai, _hs_type_unit);
HS_FUNCTION_GAME_1(_hs_type_short_integer, ai_enter_squad_vehicles, ai_enter_squad_vehicles, "Instructs the ai in the given squad to get in all their vehicles", _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, ai_vehicle_exit, ai_scripting_exit_vehicle, "tells a group of actors to get out of any vehicles that they are in (if their seat matches the substring)", _hs_type_ai, _hs_type_unit_seat_mapping);
HS_FUNCTION_GAME_1(_hs_type_void, ai_vehicle_exit, ai_scripting_exit_vehicle2, "tells a group of actors to get out of any vehicles that they are in", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_boolean, vehicle_overturned, ai_vehicle_overturned, "Returns true if the vehicle is overturned", _hs_type_vehicle);
HS_FUNCTION_GAME_1(_hs_type_void, vehicle_flip, ai_vehicle_flip, "Flips an overturned vehicle", _hs_type_vehicle);
HS_FUNCTION_GAME_1(_hs_type_short_integer, ai_combat_status, ai_scripting_combat_status, "Returns the highest integer combat status in the given squad-group/squad/actor", _hs_type_ai);
HS_FUNCTION_GAME_1(_hs_type_boolean, flock_start, flock_start, "The flock starts producing boids", _hs_type_string_id);
HS_FUNCTION_GAME_1(_hs_type_boolean, flock_stop, flock_stop, "The flock stops producing boids", _hs_type_string_id);
HS_FUNCTION_GAME_1(_hs_type_boolean, flock_create, ai_scripting_flock_create, "Create the given flock", _hs_type_string_id);
HS_FUNCTION_GAME_1(_hs_type_boolean, flock_delete, ai_scripting_flock_delete, "Delete the given flock", _hs_type_string_id);
HS_FUNCTION_GAME_0(_hs_type_void, ai_verify_tags, ai_scripting_verify_tags, "Verifies state of ai-related tags (e.g. orders, squads, zones, etc.)");
HS_FUNCTION_GAME_1(_hs_type_boolean, ai_wall_lean, ai_scripting_wall_lean, "Makes the actor lean against a wall RIGHT NOW", _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_real, ai_play_line, ai_play_line, "Play the given mission dialogue line on the given ai", _hs_type_ai, _hs_type_string_id);
HS_FUNCTION_GAME_2(_hs_type_real, ai_play_line_at_player, ai_play_line_at_player, "Play the given mission dialogue line on the given ai, directing the ai's gaze at the nearest visible player", _hs_type_ai, _hs_type_string_id);
HS_FUNCTION_GAME_2(_hs_type_real, ai_play_line_on_object, ai_play_line_on_object, "Play the given mission dialogue line on the given object (uses first available variant)", _hs_type_object, _hs_type_string_id);
HS_FUNCTION_GAME_3(_hs_type_boolean, ai_scene, ai_scene_start1, "Start the named scene, with the named command script on the named squad", _hs_type_string_id, _hs_type_ai_command_script, _hs_type_ai);
HS_FUNCTION_GAME_4(_hs_type_boolean, ai_scene, ai_scene_start2, "Start the named scene, with the named command script on the named set of squads", _hs_type_string_id, _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai);
HS_FUNCTION_GAME_5(_hs_type_boolean, ai_scene, ai_scene_start3, "Start the named scene, with the named command script on the named set of squads", _hs_type_string_id, _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai, _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_void, cs_run_command_script, ai_attach_cs, "Causes the specified actor(s) to start executing a command script immediately (discarding any other command scripts in the queue)", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_GAME_2(_hs_type_void, cs_queue_command_script, ai_queue_cs, "Add a command script onto the end of an actor's command script queue", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_GAME_2(_hs_type_void, cs_stack_command_script, ai_stack_cs, "Push a command script to the top of the actor's command script queue", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_GAME_3(_hs_type_void, cs_run_joint_command_script, ai_attach_joint_cs2, "Causes the specified actor(s) to start executing a command script immediately (discarding any other command scripts in the queue)", _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai);
HS_FUNCTION_GAME_4(_hs_type_void, cs_run_joint_command_script, ai_attach_joint_cs3, "Causes the specified actor(s) to start executing a command script immediately (discarding any other command scripts in the queue)", _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai, _hs_type_ai);
HS_FUNCTION_GAME_2(_hs_type_boolean, cs_command_script_running, cs_command_script_running, "Returns true if the ai is running the command script in question", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_GAME_2(_hs_type_boolean, cs_command_script_queued, cs_command_script_queued, "Returns true if the command script is in the ai's cs queue", _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_GAME_1(_hs_type_short_integer, cs_number_queued, cs_number_queued, "Returns the number of queued command scripts", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_switch, cs_switch, "Switch control of the joint command script to the given member", _hs_type_string_id);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_switch_index, cs_switch_by_index, "Switch control of the joint command script to the given member", _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_transfer, cs_transfer_replace, "Transfer control of the command script to the given actor (replacing what he has)", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_transfer_stack, cs_transfer_stack, "Transfer control of the command script to the given actor (stacking it)", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_transfer_queue, cs_transfer_queue, "Transfer control of the command script to the given actor (queueing it)", _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_fly_to, cs_fly_to, "Flies the actor to the given point", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_fly_to, cs_fly_to2, "Flies the actor to the given point (within the given tolerance)", _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_fly_to_and_face, cs_fly_to_and_face, "Flies the actor to the given point and orients him in the appropriate direction", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_3(_hs_type_void, cs_fly_to_and_face, cs_fly_to_and_face2, "Flies the actor to the given point and orients him in the appropriate direction (within the given tolerance)", _hs_type_point_ref, _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_fly_by, cs_fly_by, "Flies the actor through the given point", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_fly_by, cs_fly_by2, "Flies the actor through the given point (within the given tolerance)", _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_go_to, cs_go_to, "Moves the actor to a specified point", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_go_to, cs_go_to2, "Moves the actor to a specified point, attenuating throttle by the given amount when near the goal", _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_go_by, cs_go_by, "Actor moves toward the point, and considers it hit when it breaks the indicated plane", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_3(_hs_type_void, cs_go_by, cs_go_by2, "Actor moves toward the point, and considers it hit when it breaks the indicated plane, attenuating throttle by the given amount when near the goal", _hs_type_point_ref, _hs_type_point_ref, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_go_to_and_face, cs_go_to_and_face, "Moves the actor to a specified point and has him face the second point", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_start_to, cs_start_to, "Moves the actor to a specified point. DOES NOT BLOCK SCRIPT EXECUTION.", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_go_to_nearest, cs_go_to_nearest, "Given a point set, AI goes toward the nearest point", _hs_type_point_ref);
HS_FUNCTION_GAME_0(_hs_type_boolean, cs_moving, cs_moving, "Returns TRUE if the actor is currently following a path");
HS_FUNCTION_GAME_2(_hs_type_void, cs_look, cs_look, "Actor looks at the point for the remainder of the cs, or until overridden", _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_GAME_1(_hs_type_void, cs_look_player, cs_look_player, "Actor looks at nearest player for the duration of the cs, or until overridden", _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, cs_look_object, cs_look_object, "Actor looks at the object for the duration of the cs, or until overridden", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_GAME_2(_hs_type_void, cs_aim, cs_aim, "Actor aims at the point for the remainder of the cs, or until overridden (overrides look)", _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_GAME_1(_hs_type_void, cs_aim_player, cs_aim_player, "Actor aims at nearest player for the duration of the cs, or until overridden (overrides look)", _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, cs_aim_object, cs_aim_object, "Actor aims at the object for the duration of the cs, or until overridden (overrides look)", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_GAME_2(_hs_type_void, cs_face, cs_face, "Actor faces exactly the point for the remainder of the cs, or until overridden (overrides aim, look)", _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_GAME_1(_hs_type_void, cs_face_player, cs_face_player, "Actor faces exactly the nearest player for the duration of the cs, or until overridden (overrides aim, look)", _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, cs_face_object, cs_face_object, "Actor faces exactly the given object for the duration of the cs, or until overridden (overrides aim, look)", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_COMMAND_SCRIPT_GAME_3(_hs_type_void, cs_move_in_direction, cs_move_in_direction, "Actor moves at given angle, for the given distance, optionally with the given facing (angle, distance, facing)", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_pause, cs_pause, "The actor does nothing for the given number of seconds", _hs_type_real);
HS_FUNCTION_GAME_1(_hs_type_void, cs_shoot, cs_shoot_at_target, "Actor is allowed to shoot at its target or not", _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, cs_shoot, cs_shoot_at_target2, "Actor shoots at given target", _hs_type_boolean, _hs_type_object);
HS_FUNCTION_GAME_2(_hs_type_void, cs_shoot_point, cs_shoot_at_point, "Actor shoots at given point", _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_GAME_1(_hs_type_void, cs_vehicle_speed, cs_vehicle_speed, "Set the speed at which the actor will drive a vehicle, expressed as a multiplier 0-1", _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_grenade, cs_grenade, "Actor throws a grenade, either by tossing (arg2=0), lobbing (1) or bouncing (2)", _hs_type_point_ref, _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_jump, cs_jump, "Actor jumps in direction of angle at the given velocity (angle, velocity)", _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_jump_to_point, cs_jump_to_point, "Actor jumps with given horizontal and vertical velocity", _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_vocalize, cs_vocalize, "Actor emits vocalization of given type", _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_play_sound, cs_play_sound, "Actor plays an impulse sound and the atom blocks until it is complete", _hs_type_sound);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_play_sound, cs_play_sound2, "Actor plays an impulse sound and the atom blocks for the given percentage of the sound's total length", _hs_type_sound, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_3(_hs_type_void, cs_play_sound, cs_play_sound3, "Actor plays an impulse sound and the atom blocks for the given percentage of the sound's total length, at the given volume (0..1)", _hs_type_sound, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_stop_sound, cs_stop_sound, "Stops the specified impulse sound.", _hs_type_sound);
HS_FUNCTION_COMMAND_SCRIPT_GAME_4(_hs_type_void, cs_custom_animation, cs_start_custom_animation, "starts a custom animation playing on the unit (interpolates into animation if last parameter is TRUE)", _hs_type_animation_graph, _hs_type_string_id, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_void, cs_stop_custom_animation, cs_stop_custom_animation, "Stop running a custom animation");
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_play_line, cs_play_line, "Play the named line in the current scene", _hs_type_string_id);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_die, cs_die, "Actor dies in specified manner", _hs_type_short_integer);
HS_FUNCTION_GAME_2(_hs_type_void, cs_teleport, cs_teleport, "Actor teleports to point1 facing point2", _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_2(_hs_type_void, cs_animate, cs_animate, "Actor performs animation with given modifier (anim-ref, modifier)", _hs_type_long_integer, _hs_type_short_integer);
HS_FUNCTION_GAME_1(_hs_type_void, cs_movement_mode, cs_movement_mode, "Actor switches to given animation mode", _hs_type_short_integer);
HS_FUNCTION_GAME_1(_hs_type_void, cs_crouch, cs_crouch, "Actor crouches for the remainder of the command script, or until overridden", _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, cs_crouch, cs_crouch2, "Actor crouches / uncrouches, transitioning over the given number of seconds", _hs_type_boolean, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_set_pathfinding_radius, cs_set_pathfinding_radius, "Sets the actor's pathfinding radius (this distance at which a destination is considered to have been reached) for the remainder of the command script", _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_go_to_vehicle, cs_go_to_vehicle, "Actor gets in the appropriate vehicle", _hs_type_vehicle);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_set_behavior, cs_set_behavior, "Actor performs the indicated behavior", _hs_type_ai_behavior);
HS_FUNCTION_COMMAND_SCRIPT_GAME_4(_hs_type_void, cs_formation, cs_formation, "Actor initiates a formation of the given type at the given point, facing (initially) at the given other point. Formation types are (0) 1x column (1) 2x column ... (4) wall (5) wedge.", _hs_type_short_integer, _hs_type_ai, _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_1(_hs_type_void, cs_deploy_turret, cs_deploy_turret, "Deploy a turret at the given script point", _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_GAME_4(_hs_type_void, cs_approach, cs_approach, "(approach <object> <distance> <max-distance> <follow-distance>)", _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_4(_hs_type_void, cs_start_approach, cs_start_approach, "(approach <object> <distance> <max-distance> <follow-distance>) NON-BLOCKING", _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_3(_hs_type_void, cs_approach_player, cs_approach_player, "(approach player <distance> <max-distance> <follow-distance>)", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_3(_hs_type_void, cs_start_approach_player, cs_start_approach_player, "(approach <distance> <max-distance> <follow-distance>) NON-BLOCKING", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_GAME_0(_hs_type_void, cs_approach_stop, cs_approach_stop, "Actor stops approaching");
HS_FUNCTION_GAME_1(_hs_type_void, cs_ignore_obstacles, cs_ignore_obstacles, "Actor does not avoid obstacles when true", _hs_type_boolean);
HS_FUNCTION_GAME_2(_hs_type_void, cs_turn_sharpness, cs_turn_sharpness, "Set the sharpness of a vehicle turn (values 0 -> 1). Only applicable to nondirectional flying vehicles (e.g. dropships)", _hs_type_boolean, _hs_type_real);
HS_FUNCTION_GAME_1(_hs_type_void, cs_vehicle_speed_instantaneous, cs_vehicle_speed_instantaneous, "Set the instantaneous speed of the vehicle we're driving", _hs_type_real);
HS_FUNCTION_GAME_1(_hs_type_void, cs_vehicle_boost, cs_boost, "Enables or disables boost", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_abort_on_alert, cs_abort_on_alert, "Command script ends prematurely when actor's combat status raises to 'alert' or higher", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_abort_on_damage, cs_abort_on_damage, "Command script ends prematurely when actor is damaged", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_abort_on_combat_status, cs_abort_on_combat_status, "Command script ends prematurely when actor's combat status rises to given level", _hs_type_short_integer);
HS_FUNCTION_GAME_1(_hs_type_void, cs_enable_targeting, cs_enable_targeting, "Actor autonomous target selection enabled/disabled.", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_enable_looking, cs_enable_looking, "Actor autonomous looking enabled/disabled.", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_enable_moving, cs_enable_moving, "Actor autonomous moving enabled/disabled.", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_enable_dialogue, cs_enable_dialogue, "Actor combat dialogue enabled/disabled.", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_suppress_dialogue_global, cs_suppress_dialogue_global, "Combat dialogue is suppressed for the remainder of the command script", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, cs_set_style, cs_set_style, "Override the actor's style", _hs_type_style);
HS_FUNCTION_GAME_1(_hs_type_void, cs_force_combat_status, cs_force_combat_status, "Force the actor's combat status (0= no override, 1= asleep, 2=idle, 3= alert, 4= active)", _hs_type_short_integer);
HS_FUNCTION_GAME_1(_hs_type_void, cs_enable_pathfinding_failsafe, cs_enable_pathfinding_failsafe, "Actor blocks until pathfinding calls succeed", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, camera_control, director_script_camera, "toggles script control of the camera.", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, camera_set, scripted_camera_set_absolute, "moves the camera to the specified camera point over the specified number of ticks.", _hs_type_cutscene_camera_point, _hs_type_short_integer);
HS_FUNCTION_3(_hs_type_void, camera_set_relative, scripted_camera_set, "moves the camera to the specified camera point over the specified number of ticks (position is relative to the specified object).", _hs_type_cutscene_camera_point, _hs_type_short_integer, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, camera_set_animation, scripted_camera_set_animation, "begins a prerecorded camera animation.", _hs_type_animation_graph, _hs_type_string_id);
HS_FUNCTION_4(_hs_type_void, camera_set_animation_relative, scripted_camera_set_animation_relative, "begins a prerecorded camera animation synchronized to unit relative to cutscene flag.", _hs_type_animation_graph, _hs_type_string_id, _hs_type_unit, _hs_type_cutscene_flag);
HS_FUNCTION_5(_hs_type_void, camera_predict_resources_at_frame, scripted_camera_predict_resources_at_frame, "predict resources at a frame in camera animation.", _hs_type_animation_graph, _hs_type_string_id, _hs_type_unit, _hs_type_cutscene_flag, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, camera_predict_resources_at_point, scripted_camera_predict_resources_at_point, "predict resources given a camera point", _hs_type_cutscene_camera_point);
HS_FUNCTION_1(_hs_type_void, camera_set_first_person, scripted_camera_set_first_person, "makes the scripted camera follow a unit.", _hs_type_unit);
HS_FUNCTION_0(_hs_type_short_integer, camera_time, scripted_camera_time_in_hs_ticks, "returns the number of ticks remaining in the current camera interpolation.");
HS_FUNCTION_2(_hs_type_void, camera_set_field_of_view, scripted_camera_set_field_of_view, "sets the field of view", _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, camera_set_pan, scripted_camera_set_pan, "moves the camera to the specified camera point over the specified number of ticks with a constant speed.", _hs_type_cutscene_camera_point, _hs_type_short_integer);
HS_FUNCTION_7(_hs_type_void, camera_pan, scripted_camera_pan, "camera_pan <start point> <end point> <ticks> <ease-in ticks> <start velocity scale> <ease-out ticks> <end velocity scale>", _hs_type_cutscene_camera_point, _hs_type_cutscene_camera_point, _hs_type_short_integer, _hs_type_short_integer, _hs_type_real, _hs_type_short_integer, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, debug_camera_save, director_save_camera, "saves the camera position and facing.");
HS_FUNCTION_0(_hs_type_void, debug_camera_load, director_load_camera, "loads the saved camera position and facing.");
HS_FUNCTION_1(_hs_type_void, debug_camera_save_name, director_save_camera_named, "saves the camera position and facing to filename", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, debug_camera_load_name, director_load_camera_named, "loads the camera position and facing from filename", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, director_debug_camera, director_debug_camera, "enable/disable camera debugging", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_enum_game_difficulty, game_difficulty_get, game_difficulty_level_get_ignore_easy, "returns the current difficulty setting, but lies to you and will never return easy, instead returning normal");
HS_FUNCTION_0(_hs_type_enum_game_difficulty, game_difficulty_get_real, game_difficulty_level_get, "returns the actual current difficulty setting without lying");
HS_FUNCTION_1(_hs_type_void, pvs_set_object, game_pvs_scripted_set_object, "sets the specified object as the special place that activates everything it sees.", _hs_type_object);
HS_FUNCTION_1(_hs_type_void, pvs_set_camera, game_pvs_scripted_set_camera_point, "sets the specified cutscene camera point as the special place that activates everything it sees.", _hs_type_cutscene_camera_point);
HS_FUNCTION_0(_hs_type_void, pvs_clear, game_pvs_scripted_clear, "removes the special place that activates everything it sees.");
HS_FUNCTION_0(_hs_type_void, players_unzoom_all, player_control_unzoom_all, "resets zoom levels on all players");
HS_FUNCTION_1(_hs_type_void, player_enable_input, player_input_enable, "toggle player input. the player can still free-look, but nothing else.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, player_disable_movement, player_input_mostly_inhibit, "toggle player input. the look stick works, but nothing else.", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_boolean, player_flashlight_on, player_flashlight_on, "returns true if any player has a flashlight on");
HS_FUNCTION_0(_hs_type_boolean, player_active_camouflage_on, player_active_camouflage_on, "returns true if any player is active camouflaged");
HS_FUNCTION_1(_hs_type_boolean, player_camera_control, scripted_player_control_set_camera_control, "enables/disables camera control globally", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, player_action_test_reset, player_control_action_test_reset, "resets the player action test state so that all tests will return false.");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_jump, player_control_action_test_jump, "returns true if any player has jumped since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_primary_trigger, player_control_action_test_primary_trigger, "returns true if any player has used primary trigger since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_grenade_trigger, player_control_action_test_grenade_trigger, "returns true if any player has used grenade trigger since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_vision_trigger, player_control_action_test_vision_trigger, "returns true if any player has used vision trigger since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_zoom, player_control_action_test_zoom, "returns true if any player has hit the zoom button since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_rotate_weapons, player_control_action_test_rotate_weapons, "returns true if any player has hit the rotate-weapon button since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_rotate_grenades, player_control_action_test_rotate_grenades, "returns true if any player has hit the rotate-grenades button since the last call to (player_action_test_reset).");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_melee, player_control_action_test_melee, "returns true if any player has hit the melee button since the last call to (player_action_test_reset).");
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
HS_FUNCTION_0(_hs_type_boolean, player0_looking_up, player0_looking_up, "true if the first player is looking up");
HS_FUNCTION_0(_hs_type_boolean, player0_looking_down, player0_looking_down, "true if the first player is looking down");
HS_FUNCTION_0(_hs_type_void, player_action_test_look_up_begin, player_control_action_test_look_up_begin, "sets up player look up test");
HS_FUNCTION_0(_hs_type_void, player_action_test_look_down_begin, player_control_action_test_look_down_begin, "sets down player look down test");
HS_FUNCTION_0(_hs_type_void, player_action_test_look_pitch_end, player_control_action_test_look_pitch_end, "ends the look pitch testing");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_lookstick_forward, player_control_action_test_lookstick_forward, "true if the first player pushed forward on lookstick");
HS_FUNCTION_0(_hs_type_boolean, player_action_test_lookstick_backward, player_control_action_test_lookstick_backward, "true if the first player pushed backward on lookstick");
HS_FUNCTION_2(_hs_type_void, debug_teleport_player, test_player_teleport, "for testing: teleports one player to another's location", _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, map_reset, main_reset_map, "starts the map from the beginning.");
HS_FUNCTION_1(_hs_type_void, switch_bsp, main_switch_structure_bsp, "takes off your condom and changes to a different structure bsp", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, switch_bsp_by_name, main_switch_structure_bsp_alias, "leaves your condom on and changes to a different structure bsp by name", _hs_type_structure_bsp);
HS_FUNCTION_0(_hs_type_short_integer, structure_bsp_index, global_structure_bsp_index_get, "returns the current structure bsp index");
HS_FUNCTION_1(_hs_type_void, crash, main_crash, "crashes (for debugging).", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, version, main_print_version, "prints the build version.");
HS_FUNCTION_0(_hs_type_void, status, main_status_print, "prints the value of all global status variables.");
HS_FUNCTION_3(_hs_type_void, record_movie, movie_record, "<frame rate> <seconds> <screen size>", _hs_type_short_integer, _hs_type_long_integer, _hs_type_short_integer);
HS_FUNCTION_5(_hs_type_void, record_movie_distributed, movie_record_distributed, "<frame rate> <seconds> <screen size> <mod count> <mod index>", _hs_type_short_integer, _hs_type_long_integer, _hs_type_short_integer, _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, screenshot, screenshot_single, "takes a screenshot and saves as <name>.tif", _hs_type_string);
HS_FUNCTION_2(_hs_type_void, screenshot_big, screenshot_multiple, "takes an NxN multiple-page screenshot and saves as <name>.tif", _hs_type_short_integer, _hs_type_string);
HS_FUNCTION_2(_hs_type_void, screenshot_big_jittered, screenshot_jittered, "takes an NxN subpixel sampled 640x480 screenshot and saves as <name>.tif", _hs_type_short_integer, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, screenshot_cubemap, screenshot_cubemap, "takes a cubemap screenshot and saves as <name>.tif", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, main_menu, main_menu_launch, "goes back to the main menu");
HS_FUNCTION_0(_hs_type_void, main_halt, main_halt_and_display_errors, "goes to a halted pregame state");
HS_FUNCTION_1(_hs_type_void, map_name, main_game_launch_legacy, "the same as game_start: launches a game for debugging purposes", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, game_multiplayer, main_game_launch_set_multiplayer_variant, "debug map launching: sets the multiplayer variant for the next map.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, game_splitscreen, main_game_launch_set_multiplayer_splitscreen_count, "debug map launching: sets the number of multiplayer splitscreen players for the next map.", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, game_difficulty, main_game_launch_set_difficulty, "debug map launching: sets the difficulty of the next map.", _hs_type_enum_game_difficulty);
HS_FUNCTION_1(_hs_type_void, game_coop_players, main_game_launch_set_coop_player_count, "debug map launching: sets the number of coop players for the next map.", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, game_initial_bsp, main_game_launch_set_initial_structure_bsp_index, "debug map launching: sets the initial bsp for the next map.", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, game_tick_rate, main_game_launch_set_tick_rate, "debug map launching: sets the tick rate for the next map.", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, game_start, main_game_launch, "debug map launching: starts a game on the specified map.", _hs_type_string);
HS_FUNCTION_3(_hs_type_void, game_rate, game_time_set_rate_scale, "changes game update rate (DANGER: only use if you know what you're doing!)", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_STUB_0(_hs_type_void, texture_cache_flush, texture_cache_flush, "don't make me kick your ass");
HS_FUNCTION_STUB_0(_hs_type_void, geometry_cache_flush, geometry_cache_flush, "we fear change");
HS_FUNCTION_0(_hs_type_void, sound_cache_flush, sound_cache_flush, "i'm a rebel!");
HS_FUNCTION_0(_hs_type_void, animation_cache_flush, animation_cache_flush, "it's just sooooo wrong");
HS_FUNCTION_0(_hs_type_void, font_cache_flush, font_cache_flush, "");
HS_FUNCTION_0(_hs_type_void, texture_cache_test_malloc, texture_cache_test_malloc, "");
HS_FUNCTION_0(_hs_type_void, debug_memory, debug_dump_memory, "dumps memory leaks.");
HS_FUNCTION_0(_hs_type_void, debug_memory_by_file, debug_dump_memory_by_file, "dumps memory leaks by source file.");
#ifdef DEBUG
HS_FUNCTION_1(_hs_type_void, debug_memory_for_file, debug_dump_memory_for_file, "dumps memory leaks from the specified source file.", _hs_type_string);
#else
HS_FUNCTION_GAME_1(_hs_type_void, debug_memory_for_file, debug_dump_memory_for_file, "dumps memory leaks from the specified source file.", _hs_type_string);
#endif
HS_FUNCTION_TAG_0(_hs_type_void, debug_tags, tag_groups_dump_memory, "writes all memory being used by tag files into tag_dump.txt");
HS_FUNCTION_TAG_0(_hs_type_void, tags_verify_all, tags_verify_all, "verifies usage of infidel fields is correct");
HS_FUNCTION_0(_hs_type_void, profile_reset, profile_reset, "resets profiling data.");
HS_FUNCTION_1(_hs_type_void, profile_activate, profile_sections_activate, "activates profile sections based on a substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, profile_deactivate, profile_sections_deactivate, "deactivates profile sections based on a substring.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, profile_mode, profile_set_mode_by_name, "sets the current profiling mode.", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, collision_log_enable, collision_log_enable, "enables or disables collision logging.", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, damage_control_get, damage_control_get, "gets a damage control setting by string", _hs_type_string);
HS_FUNCTION_2(_hs_type_void, damage_control_set, damage_control_set, "sets a damage control setting by string", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_void, ai_lines, ai_profile_change_render_spray, "cycles through AI line-spray modes");
HS_FUNCTION_GAME_0(_hs_type_void, ai_debug_sound_point_set, ai_debug_sound_point_set, "drops the AI debugging sound point at the camera location");
HS_FUNCTION_GAME_1(_hs_type_void, ai_dialogue_break_on_vocalization, ai_scripting_break_on_vocalization, "break when the following vocalization is chosen for utterance", _hs_type_string_id);
HS_FUNCTION_4(_hs_type_void, fade_in, scripted_player_effect_screen_fade_in, "does a screen fade in from a particular color", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_4(_hs_type_void, fade_out, scripted_player_effect_screen_fade_out, "does a screen fade out to a particular color", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_0(_hs_type_void, cinematic_start, cinematic_start, "initializes game to start a cinematic (interruptive) cutscene");
HS_FUNCTION_0(_hs_type_void, cinematic_stop, cinematic_stop, "initializes the game to end a cinematic (interruptive) cutscene");
HS_FUNCTION_0(_hs_type_void, cinematic_skip_start_internal, cinematic_skip_start, "");
HS_FUNCTION_0(_hs_type_void, cinematic_skip_stop_internal, cinematic_skip_stop, "");
HS_FUNCTION_1(_hs_type_void, cinematic_show_letterbox, cinematic_show_letterbox, "sets or removes the letterbox bars", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cinematic_show_letterbox_immediate, cinematic_show_letterbox_immediate, "sets or removes the letterbox bars", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cinematic_set_title, cinematic_set_title, "activates the chapter title", _hs_type_cutscene_title);
HS_FUNCTION_2(_hs_type_void, cinematic_set_title_delayed, cinematic_set_title_delayed, "activates the chapter title, delayed by <real> seconds", _hs_type_cutscene_title, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_suppress_bsp_object_creation, cinematic_scripting_suppress_bsp_object_creation, "suppresses or enables the automatic creation of objects during cutscenes due to a bsp switch", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cinematic_subtitle, hs_subtitle, "displays the named subtitle for <real> seconds", _hs_type_string_id, _hs_type_real);
HS_FUNCTION_GAME_0(_hs_type_void, attract_mode_start, attract_mode_start, "starts an attract mode movie");
HS_FUNCTION_GAME_1(_hs_type_void, attract_mode_set_seconds, attract_mode_set_countdown_length, "sets number of seconds of the attract mode countdown timer.", _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, game_won, game_won, "causes the player to successfully finish the current level and move to the next");
HS_FUNCTION_1(_hs_type_void, game_lost, game_lost, "marks the game as lost or not lost", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, game_revert, main_revert_map_scripting, "causes the player to revert to his previous saved game (for testing, the first bastard that does this to me gets it in the head)");
HS_FUNCTION_0(_hs_type_boolean, game_is_cooperative, game_is_cooperative, "returns TRUE if the game is cooperative");
HS_FUNCTION_0(_hs_type_boolean, game_is_playtest, game_is_playtest, "returns the hs global boolean 'global_playtest_mode' which can be set in your init.txt");
HS_FUNCTION_1(_hs_type_void, game_can_use_flashlights, game_can_use_flashlights_set, "allows or disallows the user of player flashlights", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, game_save_and_quit, main_save_and_exit_campaign, "save & quit to the main menu");
HS_FUNCTION_0(_hs_type_void, game_save_unsafe, main_save_map, "saves right now, even if the game is in an immediate-loss state (NEVER USE THIS! EVER!)");
HS_FUNCTION_2(_hs_type_void, debug_spawning, game_engine_debug_spawning, "debugs spawn points for the inputted player", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, king_set_hill, game_engine_king_set_hill, "sets which index the active hill should be", _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, core_load, main_load_core, "loads debug game state from core\\core.bin");
HS_FUNCTION_1(_hs_type_void, core_load_name, main_load_core_name, "loads debug game state from core\\<path>", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, core_save, main_save_core, "saves debug game state to core\\core.bin");
HS_FUNCTION_1(_hs_type_void, core_save_name, main_save_core_name, "saves debug game state to core\\<path>", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, core_load_game, main_game_load_from_core, "loads level and game state from core\\core.bin");
HS_FUNCTION_1(_hs_type_void, core_load_game_name, main_game_load_from_core_name, "loads level and game state from core\\<path>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, core_regular_upload_to_debug_server, game_state_toggle_periodic_uploading_to_debug_server, "toggle periodic core uploading to debug server", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, core_set_upload_option, game_state_set_test_options, "sets options for game state uploading (current options are 'default', 'repro', and 'stress'", _hs_type_string);
HS_FUNCTION_STUB_0(_hs_type_void, film_play_hack, saved_film_play_hack, "temporary film playback hack");
HS_FUNCTION_0(_hs_type_boolean, game_safe_to_save, game_safe_to_save, "returns FALSE if it would be a bad idea to save the player's game right now");
HS_FUNCTION_0(_hs_type_boolean, game_safe_to_speak, game_safe_to_speak, "returns FALSE if it would be a bad idea to play mission dialog right now");
HS_FUNCTION_0(_hs_type_boolean, game_all_quiet, game_all_quiet, "returns FALSE if there are bad guys around, projectiles in the air, etc.");
HS_FUNCTION_0(_hs_type_void, game_save, game_save_safe, "checks to see if it is safe to save game, then saves (gives up after 8 seconds)");
HS_FUNCTION_0(_hs_type_void, game_save_cancel, game_save_cancel, "cancels any pending game_save, timeout or not");
HS_FUNCTION_0(_hs_type_void, game_save_no_timeout, game_save_no_timeout, "checks to see if it is safe to save game, then saves (this version never gives up)");
HS_FUNCTION_0(_hs_type_void, game_save_immediate, game_save_immediate, "disregards player's current situation and saves (BE VERY CAREFUL!)");
HS_FUNCTION_0(_hs_type_boolean, game_saving, game_saving, "checks to see if the game is trying to save the map.");
HS_FUNCTION_0(_hs_type_boolean, game_reverted, game_state_reverted, "don't use this for anything, you black-hearted bastards.");
HS_FUNCTION_8(_hs_type_void, sound_set_tag_parameter_unsafe, scripted_sound_set_tag_parameter_unsafe, "this is the second sign of the coming of the antichrist", _hs_type_string, _hs_type_string, _hs_type_long_integer, _hs_type_long_integer, _hs_type_long_integer, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, sound_impulse_predict, scripted_sound_predict, "your mom part 2.", _hs_type_sound);
HS_FUNCTION_4(_hs_type_void, sound_impulse_trigger, scripted_sound_trigger, "plays an impulse sound from the specified source object (or \"none\"), with the specified scale.", _hs_type_sound, _hs_type_object, _hs_type_real, _hs_type_long_integer);
HS_FUNCTION_3(_hs_type_void, sound_impulse_start, scripted_sound_new, "plays an impulse sound from the specified source object (or \"none\"), with the specified scale.", _hs_type_sound, _hs_type_object, _hs_type_real);
HS_FUNCTION_5(_hs_type_void, sound_impulse_start_cinematic, scripted_sound_new_cutscene, "<sound> <object> <scale> <3d gain> <first person gain> plays an impulse sound from the specified source object.", _hs_type_sound, _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, sound_impulse_start_effect, scripted_sound_new_with_effect, "plays an impulse sound from the specified source object (or \"none\"), with the specified scale and effect.", _hs_type_sound, _hs_type_object, _hs_type_real, _hs_type_string_id);
HS_FUNCTION_1(_hs_type_long_integer, sound_impulse_time, scripted_sound_time_legacy_do_not_use, "returns the time remaining for the specified impulse sound.", _hs_type_sound);
HS_FUNCTION_2(_hs_type_long_integer, sound_impulse_time, scripted_sound_time_explicit_hs_ticks, "<sound> <total playing time> returns the time remaining for the specified impulse sound based on <total playing time>.", _hs_type_sound, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_long_integer, sound_impulse_language_time, scripted_sound_language_time_explicit_hs_ticks, "returns the time remaining for the specified impulse sound. DO NOT CALL IN CUTSCENES.", _hs_type_sound);
HS_FUNCTION_1(_hs_type_void, sound_impulse_stop, scripted_sound_stop, "stops the specified impulse sound.", _hs_type_sound);
HS_FUNCTION_3(_hs_type_void, sound_impulse_start_3d, scripted_sound_new_3d, "<sound> <azimuth> <scale> at the sound's minimum distance", _hs_type_sound, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, sound_looping_predict, scripted_foley_predict, "your mom.", _hs_type_looping_sound);
HS_FUNCTION_3(_hs_type_void, sound_looping_start, scripted_looping_sound_start, "plays a looping sound from the specified source object (or \"none\"), with the specified scale.", _hs_type_looping_sound, _hs_type_object, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, sound_looping_stop, scripted_looping_sound_stop, "stops the specified looping sound.", _hs_type_looping_sound);
HS_FUNCTION_1(_hs_type_void, sound_looping_stop_immediately, scripted_looping_sound_stop_immediately, "stops the specified looping sound immediately.", _hs_type_looping_sound);
HS_FUNCTION_2(_hs_type_void, sound_looping_set_scale, scripted_looping_sound_set_scale, "changes the scale of the sound (which should affect the volume) within the range 0 to 1.", _hs_type_looping_sound, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, sound_looping_set_alternate, scripted_looping_sound_set_alternate, "enables or disables the alternate loop/alternate end for a looping sound.", _hs_type_looping_sound, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, sound_loop_spam, scripting_looping_sound_spam, "start all loaded looping sounds");
HS_FUNCTION_2(_hs_type_void, sound_class_show_channel, sound_classes_show_in_channel_debug, "shows/hides sound classes w/ substring in debug_sound_channels view", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, sound_class_debug_sound_start, sound_classes_debug_sound_start, "shows/hides when sounds of sound classes w/ substring start", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, debug_sounds_enable, debug_sound_classes_enable, "enables or disables all sound classes matching the substring.", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, sound_class_set_gain, scripting_sound_class_set_gain, "changes the gain on the specified sound class(es) to the specified gain over the specified number of ticks.", _hs_type_string, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_3(_hs_type_void, sound_class_set_gain_db, scripting_sound_class_set_gain_db, "changes the gain on the specified sound class(es) to the specified gain(dB) over the specified number of ticks.", _hs_type_string, _hs_type_real, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, sound_class_enable_ducker, scripting_sound_class_enable_ducker, "enables or disables the ducker on all sound classes matching the substring.", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, debug_sound_environment_parameter, platform_sound_set_debug_sound_environment_parameter, "", _hs_type_long_integer, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, sound_set_global_effect, scripted_game_sound_player_effects_set_global_effect, "bleh", _hs_type_string_id, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, sound_set_global_effect_scale, scripted_game_sound_player_effects_set_global_effect_scale, "more bleh", _hs_type_string_id, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, sound_set_trace_callback_level, sound_set_trace_callback_level, "set Miles tracing callback depth", _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, sound_dump_miles_debug, sound_dump_miles_debug, "dump Miles timing info and other goodies");
HS_FUNCTION_2(_hs_type_void, vehicle_hover, vehicle_hover, "stops the vehicle from running real physics and runs fake hovering physics instead.", _hs_type_vehicle, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_long_integer, vehicle_count_bipeds_killed, vehicle_count_bipeds_killed, "returns how many people this vehicle has killed", _hs_type_vehicle);
HS_FUNCTION_1(_hs_type_void, biped_ragdoll, biped_ragdoll, "given a dead biped, turns on ragdoll", _hs_type_unit);
HS_FUNCTION_GAME_2(_hs_type_void, hud_cinematic_fade, scripted_hud_set_fade, "parameter 1 is how, parameter 2 is when", _hs_type_real, _hs_type_real);
HS_FUNCTION_GAME_1(_hs_type_boolean, show_hud, scripted_show_hud, "shows or hides the hud", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_boolean, show_hud_help_text, scripted_show_hud_help_text, "shows or hides the hud help text", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_boolean, show_hud_messages, scripted_show_hud_messages, "shows or hides the hud messages", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, enable_hud_help_flash, scripted_hud_set_flashing_state, "starts/stops the help text flashing", _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_void, hud_help_flash_restart, scripted_hud_restart_flashing, "resets the timer for the help text flashing");
HS_FUNCTION_1(_hs_type_void, hud_show_training_text, player_training_show_scripted_training_text, "true turns on scripted training text", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, hud_set_training_text, player_training_set_scripted_training_text, "sets the string id fo the scripted training text", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_void, hud_enable_training, player_training_enable_scripted, "true turns training on, false turns it off.", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, player_training_activate_flashlight, player_training_activate_flashlight, "guess");
HS_FUNCTION_0(_hs_type_void, player_training_activate_crouch, player_training_activate_crouch, "guess");
HS_FUNCTION_0(_hs_type_void, player_training_activate_stealth, player_training_activate_stealth, "guess");
HS_FUNCTION_GAME_4(_hs_type_void, activate_nav_point_flag, hud_unit_activate_nav_point_with_flag, "activates a nav point type <string> attached to (local) player <unit> anchored to a flag with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_unit, _hs_type_cutscene_flag, _hs_type_real);
HS_FUNCTION_GAME_4(_hs_type_void, activate_nav_point_object, hud_unit_activate_nav_point_with_object, "activates a nav point type <string> attached to (local) player <unit> anchored to an object with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_unit, _hs_type_object, _hs_type_real);
HS_FUNCTION_GAME_4(_hs_type_void, activate_team_nav_point_flag, hud_activate_team_nav_point_with_flag, "activates a nav point type <string> attached to a team anchored to a flag with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_enum_team, _hs_type_cutscene_flag, _hs_type_real);
HS_FUNCTION_GAME_4(_hs_type_void, activate_team_nav_point_object, hud_activate_team_nav_point_with_object, "activates a nav point type <string> attached to a team anchored to an object with a vertical offset <real>. If the player is not local to the machine, this will fail", _hs_type_navpoint, _hs_type_enum_team, _hs_type_object, _hs_type_real);
HS_FUNCTION_GAME_2(_hs_type_void, deactivate_nav_point_flag, hud_unit_deactivate_nav_point_with_flag, "deactivates a nav point type attached to a player <unit> anchored to a flag", _hs_type_unit, _hs_type_cutscene_flag);
HS_FUNCTION_GAME_2(_hs_type_void, deactivate_nav_point_object, hud_unit_deactivate_nav_point_with_object, "deactivates a nav point type attached to a player <unit> anchored to an object", _hs_type_unit, _hs_type_object);
HS_FUNCTION_GAME_2(_hs_type_void, deactivate_team_nav_point_flag, hud_deactivate_team_nav_point_with_flag, "deactivates a nav point type attached to a team anchored to a flag", _hs_type_enum_team, _hs_type_cutscene_flag);
HS_FUNCTION_GAME_2(_hs_type_void, deactivate_team_nav_point_object, hud_deactivate_team_nav_point_with_object, "deactivates a nav point type attached to a team anchored to an object", _hs_type_enum_team, _hs_type_object);
HS_FUNCTION_0(_hs_type_void, cls, terminal_clear, "clears console text from the screen");
HS_FUNCTION_1(_hs_type_void, error_overflow_suppression, errors_overflow_suppression_enable, "enables or disables the suppression of error spamming", _hs_type_boolean);
HS_FUNCTION_TAG_1(_hs_type_void, error_geometry_show, error_report_show_substring, "highlights all error geometry with a name that includes the given substring", _hs_type_string);
HS_FUNCTION_TAG_1(_hs_type_void, error_geometry_hide, error_report_hide_substring, "hides all error geometry with a name that includes the given substring", _hs_type_string);
HS_FUNCTION_TAG_0(_hs_type_void, error_geometry_show_all, error_report_show_all, "highlights all error geometry");
HS_FUNCTION_TAG_0(_hs_type_void, error_geometry_hide_all, error_report_hide_all, "hides all error geometry");
HS_FUNCTION_TAG_0(_hs_type_void, error_geometry_list, error_report_list, "prints out a list of all error geometry types and counts");
HS_FUNCTION_3(_hs_type_void, player_effect_set_max_translation, scripted_player_effect_set_translation, "<x> <y> <z>", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, player_effect_set_max_rotation, scripted_player_effect_set_rotation, "<yaw> <pitch> <roll>", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, player_effect_set_max_vibration, scripted_player_effect_set_rumble, "<left> <right>", _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, player_effect_start, scripted_player_effect_start, "<max_intensity> <attack time>", _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, player_effect_stop, scripted_player_effect_stop, "<decay>", _hs_type_real);
HS_FUNCTION_STUB_1(_hs_type_void, hud_show_health, scripted_hud_show_health, "hides/shows the health panel", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, hud_blink_health, scripted_hud_blink_health, "starts/stops manual blinking of the health panel", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, hud_show_shield, scripted_hud_show_shield, "hides/shows the shield panel", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, hud_blink_shield, scripted_hud_blink_shield, "starts/stops manual blinking of the shield panel", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, hud_show_motion_sensor, scripted_hud_show_motion_sensor, "hides/shows the motion sensor panel", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, hud_blink_motion_sensor, scripted_hud_blink_motion_sensor, "starts/stops manual blinking of the motion sensor panel", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, hud_show_crosshair, scripted_hud_show_crosshair, "hides/shows the weapon crosshair", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, hud_show_ammo, scripted_hud_show_ammo, "hides/shows the weapon/grenade ammo counter", _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_void, hud_clear_messages, scripted_hud_messages_clear, "clears all non-state messages on the hud");
HS_FUNCTION_GAME_1(_hs_type_void, hud_set_help_text, scripted_hud_set_state_message, "displays <message> as the help text", _hs_type_hud_message);
HS_FUNCTION_GAME_1(_hs_type_void, hud_set_objective_text, scripted_hud_set_objective, "sets <message> as the current objective", _hs_type_hud_message);
HS_FUNCTION_GAME_2(_hs_type_void, hud_set_timer_time, scripted_hud_set_timer_time, "sets the time for the timer to <short> minutes and <short> seconds, and starts and displays timer", _hs_type_short_integer, _hs_type_short_integer);
HS_FUNCTION_GAME_2(_hs_type_void, hud_set_timer_warning_time, scripted_hud_set_timer_warning_cutoff, "sets the warning time for the timer to <short> minutes and <short> seconds", _hs_type_short_integer, _hs_type_short_integer);
HS_FUNCTION_GAME_3(_hs_type_void, hud_set_timer_position, scripted_hud_set_timer_position, "sets the timer upper left position to (x, y)=>(<short>, <short>)", _hs_type_short_integer, _hs_type_short_integer, _hs_type_enum_hud_corner);
HS_FUNCTION_GAME_1(_hs_type_void, show_hud_timer, scripted_hud_show_timer, "displays the hud timer", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, pause_hud_timer, scripted_hud_pause_timer, "pauses or unpauses the hud timer", _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_short_integer, hud_get_timer_ticks, scripted_hud_get_timer_hs_ticks, "returns the ticks left on the hud timer");
HS_FUNCTION_1(_hs_type_void, time_code_show, scripted_time_code_show, "shows the time code timer", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, time_code_start, scripted_time_code_start, "starts/stops the time code timer", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, time_code_reset, scripted_time_code_reset, "resets the time code timer");
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_include, rasterizer_profile_shaders_include, "", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_include_all, rasterizer_profile_shaders_include_all, "");
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_include_all_except, rasterizer_profile_shaders_include_all_except, "", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_exclude, rasterizer_profile_shaders_exclude, "", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_exclude_all, rasterizer_profile_shaders_exclude_all, "");
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_exclude_all_except, rasterizer_profile_shaders_exclude_all_except, "", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, rasterizer_debug_display_bitmap, rasterizer_debug_display_bitmap, "displays a bitmap", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, rasterizer_decals_flush, rasterizer_decals_flush, "flush all decals");
HS_FUNCTION_0(_hs_type_void, rasterizer_lens_flares_clear_for_frame, rasterizer_lens_flares_clear_for_frame, "");
HS_FUNCTION_3(_hs_type_void, rasterizer_test_screen, rasterizer_test_screen_set, "", _hs_type_long_integer, _hs_type_real, _hs_type_real);
HS_FUNCTION_5(_hs_type_void, rasterizer_test_screen_supablur, rasterizer_test_screen_supablur_set, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, rasterizer_test_screen_off, rasterizer_test_screen_off, "");
HS_FUNCTION_2(_hs_type_void, rasterizer_f2, rasterizer_f2, "", _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, rasterizer_f3, rasterizer_f3, "", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_f4, rasterizer_f4, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_5(_hs_type_void, rasterizer_f5, rasterizer_f5, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_6(_hs_type_void, rasterizer_f6, rasterizer_f6, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_decal_depth_bias, rasterizer_decal_depth_bias, "sets the depth bias offset for decals", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_decal_depth_bias_slope_scale, rasterizer_decal_depth_bias_slope_scale, "sets the depth bias slope scale for decals", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_hud_ten_foot, rasterizer_hud_ten_foot, "sets the 10 foot HUD experience implementation", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, rasterizer_blur, rasterizer_blur, "sets the blur (0=disabled, 1=4x, 2=16x)", _hs_type_short_integer);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_model_color, rasterizer_solid_model_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_structure_color, rasterizer_solid_structure_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_structure_instanced_geometry_color, rasterizer_solid_structure_instanced_geometry_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_sky_color, rasterizer_solid_sky_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_color, rasterizer_solid_decorator_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_model_color, rasterizer_solid_decorator_model_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_decal_color, rasterizer_solid_decorator_decal_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_sprite_color, rasterizer_solid_decorator_sprite_color, "", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_TAG_0(_hs_type_void, decorator_rebuild_all, decorator_rebuild_all, "");
HS_FUNCTION_2(_hs_type_void, script_screen_effect_set_value, rasterizer_script_screen_effect_set_value, "sets a screen effect script value", _hs_type_short_integer, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_screen_effect_start, rasterizer_screen_effect_start, "starts screen effect pass TRUE to clear", _hs_type_boolean);
HS_FUNCTION_7(_hs_type_void, cinematic_screen_effect_set_depth_of_field, rasterizer_screen_effect_set_depth_of_field, "sets dof: <seperation dist>, <near blur lower bound> <upper bound> <time> <far blur lower bound> <upper bound> <time>", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_screen_effect_set_crossfade, rasterizer_screen_effect_set_crossfade, "transition-time", _hs_type_real);
HS_FUNCTION_2(_hs_type_void, cinematic_screen_effect_set_crossfade2, rasterizer_screen_effect_set_crossfade2, "transition-time, exponent", _hs_type_real, _hs_type_real);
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
HS_FUNCTION_3(_hs_type_void, lightmaps_expose, structure_lightmap_test_expose, "re-exposes the lightmap palettes", _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_6(_hs_type_void, player_profile_create, player_profile_create_from_command_line, "create a player profile", _hs_type_string, _hs_type_short_integer, _hs_type_short_integer, _hs_type_boolean, _hs_type_boolean, _hs_type_boolean);
HS_FUNCTION_DEBUG_1(_hs_type_void, player_profile_create_corrupt, player_profile_create_and_corrupt_from_command_line, "create a corrupt player profile, for ui testing", _hs_type_string);
HS_FUNCTION_0(_hs_type_boolean, player_has_skills, game_arcani_get_unlockability, "Are you the best?");
HS_FUNCTION_1(_hs_type_void, player_has_mad_secret_skills, game_arcani_unlock_stylus, "You are the best!", _hs_type_long_integer);
HS_FUNCTION_GAME_0(_hs_type_void, controller_invert_look, user_interface_controller_hack_invert_look_all_controllers, "invert look on all attached controllers");
HS_FUNCTION_GAME_1(_hs_type_void, controller_look_speed, user_interface_controller_hack_look_speed_all_controllers, "set look speed for all attached controllers", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, controller_set_look_invert, player0_controller_set_look_invert, "invert player0's look", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_boolean, controller_get_look_invert, player0_controller_get_look_invert, "returns TRUE if player0's look pitch is inverted");
HS_FUNCTION_GAME_1(_hs_type_void, controller_unlock_solo_levels, user_interface_controller_unlock_all_single_player_levels, "unlocks all the solo player levels for <controller index>'s profile", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_long_integer, user_interface_controller_get_last_level_played, hs_user_interface_controller_get_last_level_played, "returns index of last completed solo level for profile index passed in", _hs_type_short_integer);
#ifdef TAG_BUILD
HS_FUNCTION_STUB_0(_hs_type_void, ui_load_main_menu, debug_user_interface_load_main_menu, "loads the main menu screen");
HS_FUNCTION_STUB_1(_hs_type_void, ui_text_bounds, debug_enable_text_bounds, "toggle rendering of ui text boundaries", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, ui_show_title_safe_bounds, debug_render_title_safe_bounds, "toggle display of title safe boundary", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, ui_element_bounds, set_debug_frame_element_bounds, "toggle rendering of widget tag block bounds", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, ui_screen_tag, user_interface_test_screen, "test a ui screen", _hs_type_string);
#else
HS_FUNCTION_0(_hs_type_void, ui_debug_load_main_menu, debug_user_interface_load_main_menu, "loads the main menu screen");
HS_FUNCTION_1(_hs_type_void, ui_debug_text_bounds, debug_enable_text_bounds, "toggle rendering of ui text boundaries", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ui_debug_show_title_safe_bounds, debug_render_title_safe_bounds, "toggle display of title safe boundary", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ui_debug_element_bounds, set_debug_frame_element_bounds, "toggle rendering of widget tag block bounds", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ui_debug_screen_tag, user_interface_test_screen, "test a ui screen", _hs_type_string);
#endif
HS_FUNCTION_GAME_0(_hs_type_void, ui_transition_out_console_window, user_interface_test_transition_out_console_screen, "transition out any ui on the console window");
#ifdef TAG_BUILD
HS_FUNCTION_STUB_1(_hs_type_void, ui_show_screen_tag_path, user_interface_debug_set_display_screen_tag_path, "display tag path of screens as they load", _hs_type_boolean);
HS_FUNCTION_STUB_1(_hs_type_void, ui_show_current_screen_tag, user_interface_debug_show_current_screen_tag, "displays the current tag path on a specified channel", _hs_type_string);
#else
HS_FUNCTION_1(_hs_type_void, ui_debug_show_screen_tag_path, user_interface_debug_set_display_screen_tag_path, "display tag path of screens as they load", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ui_debug_show_current_screen_tag, user_interface_debug_show_current_screen_tag, "displays the current tag path on a specified channel", _hs_type_string);
#endif
HS_FUNCTION_GAME_1(_hs_type_void, ui_set_beta, user_interface_set_beta_version, "set ui beta testing on/off", _hs_type_boolean);
HS_FUNCTION_GAME_1(_hs_type_void, ui_memory_dump, user_interface_memory_dump, "dump the UI memory tracked allocations to a specified file", _hs_type_string);
HS_FUNCTION_GAME_1(_hs_type_void, ui_set_automation_mode, hs_user_interface_set_automation_mode, "set ui automation mode", _hs_type_string);
HS_FUNCTION_GAME_1(_hs_type_void, ui_set_automation_hopper_type, user_interface_set_automation_hopper_type, "set ui / mp automation hopper", _hs_type_short_integer);
HS_FUNCTION_GAME_2(_hs_type_void, ui_set_automation_variant_type_and_map, user_interface_set_automation_variant_type_and_map, "set ui / mp automation variant and mp map", _hs_type_short_integer, _hs_type_long_integer);
HS_FUNCTION_GAME_1(_hs_type_void, ui_set_automation_desired_local_user_count, user_interface_set_automation_desired_local_user_count, "set ui / mp automation desired local user count", _hs_type_short_integer);
HS_FUNCTION_GAME_1(_hs_type_void, ui_set_automation_desired_desired_network_game_player_count, user_interface_set_automation_desired_desired_network_game_player_count, "set ui / mp automation desired network game player count", _hs_type_short_integer);
HS_FUNCTION_GAME_1(_hs_type_void, ui_set_automation_desired_network_game_length_seconds, user_interface_set_automation_desired_network_game_length_seconds, "set ui / mp automation desired game time length", _hs_type_long_integer);
HS_FUNCTION_GAME_1(_hs_type_void, ui_set_automation_desired_network_session_name, user_interface_set_automation_desired_network_session_name, "set ui / mp automation desired session name", _hs_type_string);
HS_FUNCTION_GAME_2(_hs_type_void, ui_set_automation_desired_controller_team, user_interface_set_automation_desired_controller_team, "set desired mp team for a controller", _hs_type_short_integer, _hs_type_short_integer);
HS_FUNCTION_GAME_3(_hs_type_void, ui_set_automation_desired_controller_player_profile, user_interface_set_automation_desired_controller_player_profile, "set desired player profile and gamertag for a controller", _hs_type_short_integer, _hs_type_string, _hs_type_string);
HS_FUNCTION_GAME_0(_hs_type_void, objectives_clear, user_interface_objectives_clear, "clears the mission objectives.");
HS_FUNCTION_GAME_1(_hs_type_void, objectives_show_up_to, user_interface_objectives_show_up_to, "show objectives 0..n", _hs_type_long_integer);
HS_FUNCTION_GAME_1(_hs_type_void, objectives_finish_up_to, user_interface_objectives_finish_up_to, "mark objectives 0..n as complete", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, input_suppress_vibration, input_feedback_suppress, "disable the friggin' vibration", _hs_type_boolean);
HS_FUNCTION_GAME_0(_hs_type_void, update_remote_camera, remote_camera_force_update, "force synchronization of remote machine camera");
HS_FUNCTION_GAME_1(_hs_type_void, net_status_filter, network_status_filter, "filters the set of network status to display", _hs_type_string);
HS_FUNCTION_GAME_0(_hs_type_void, net_sim_reset, network_simulation_reset, "network simulation: resets the simulation state");
HS_FUNCTION_GAME_0(_hs_type_void, net_sim_spike_now, network_simulation_start_latency_spike, "network simulation: starts a latency spike immediately");
HS_FUNCTION_GAME_0(_hs_type_void, net_sim_dropspike_now, network_simulation_start_loss_spike, "network simulation: starts a packet loss spike immediately");
#ifdef TAG_BUILD
HS_FUNCTION_STUB_0(_hs_type_void, net_ping, network_test_ping, "network test: sends a ping");
HS_FUNCTION_STUB_0(_hs_type_void, net_channel_loopback, network_test_channels_loopback, "network test: creates loopback channels");
HS_FUNCTION_STUB_0(_hs_type_void, net_channel_delete, network_test_channels_delete, "network test: deletes all channels");
HS_FUNCTION_STUB_0(_hs_type_void, net_leave_squad, network_test_leave_squad, "network test: leave current squad");
HS_FUNCTION_STUB_1(_hs_type_void, net_delegate_host, network_test_host_handoff, "network test: delegate hosting to the specified player", _hs_type_long_integer);
HS_FUNCTION_STUB_1(_hs_type_void, net_delegate_leader, network_test_delegate_leadership, "network test: delegate leadership to the specified player", _hs_type_long_integer);
HS_FUNCTION_STUB_1(_hs_type_void, net_map_name, network_test_set_map_name, "network test: sets the name of the scenario to play", _hs_type_string);
HS_FUNCTION_STUB_1(_hs_type_void, net_campaign_difficulty, network_test_set_campaign_difficulty, "network test: sets the difficulty of the campaign game to play", _hs_type_short_integer);
HS_FUNCTION_STUB_1(_hs_type_void, net_player_color, network_test_set_player_color, "network test: temporarily sets the color for all local players", _hs_type_long_integer);
HS_FUNCTION_STUB_0(_hs_type_void, net_reset_objects, network_test_reset_objects, "network test: resets all objects on the map");
HS_FUNCTION_STUB_0(_hs_type_void, net_fatal_error, simulation_fatal_error, "creates a fatal simulation error");
HS_FUNCTION_STUB_0(_hs_type_void, net_matchmaking_hopper_list, network_test_hopper_list, "network test: lists all available hoppers");
HS_FUNCTION_STUB_1(_hs_type_void, net_matchmaking_hopper_print, network_test_hopper_print, "network test: prints out the maps, games and frequencies for a hopper", _hs_type_long_integer);
HS_FUNCTION_STUB_2(_hs_type_void, net_matchmaking_hopper_set_game, network_test_hopper_set_game, "network test: retrieves a specific game within a hopper and sets it into an arranged game", _hs_type_long_integer, _hs_type_long_integer);
#else
HS_FUNCTION_0(_hs_type_void, net_test_ping, network_test_ping, "network test: sends a ping");
HS_FUNCTION_0(_hs_type_void, net_test_channel_loopback, network_test_channels_loopback, "network test: creates loopback channels");
HS_FUNCTION_0(_hs_type_void, net_test_channel_delete, network_test_channels_delete, "network test: deletes all channels");
HS_FUNCTION_0(_hs_type_void, net_test_leave_squad, network_test_leave_squad, "network test: leave current squad");
HS_FUNCTION_1(_hs_type_void, net_test_delegate_host, network_test_host_handoff, "network test: delegate hosting to the specified player", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, net_test_delegate_leader, network_test_delegate_leadership, "network test: delegate leadership to the specified player", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, net_test_map_name, network_test_set_map_name, "network test: sets the name of the scenario to play", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, net_test_campaign_difficulty, network_test_set_campaign_difficulty, "network test: sets the difficulty of the campaign game to play", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, net_test_player_color, network_test_set_player_color, "network test: temporarily sets the color for all local players", _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, net_test_reset_objects, network_test_reset_objects, "network test: resets all objects on the map");
HS_FUNCTION_0(_hs_type_void, net_test_fatal_error, simulation_fatal_error, "creates a fatal simulation error");
HS_FUNCTION_0(_hs_type_void, net_test_matchmaking_hopper_list, network_test_hopper_list, "network test: lists all available hoppers");
HS_FUNCTION_1(_hs_type_void, net_test_matchmaking_hopper_print, network_test_hopper_print, "network test: prints out the maps, games and frequencies for a hopper", _hs_type_long_integer);
HS_FUNCTION_2(_hs_type_void, net_test_matchmaking_hopper_set_game, network_test_hopper_set_game, "network test: retrieves a specific game within a hopper and sets it into an arranged game", _hs_type_long_integer, _hs_type_long_integer);
#endif
HS_FUNCTION_GAME_1(_hs_type_void, net_set_machine_name, network_set_machine_name_ascii, "sets the nickname of your xbox", _hs_type_string);
HS_FUNCTION_GAME_2(_hs_type_void, net_event_display_category, network_event_set_display_level_by_name, "sets the display level for a named category of network events", _hs_type_string, _hs_type_enum_network_event);
HS_FUNCTION_GAME_2(_hs_type_void, net_event_log_category, network_event_set_log_level_by_name, "sets the log level for a named category of network events", _hs_type_string, _hs_type_enum_network_event);
HS_FUNCTION_GAME_1(_hs_type_void, net_event_list_categories, network_event_dump_categories, "lists all categories that exist under a particular category string", _hs_type_string);
HS_FUNCTION_GAME_0(_hs_type_void, online_task_list, online_task_display_active_tasks, "lists all active online tasks");
HS_FUNCTION_GAME_1(_hs_type_void, play_bink_movie, play_bink_movie, "um...", _hs_type_string);
HS_FUNCTION_GAME_0(_hs_type_void, play_credits, play_credits_movie, "ur...");
HS_FUNCTION_GAME_0(_hs_type_boolean, bink_done, bink_playback_done, "returns true if the movie is done playing");
HS_FUNCTION_1(_hs_type_void, set_global_doppler_factor, platform_sound_set_global_doppler_factor, "new doppler factor: <real>", _hs_type_real);
HS_FUNCTION_2(_hs_type_void, set_global_mixbin_headroom, platform_sound_set_global_mixbin_headroom, "blah", _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_DEBUG_2(_hs_type_void, debug_sound_environment_source_parameter, platform_sound_set_sound_environment_source_parameter, "blah", _hs_type_long_integer, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, data_mine_set_mission_segment, data_mine_set_mission_segment, "sets the mission segment for single player data mine events", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, data_mine_display_mission_segment, data_mine_display_mission_segment, "display the current mission segment", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, data_mine_insert, data_mine_insert_generic_text_position, "insert text and camera position in the data mine", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, data_mine_upload, data_mine_upload_to_debug_server, "upload all data mining data files to debug server");
HS_FUNCTION_1(_hs_type_void, data_mine_playback, data_mine_playback, "loads and displays data mine data from a file", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, data_mine_playback_last, data_mine_playback_last, "loads and displays last data mine data");
HS_FUNCTION_0(_hs_type_void, data_mine_playback_exit, data_mine_playback_exit, "exit data visualization");
HS_FUNCTION_1(_hs_type_void, data_mine_enable, data_mine_enable, "enable/disable data mining", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, data_mine_track_event, data_mine_track_event, "enable mining of an event", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, data_mine_display_event, data_mine_display_event, "enable displaying of an event", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, data_mine_show_all_events, data_mine_list_events, "show all data mine events");
HS_FUNCTION_0(_hs_type_void, data_mine_show_tracked_events, data_mine_show_tracked_events, "show what events are being tracked by the data mine");
HS_FUNCTION_0(_hs_type_void, data_mine_show_displayed_events, data_mine_show_displayed_events, "show what events are being displayed by the data mine");
HS_FUNCTION_0(_hs_type_void, data_mine_display_session_data, data_mine_display_session_data, "show data mine session, game, and network ids");
HS_FUNCTION_1(_hs_type_void, data_mine_display_disk_writes, data_mine_display_disk_writes, "enable/disable console message on disk writes", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, data_mine_debug_menu_setting, data_mine_set_user_experience_setting_and_close_debug_menu, "close debug menu and set user experience setting to string", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, data_mine_open_debug_menu, data_mine_open_debug_menu, "open debug menu");
HS_FUNCTION_2(_hs_type_void, error_enable, error_enable_display_by_string, "enables/disables display for a class of errors", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, render_layer_enable, render_layer_enable, "enable/disables a render_layer", _hs_type_string, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, render_layer_enable_all, render_layer_enable_all, "enable/disables all render_layers", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, rasterizer_overdraw_z, rasterizer_profile_overdraw_z, "toggles overdraw with z compare on");
HS_FUNCTION_0(_hs_type_void, rasterizer_overdraw, rasterizer_profile_overdraw, "toggles overdraw with z compare off");
HS_FUNCTION_0(_hs_type_void, rasterizer_layers_overdraw_z, rasterizer_profile_layers_overdraw_z, "toggles layer overdraw with z compare on");
HS_FUNCTION_0(_hs_type_void, rasterizer_layers_overdraw, rasterizer_profile_layers_overdraw, "toggles layer overdraw with z compare off");
HS_FUNCTION_5(_hs_type_void, test_memory_allocators, test_memory_allocators, "performs tests on different memory allocators", _hs_type_long_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_long_integer);
HS_FUNCTION_6(_hs_type_void, test_memory_allocators, test_memory_allocators_dump_to_file, "performs tests on different memory allocators and saves the results", _hs_type_long_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_long_integer, _hs_type_string);
HS_FUNCTION_TAG_0(_hs_type_void, display_video_standard, test_display_video_standard, "displays the video standard the game is in");
HS_FUNCTION_GAME_1(_hs_type_void, test_xcr_monkey_enable, test_xcr_monkey_enable, "enable/disable controller monkeys for all in game players", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, test_web_map_snapshot, test_web_map_snapshot, "takes two special screenshots and saves them, along with the camera information, as <name>.tif, <name>_secondary.tif and <name>_camera.txt", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, test_telnet_status_enable, test_telnet_status_enable, "enable/disable status events being sent to the telnet console", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, test_telnet_status_interval, test_telnet_status_interval, "sets the interval that status events are sent to the telnet console.", _hs_type_long_integer);
HS_FUNCTION_GAME_1(_hs_type_void, webstats_disable, network_webstats_disable, "disables webstats", _hs_type_boolean);
#ifdef TAG_BUILD
HS_FUNCTION_STUB_1(_hs_type_void, webstats_submit, network_webstats_test_submit, "submits a string to webstats upload", _hs_type_string);
#else
HS_FUNCTION_1(_hs_type_void, webstats_test_submit, network_webstats_test_submit, "submits a string to webstats upload", _hs_type_string);

void network_webstats_test_submit(char const *player_name)
{
	s_game_results game_results;

	csmemset(&game_results, 0, sizeof(game_results));
	game_results.players[0].exists = true;
	for (long character_index = 0; character_index < strlen(player_name) + 1; character_index++)
	{
		game_results.players[0].configuration.name[character_index] = player_name[character_index];
	}
	game_results.statistics.player[0].statistics[0].value = 13;
	game_results.statistics.player[0].medals[0].value = 14;
	game_results.statistics.player[0].damage[0].valid = true;
	game_results.statistics.player[0].damage[0].statistics[0].value = 15;
	game_results.statistics.player_vs_player[0][0].statistics[0].value = 16;
	game_results.statistics.team[0].statistics[0].value = 17;
	game_results.statistics.team[k_maximum_teams - 1].statistics[k_game_results_statistic_count - 1].value = 18;
	network_webstats_submit_game_results(&game_results);
}
#endif

HS_FUNCTION_GAME_1(_hs_type_void, netdebug_prefer_internet, netdebug_prefer_internet, "hints to the netdebug code that that we're on the internet", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, script_temporary_disable_lightmap_shadows, rasterizer_disable_lightmap_shadows, "disable lightmap shadows", _hs_type_boolean);

void rasterizer_disable_lightmap_shadows(bool disable)
{
	stencilshadow_control.lightmap_shadow_extrusion = disable ? 0.0f : 1.0f;
}

HS_FUNCTION_2(_hs_type_void, flag_new, editor_scripted_flag_new_at_camera, "<name> <description>", _hs_type_string, _hs_type_string);
HS_FUNCTION_2(_hs_type_void, flag_new_at_look, editor_scripted_flag_new_at_look_at_point, "<name> <description>", _hs_type_string, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, flags_clear, editor_flags_clear, "erases all comment flags when not in editor (sapien)");
HS_FUNCTION_0(_hs_type_void, flags_save, editor_flags_dump_default, "dump comment flags to vrml file");
HS_FUNCTION_1(_hs_type_void, flags_save_filtered, editor_flags_dump, "<substring filter>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, flags_save_named, editor_flags_dump_named, "<file name>", _hs_type_string);
HS_FUNCTION_2(_hs_type_void, flags_save_named_filtered, editor_flags_dump_named_filtered, "<filter string> <file name>", _hs_type_string, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, flags_default_name, editor_set_default_flag_name, "<default comment flag name>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, flags_default_comment, editor_set_default_flag_description, "<default comment flag description>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, flags_set_filter, editor_set_flag_filter_string, "<flag name filter>", _hs_type_string);
HS_FUNCTION_0(_hs_type_void, flags_export, editor_flags_export_default, "dump comment flags to a .txt file");
HS_FUNCTION_1(_hs_type_void, flags_export_filtered, editor_flags_export, "<substring filter>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, flags_export_named, editor_flags_export_named, "<file name>", _hs_type_string);
HS_FUNCTION_2(_hs_type_void, flags_export_named_filtered, editor_flags_export_named_filtered, "<filter string> <file name>", _hs_type_string, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, bug_now, create_and_upload_bug_files, "uploads files for bug <name>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, bug_now_lite, create_and_upload_bug_files_no_minidump, "uploads files (w/ no minidump) for bug <name>", _hs_type_string);
HS_FUNCTION_1(_hs_type_void, bug_now_auto, create_and_upload_bug_files_auto_name, "uploads bug files, auto named <include_minidump>", _hs_type_boolean);
HS_FUNCTION_2(_hs_type_object_list, object_list_children, object_list_children_by_definition, "returns list of child objects by definition.", _hs_type_object, _hs_type_object_definition);
HS_FUNCTION_GAME_2(_hs_type_void, voice_set_outgoing_channel_count, voice_set_outgoing_channel_count, "sets the outgoing channel count <in-game> <out-of-game>", _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_GAME_1(_hs_type_void, voice_set_voice_repeater_peer_index, voice_set_voice_repeater_peer_index, "sets the repeater peer index", _hs_type_long_integer);
HS_FUNCTION_GAME_2(_hs_type_void, net_leaderboard_clear, network_test_leaderboard_clear, "<hopper> <user index> clears the stats for the given hopper and user", _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_GAME_4(_hs_type_void, net_leaderboard_set, network_test_leaderboard_set, "<hopper index> <user index> <stat index> <value> sets the stat for the given leaderboard and user", _hs_type_long_integer, _hs_type_long_integer, _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_TAG_0(_hs_type_void, dump_loaded_tags, dump_loaded_tags, "dump a list of open tags to <map_name>_tags.txt");
HS_FUNCTION_3(_hs_type_long_integer, interpolator_start, hs_interpolator_start, "<name> <final value> <time>", _hs_type_string_id, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_long_integer, interpolator_start_smooth, hs_interpolator_start_smooth, "<name> <final value> <time>", _hs_type_string_id, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_long_integer, interpolator_stop, hs_interpolator_stop, "<name>", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_long_integer, interpolator_restart, hs_interpolator_restart, "<name>", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_boolean, interpolator_is_active, hs_interpolator_is_active, "<name>", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_boolean, interpolator_is_finished, hs_interpolator_is_finished, "<name>", _hs_type_string_id);
HS_FUNCTION_2(_hs_type_long_integer, interpolator_set_current_value, hs_interpolator_set_current_value, "<name> <current value>", _hs_type_string_id, _hs_type_real);
HS_FUNCTION_2(_hs_type_real, interpolator_get_current_value, hs_interpolator_get_current_value, "<name> <use function ON/OFF>", _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_real, interpolator_get_start_value, hs_interpolator_get_start_value, "<name> <use function ON/OFF>", _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_real, interpolator_get_final_value, hs_interpolator_get_final_value, "<name> <use function ON/OFF>", _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_real, interpolator_get_current_phase, hs_interpolator_get_current_phase, "<name>", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_real, interpolator_get_current_time_fraction, hs_interpolator_get_current_time_fraction, "<name>", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_real, interpolator_get_start_time, hs_interpolator_get_start_time, "<name>", _hs_type_string_id);
HS_FUNCTION_1(_hs_type_real, interpolator_get_final_time, hs_interpolator_get_final_time, "<name>", _hs_type_string_id);
HS_FUNCTION_3(_hs_type_real, interpolator_evaluate_at, hs_interpolator_evaluate_at, "<name> <value in> <use function ON/OFF>", _hs_type_string_id, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_real, interpolator_evaluate_at_time_fraction, hs_interpolator_evaluate_at_time_fraction, "<name> <time fraction in> <use function ON/OFF>", _hs_type_string_id, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_real, interpolator_evaluate_at_time, hs_interpolator_evaluate_at_time, "<name> <time in> <use function ON/OFF>", _hs_type_string_id, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_real, interpolator_evaluate_at_time_delta, hs_interpolator_evaluate_at_time_delta, "<name> <time delta> <use function ON/OFF>", _hs_type_string_id, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, interpolator_stop_all, hs_interpolator_stop_all, "");
HS_FUNCTION_0(_hs_type_void, interpolator_restart_all, hs_interpolator_restart_all, "");
HS_FUNCTION_0(_hs_type_void, interpolator_flip, hs_interpolator_flip_last_interpolator, "");

HS_FUNCTION_1(_hs_type_void, weather_start, hs_weather_start, "<time>", _hs_type_real);

void hs_weather_start(real transition_time)
{
	c_weather_scripting::weather_start(transition_time);
}

HS_FUNCTION_1(_hs_type_void, weather_stop, hs_weather_stop, "<time>", _hs_type_real);

void hs_weather_stop(real transition_time)
{
	c_weather_scripting::weather_stop(transition_time);
}

HS_FUNCTION_2(_hs_type_void, weather_change_intensity, hs_weather_set_intensity, "<time> <intensity>", _hs_type_real, _hs_type_real);

void hs_weather_set_intensity(real transition_time, real intensity)
{
	c_weather_scripting::weather_set_target_intensity(transition_time, intensity);
}

HS_FUNCTION_0(_hs_type_void, animation_cache_stats_reset, animation_cache_stats_reset, "");
HS_FUNCTION_3(_hs_type_void, cinematic_clone_players_weapon, cinematic_create_and_attach_players_weapon, "clone the first player's most reasonable weapon and attach it to the specified object's marker", _hs_type_object, _hs_type_string_id, _hs_type_string_id);
HS_FUNCTION_4(_hs_type_void, cinematic_move_attached_objects, cinematic_move_attached_objects, "move the object's children attached to the first marker to the second marker", _hs_type_object, _hs_type_string_id, _hs_type_string_id, _hs_type_string_id);
HS_FUNCTION_1(_hs_type_void, vehicle_enable_ghost_effects, vehicle_enable_ghost_effects, "", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ice_cream_flavor_stock, ice_cream_flavor_stock, "", _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_boolean, ice_cream_flavor_available, ice_cream_flavor_available, "", _hs_type_long_integer);
HS_FUNCTION_6(_hs_type_void, set_global_sound_environment, scripting_game_sound_set_global_environment, "this is your brain on drugs", _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_long_integer, _hs_type_real);
HS_FUNCTION_STUB_0(_hs_type_void, reset_dsp_image, platform_sound_reset_dsp_image, "if we ever need to use this someone is getting fired");
HS_FUNCTION_0(_hs_type_void, game_save_cinematic_skip, game_save_cinematic_skip, "don't use this, except in one place.");
HS_FUNCTION_0(_hs_type_void, cinematic_outro_start, cinematic_outro_start, "flag this cutscene as an outro cutscene");
HS_FUNCTION_1(_hs_type_void, cinematic_enable_ambience_details, scripting_game_sound_enable_ambience_details, "enable/disable ambience details in cinematics", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, set_rasterizer_gamma, rasterizer_cinematics_set_gamma_power, "power", _hs_type_real);
HS_FUNCTION_2(_hs_type_void, predict_model_section, hs_predict_model_section, "predict a geometry block.", _hs_type_render_model_definition, _hs_type_long_integer);
HS_FUNCTION_3(_hs_type_void, predict_structure_section, hs_predict_structure_section, "predict a geometry block.", _hs_type_structure_bsp, _hs_type_long_integer, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, predict_lightmap_bucket, hs_predict_lightmap_bucket, "predict a geometry block.", _hs_type_structure_bsp, _hs_type_long_integer);
HS_FUNCTION_2(_hs_type_void, predict_bitmap, hs_predict_bitmap, "predict a bitmap.", _hs_type_bitmap, _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_long_integer, get_prediction_offset, hs_get_prediction_ticks_ahead, "how many frames to predict ahead.");
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override, rasterizer_bloom_override_enabled, "enable", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_reset, rasterizer_bloom_override_reset, "reset", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_blur_amount, rasterizer_bloom_override_blur_amount, "blur mount", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_threshold, rasterizer_bloom_override_threshold, "threshold", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_brightness, rasterizer_bloom_override_brightness, "brightness", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_box_factor, rasterizer_bloom_override_box_factor, "box factor", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_max_factor, rasterizer_bloom_override_max_factor, "max factor", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_silver_bullet, rasterizer_bloom_override_silver_bullet, "silver bullet", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_only, rasterizer_bloom_override_only, "only", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_high_res, rasterizer_bloom_override_high_res, "high res", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_brightness_alpha, rasterizer_bloom_override_brightness_alpha, "brightness alpha", _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_max_factor_alpha, rasterizer_bloom_override_max_factor_alpha, "max factor alpha", _hs_type_real);
HS_FUNCTION_0(_hs_type_void, cache_block_for_one_frame, observer_block_for_one_frame, "call this to force texture and geometry cache to block until satiated");
HS_FUNCTION_0(_hs_type_void, sound_suppress_ambience_update_on_revert, scripting_game_sound_suppress_ambience_update_on_revert, "call this when transitioning between two cinematics so ambience won't fade in between the skips");
#ifdef TAG_BUILD
HS_FUNCTION_STUB_1(_hs_type_void, ui_error_ok, user_interface_test_error_ok, "test error code display w/ ok dialog", _hs_type_short_integer);
HS_FUNCTION_STUB_1(_hs_type_void, ui_error_ok_cancel, user_interface_test_error_ok_cancel, "test error code display w/ ok-cancel dialog", _hs_type_short_integer);
HS_FUNCTION_STUB_1(_hs_type_void, ui_confirmation, user_interface_test_confirmation, "test confirmation dialog display", _hs_type_short_integer);
#else
HS_FUNCTION_1(_hs_type_void, ui_test_error_ok, user_interface_test_error_ok, "test error code display w/ ok dialog", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, ui_test_error_ok_cancel, user_interface_test_error_ok_cancel, "test error code display w/ ok-cancel dialog", _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, ui_test_confirmation, user_interface_test_confirmation, "test confirmation dialog display", _hs_type_short_integer);
#endif
HS_FUNCTION_0(_hs_type_void, cinematic_lightmap_shadow_disable, hs_disable_cinematic_lightmap_shadow, "turn off lightmap shadow in cinematics");
HS_FUNCTION_0(_hs_type_void, cinematic_lightmap_shadow_enable, hs_enable_cinematic_lightmap_shadow, "turn on lightmap shadow in cinematics");
HS_FUNCTION_2(_hs_type_void, predict_animation, precache_animation_by_name, "begin loading an animation for the graph provided", _hs_type_animation_graph, _hs_type_string_id);
#ifdef TAG_BUILD
HS_FUNCTION_STUB_0(_hs_type_void, clan_data_cache_flush, clan_data_cache_flush, "flush clan data cache and stuff");
#endif
HS_FUNCTION_GAME_3(_hs_type_void, online_message_send, online_message_send_test, "send a message from <controller_from> to <controller_to>", _hs_type_long_integer, _hs_type_long_integer, _hs_type_string);
HS_FUNCTION_GAME_0(_hs_type_void, test_web_event_local_cheater, test_web_event_local_cheater, "claims that the local box is a cheater");
HS_FUNCTION_GAME_1(_hs_type_void, test_web_event_remote_cheater, test_web_event_remote_cheater, "<gamertag> claims that a remote player is a cheater", _hs_type_string);
HS_FUNCTION_GAME_0(_hs_type_void, test_cheating_detect, test_cheating_detect, "tells our servers that the local box is cheating");
HS_FUNCTION_GAME_2(_hs_type_void, test_network_storage_simulate, test_network_storage_simulate, "<hopper/ban/motd/network> <none/download/fail>", _hs_type_string, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, scenario_dump_scenario_signature_enable, scenario_dump_scenario_signature_enable, "enable signature dumps");
HS_FUNCTION_0(_hs_type_void, scenario_force_signature_failure_enable, scenario_force_signature_failure_enable, "enable forcing signature failure");
HS_FUNCTION_0(_hs_type_void, scenario_force_name_failure_enable, scenario_force_name_failure_enable, "enable forcing name failure");
HS_FUNCTION_0(_hs_type_void, scenario_ignore_failures_enable, scenario_ignore_failures_enable, "enable ignoring failure");
HS_FUNCTION_0(_hs_type_void, scenario_dump_scenario_signature_disable, scenario_dump_scenario_signature_disable, "disable signature dumps");
HS_FUNCTION_0(_hs_type_void, scenario_force_signature_failure_disable, scenario_force_signature_failure_disable, "disable forcing signature failure");
HS_FUNCTION_0(_hs_type_void, scenario_force_name_failure_disable, scenario_force_name_failure_disable, "disable forcing name failure");
HS_FUNCTION_0(_hs_type_void, scenario_ignore_failures_disable, scenario_ignore_failures_disable, "disable ignoring failures");
#ifndef TAG_BUILD
HS_FUNCTION_0(_hs_type_void, hopper_verify_force_failures_enable, hopper_verify_force_failures_enable, "enable forcing hopper failure");
HS_FUNCTION_0(_hs_type_void, hopper_verify_ignore_failures_enable, hopper_verify_ignore_failures_enable, "enable ignoring hopper failure");
HS_FUNCTION_0(_hs_type_void, hopper_verify_force_failures_disable, hopper_verify_force_failures_disable, "disable forcing hopper failure");
HS_FUNCTION_0(_hs_type_void, hopper_verify_ignore_failures_disable, hopper_verify_ignore_failures_disable, "disable ignoring hopper failure");
#endif
HS_FUNCTION_0(_hs_type_void, loading_screen_fade_to_white, loading_screen_fade_to_white, "sets the next loading screen to just fade to white");
HS_FUNCTION_1(_hs_type_void, rasterizer_debug_frame_usage, rasterizer_debug_frame_usage, "spew texture usage data per frame", _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_debug_crap_pixel_shader, rasterizer_debug_crap_pixel_shader, "spew texture usage data per frame", _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, enable_render_light_suppressor, enable_render_light_suppressor, "enables the code that constrains the max # active lights");
HS_FUNCTION_0(_hs_type_void, disable_render_light_suppressor, disable_render_light_suppressor, "disables the code that constrains the max # active lights");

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
	&hs_not_definition,
	&hs_pin_definition,
	&hs_print_definition,
	&hs_players_definition,
	&scenario_kill_trigger_volume_enable_definition,
	&scenario_kill_trigger_volume_disable_definition,
	&hs_teleport_players_not_in_trigger_volume_definition,
	&scenario_trigger_volume_test_object_definition,
	&hs_trigger_volume_test_objects_any_definition,
	&hs_trigger_volume_test_objects_all_definition,
	&scenario_trigger_volume_return_objects_definition,
	&scenario_trigger_volume_return_objects_by_type_definition,
	&hs_object_list_get_element_definition,
	&object_list_count_definition,
	&object_list_count_not_dead_definition,
	&hs_effect_new_definition,
	&hs_effect_new_from_object_marker_definition,
	&hs_damage_new_definition,
	&hs_damage_object_definition,
	&hs_damage_object_list_definition,
	&hs_damage_players_definition,
	&hs_object_create_definition,
	&hs_object_create_clone_definition,
	&hs_object_create_anew_definition,
	&hs_object_create_containing_definition,
	&hs_object_create_clone_containing_definition,
	&hs_object_create_anew_containing_definition,
	&hs_object_destroy_definition,
	&hs_object_destroy_containing_definition,
	&hs_object_destroy_all_definition,
	&hs_object_destroy_all_type_mask_definition,
	&hs_objects_delete_by_definition_definition,
	&hs_object_hide_definition,
	&hs_object_set_shadowless_definition,
	&scripted_object_function_set_definition,
	&object_scripting_set_function_variable_definition,
	&object_scripting_clear_function_variable_definition,
	&object_scripting_clear_all_function_variables_definition,
	&object_scripting_dynamic_simulation_disable_definition,
	&object_scripting_set_phantom_power_definition,
	&object_scripting_wake_physics_definition,
	&object_set_ranged_attack_inhibited_definition,
	&object_set_melee_attack_inhibited_definition,
	&objects_dump_memory_definition,
	&object_scripting_get_health_definition,
	&object_scripting_get_shield_definition,
	&object_scripting_set_shield_effect_definition,
	&object_scripting_set_physics_definition,
	&object_scripting_get_parent_definition,
	&objects_scripting_attach_definition,
	&object_at_marker_definition,
	&objects_scripting_detach_definition,
	&objects_scripting_set_scale_definition,
	&object_scripting_set_velocity_definition,
	&object_scripting_set_velocity2_definition,
	&object_scripting_set_deleted_when_deactivated_definition,
	&object_scripting_copy_player_appearance_definition,
	&object_model_target_destroyed_definition,
	&object_model_targets_destroyed_definition,
	&object_damage_damage_section_definition,
	&object_scripting_cannot_die_definition,
	&object_scripting_vitality_pinned_definition,
	&garbage_collect_now_definition,
	&garbage_collect_unsafe_definition,
	&game_engine_garbage_collect_definition,
	&object_cannot_take_damage_definition,
	&object_can_take_damage_definition,
	&object_cinematic_lod_definition,
	&object_cinematic_collision_definition,
	&object_cinematic_visibility_definition,
	&object_uses_cinematic_lighting_definition,
	&cinematic_lighting_set_primary_light_definition,
	&cinematic_lighting_set_secondary_light_definition,
	&cinematic_lighting_set_ambient_light_definition,
	&hs_objects_predict_old_definition,
	&hs_objects_predict_high_definition,
	&hs_objects_predict_low_definition,
	&hs_object_definition_predict_all_definition,
	&hs_object_definition_predict_low_definition,
	&hs_object_definition_predict_old_definition,
	&hs_object_teleport_definition,
	&hs_object_set_facing_definition,
	&hs_object_set_shield_definition,
	&hs_object_set_shield_stun_definition,
	&hs_object_set_shield_stun_infinite_definition,
	&hs_object_set_permutation_definition,
	&hs_object_set_region_state_definition,
	&hs_objects_can_see_object_definition,
	&hs_objects_can_see_flag_definition,
	&hs_objects_distance_to_object_definition,
	&hs_objects_distance_to_flag_definition,
	&hs_map_info_definition,
	&hs_position_predict_definition,
	&hs_shader_predict_definition,
	&hs_bitmap_predict_definition,
	&hs_recompile_definition,
	&hs_doc_definition,
	&hs_help_definition,
	&game_engine_get_game_object_list_definition,
	&hs_random_range_definition,
	&hs_real_random_range_definition,
	&physics_constants_reset_definition,
	&physics_constants_set_gravity_halo_relative_definition,
	&global_physics_velocity_frame_set_definition,
	&disable_character_ground_adhesion_forces_definition,
	&havok_debug_start_definition,
	&havok_dump_world_definition,
	&havok_dump_world_close_movie_definition,
	&havok_profile_start_definition,
	&havok_profile_end_definition,
	&havok_reset_allocated_state_definition,
	&breakable_surfaces_enable_definition,
	&breakable_surfaces_reset_definition,
	&recorded_animation_play_definition,
	&recorded_animation_play_and_delete_definition,
	&recorded_animation_play_and_hover_definition,
	&recorded_animation_kill_definition,
	&recorded_animation_get_time_left_for_scripting_definition,
	&lights_enable_definition,
	&render_texture_camera_set_object_marker_definition,
	&render_texture_camera_off_definition,
	&render_light_set_cinematic_shadow_definition,
	&scenario_fog_report_definition,
	&scenario_fog_report_summary_definition,
	&scenario_fog_report_verbose_definition,
	&scenario_fog_mode_control_definition,
	&scenario_fog_override_off_definition,
	&scenario_fog_override_mode_definition,
	&scenario_fog_override_mode_off_definition,
	&scenario_fog_override_atmospheric_fog_definition,
	&scenario_fog_override_atmospheric_fog_off_definition,
	&scenario_fog_override_secondary_fog_definition,
	&scenario_fog_override_secondary_fog_off_definition,
	&scenario_fog_override_sky_fog_definition,
	&scenario_fog_override_sky_fog_off_definition,
	&scenario_fog_override_planar_fog_definition,
	&scenario_fog_override_planar_fog_off_definition,
	&scenario_fog_override_planar_fog_plane_definition,
	&scenario_fog_override_planar_fog_plane_off_definition,
	&scenario_fog_override_planar_max_atmospheric_depth_definition,
	&scenario_fog_override_planar_max_atmospheric_depth_off_definition,
	&scenario_fog_override_planar_eye_density_definition,
	&scenario_fog_override_planar_eye_density_off_definition,
	&scenario_fog_override_atmospheric_secondary_blend_definition,
	&scenario_fog_override_atmospheric_secondary_blend_off_definition,
	&scenario_fog_override_atmospheric_planar_blend_definition,
	&scenario_fog_override_atmospheric_planar_blend_off_definition,
	&render_debug_structure_cluster_visibility_definition,
	&render_debug_structure_cluster_fog_definition,
	&render_debug_structure_fog_plane_definition,
	&render_debug_structure_fog_plane_infinite_extent_definition,
	&render_debug_structure_fog_zone_definition,
	&render_debug_structure_fog_zone_floodfill_definition,
	&render_debug_structure_all_fog_planes_definition,
	&render_debug_structure_all_cluster_errors_definition,
	&render_debug_structure_line_opacity_definition,
	&render_debug_structure_text_opacity_definition,
	&render_debug_structure_opacity_definition,
	&render_debug_structure_non_occluded_fog_planes_definition,
	&scenery_animation_start_definition,
	&scenery_animation_start_loop_definition,
	&scenery_animation_start_relative_definition,
	&scenery_animation_start_relative_loop_definition,
	&scenery_animation_start_at_frame_definition,
	&scenery_animation_start_idle_definition,
	&scenery_animation_get_ticks_remaining_for_scripting_definition,
	&render_effects_definition,
	&unit_scripting_can_blink_definition,
	&unit_scripting_set_active_camo_definition,
	&unit_scripting_open_definition,
	&unit_scripting_close_definition,
	&unit_kill_definition,
	&unit_kill_silent_definition,
	&unit_scripting_is_emitting_definition,
	&unit_get_custom_animation_scripting_ticks_remaining_definition,
	&unit_scripting_stop_custom_animation_definition,
	&unit_start_user_animation_definition,
	&unit_start_user_animation_loop_definition,
	&unit_start_user_animation_relative_definition,
	&unit_start_user_animation_relative_loop_definition,
	&unit_scripting_start_user_animation_list_definition,
	&unit_custom_animation_at_frame_definition,
	&unit_is_playing_custom_animation_definition,
	&object_set_custom_animations_hold_on_last_frame_definition,
	&object_set_custom_animations_prevent_lipsync_head_movement_definition,
	&unit_scripting_actively_controlled_definition,
	&unit_get_team_index_definition,
	&unit_scripting_aim_without_turning_definition,
	&unit_scripting_set_enterable_by_player_definition,
	&unit_scripting_get_enterable_by_player_definition,
	&unit_scripting_set_only_takes_damage_from_players_team_bit_definition,
	&unit_scripting_enter_vehicle_definition,
	&unit_scripting_board_vehicle_definition,
	&unit_scripting_set_emotion_definition,
	&unit_scripting_set_emotion_animation_definition,
	&unit_scripting_set_emotional_state_definition,
	&unit_enable_eye_tracking_definition,
	&unit_scripting_in_vehicle_definition,
	&unit_scripting_vehicle_test_seat_list_definition,
	&unit_scripting_vehicle_test_seat_definition,
	&unit_set_prefer_tight_camera_track_definition,
	&unit_scripting_exit_vehicle_definition,
	&unit_scripting_exit_vehicle2_definition,
	&unit_scripting_set_maximum_vitality_definition,
	&units_scripting_set_maximum_vitality_definition,
	&unit_scripting_set_current_vitality_definition,
	&units_scripting_set_current_vitality_definition,
	&vehicle_scripting_load_magic_definition,
	&vehicle_scripting_unload_definition,
	&unit_scripting_set_animation_mode_definition,
	&unit_scripting_magic_melee_attack_definition,
	&unit_scripting_unit_riders_definition,
	&unit_scripting_unit_driver_definition,
	&unit_scripting_unit_gunner_definition,
	&unit_scripting_get_health_definition,
	&unit_scripting_get_shield_definition,
	&unit_scripting_get_grenade_count_definition,
	&unit_scripting_has_weapon_definition,
	&unit_scripting_has_weapon_readied_definition,
	&unit_scripting_lower_weapon_definition,
	&unit_scripting_raise_weapon_definition,
	&unit_animation_set_forced_seat_definition,
	&unit_scripting_doesnt_drop_items_definition,
	&unit_scripting_impervious_definition,
	&unit_scripting_suspended_definition,
	&unit_add_starting_profile_equipment_definition,
	&weapon_hold_trigger_hs_definition,
	&objects_enable_warthog_chaingun_light_definition,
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
	&device_closes_automatically_set_definition,
	&device_group_change_only_once_more_set_definition,
	&device_set_position_track_definition,
	&device_set_overlay_track_definition,
	&device_animate_position_definition,
	&device_animate_overlay_definition,
	&cheat_all_powerups_definition,
	&cheat_all_weapons_definition,
	&cheat_all_vehicles_definition,
	&cheat_teleport_to_camera_definition,
	&cheat_active_camouflage_definition,
	&cheat_active_camouflage_by_user_definition,
	&cheats_load_definition,
	&cheat_drop_tag_name_definition,
	&ai_globals_set_ai_active_definition,
	&ai_globals_get_ai_active_definition,
	&ai_globals_grenades_enabled_definition,
	&ai_globals_dialogue_enable_definition,
	&ai_dialogue_log_reset_definition,
	&ai_dialogue_log_dump_definition,
	&ai_scripting_get_object_definition,
	&ai_scripting_get_unit_definition,
	&ai_scripting_attach_unit_definition,
	&ai_scripting_attach_units_definition,
	&ai_scripting_detach_unit_definition,
	&ai_scripting_detach_units_definition,
	&ai_scripting_place_definition,
	&ai_scripting_place2_definition,
	&ai_scripting_place_in_vehicle_definition,
	&ai_scripting_cannot_die_definition,
	&ai_scripting_vitality_pinned_definition,
	&ai_scripting_overcomes_oversteer_definition,
	&ai_scripting_kill_definition,
	&ai_scripting_kill_silent_definition,
	&ai_scripting_erase_definition,
	&ai_scripting_erase_all_definition,
	&ai_scripting_disposable_definition,
	&ai_scripting_select_squad_definition,
	&ai_scripting_deselect_definition,
	&ai_scripting_set_deaf_definition,
	&ai_scripting_set_blind_definition,
	&ai_magically_see_definition,
	&ai_magically_see_object_definition,
	&ai_scripting_set_active_camo_definition,
	&ai_scripting_suppress_combat_definition,
	&ai_scripting_migrate_definition,
	&ai_scripting_allegiance_definition,
	&ai_scripting_allegiance_remove_definition,
	&ai_scripting_braindead_definition,
	&ai_scripting_braindead_by_unit_definition,
	&ai_scripting_ignore_definition,
	&ai_scripting_prefer_target_definition,
	&ai_scripting_teleport_to_starting_location_if_outside_bsp_definition,
	&ai_scripting_renew_definition,
	&ai_scripting_force_active_definition,
	&ai_scripting_force_active_by_unit_definition,
	&ai_scripting_playfight_definition,
	&ai_scripting_reconnect_definition,
	&ai_scripting_berserk_definition,
	&ai_scripting_set_team_definition,
	&ai_scripting_allow_dormant_definition,
	&ai_scripting_is_attacking_definition,
	&ai_fighting_count_definition,
	&ai_scripting_living_count_definition,
	&ai_scripting_living_fraction_definition,
	&ai_scripting_strength_definition,
	&ai_scripting_swarm_count_definition,
	&ai_scripting_nonswarm_count_definition,
	&object_list_from_ai_reference_definition,
	&ai_scripting_allegiance_broken_definition,
	&ai_scripting_set_orders_definition,
	&ai_spawn_count_definition,
	&object_get_ai_definition,
	&ai_scripting_trigger_test_definition,
	&ai_scripting_pathfinding_generate_all_definition,
	&ai_scripting_render_paths_all_definition,
	&ai_vehicle_get_definition,
	&ai_vehicle_get_from_starting_location_definition,
	&ai_vehicle_reserve_seat_definition,
	&ai_vehicle_reserve_definition,
	&ai_vehicle_enter_definition,
	&ai_vehicle_enter2_definition,
	&ai_vehicle_enter_immediate_definition,
	&ai_vehicle_enter_immediate2_definition,
	&ai_enter_squad_vehicles_definition,
	&ai_scripting_exit_vehicle_definition,
	&ai_scripting_exit_vehicle2_definition,
	&ai_vehicle_overturned_definition,
	&ai_vehicle_flip_definition,
	&ai_scripting_combat_status_definition,
	&flock_start_definition,
	&flock_stop_definition,
	&ai_scripting_flock_create_definition,
	&ai_scripting_flock_delete_definition,
	&ai_scripting_verify_tags_definition,
	&ai_scripting_wall_lean_definition,
	&ai_play_line_definition,
	&ai_play_line_at_player_definition,
	&ai_play_line_on_object_definition,
	&ai_scene_start1_definition,
	&ai_scene_start2_definition,
	&ai_scene_start3_definition,
	&ai_attach_cs_definition,
	&ai_queue_cs_definition,
	&ai_stack_cs_definition,
	&ai_attach_joint_cs2_definition,
	&ai_attach_joint_cs3_definition,
	&cs_command_script_running_definition,
	&cs_command_script_queued_definition,
	&cs_number_queued_definition,
	&cs_switch_definition,
	&cs_switch_by_index_definition,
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
	&cs_start_to_definition,
	&cs_go_to_nearest_definition,
	&cs_moving_definition,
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
	&cs_shoot_at_point_definition,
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
	&cs_play_line_definition,
	&cs_die_definition,
	&cs_teleport_definition,
	&cs_animate_definition,
	&cs_movement_mode_definition,
	&cs_crouch_definition,
	&cs_crouch2_definition,
	&cs_set_pathfinding_radius_definition,
	&cs_go_to_vehicle_definition,
	&cs_set_behavior_definition,
	&cs_formation_definition,
	&cs_deploy_turret_definition,
	&cs_approach_definition,
	&cs_start_approach_definition,
	&cs_approach_player_definition,
	&cs_start_approach_player_definition,
	&cs_approach_stop_definition,
	&cs_ignore_obstacles_definition,
	&cs_turn_sharpness_definition,
	&cs_vehicle_speed_instantaneous_definition,
	&cs_boost_definition,
	&cs_abort_on_alert_definition,
	&cs_abort_on_damage_definition,
	&cs_abort_on_combat_status_definition,
	&cs_enable_targeting_definition,
	&cs_enable_looking_definition,
	&cs_enable_moving_definition,
	&cs_enable_dialogue_definition,
	&cs_suppress_dialogue_global_definition,
	&cs_set_style_definition,
	&cs_force_combat_status_definition,
	&cs_enable_pathfinding_failsafe_definition,
	&director_script_camera_definition,
	&scripted_camera_set_absolute_definition,
	&scripted_camera_set_definition,
	&scripted_camera_set_animation_definition,
	&scripted_camera_set_animation_relative_definition,
	&scripted_camera_predict_resources_at_frame_definition,
	&scripted_camera_predict_resources_at_point_definition,
	&scripted_camera_set_first_person_definition,
	&scripted_camera_time_in_hs_ticks_definition,
	&scripted_camera_set_field_of_view_definition,
	&scripted_camera_set_pan_definition,
	&scripted_camera_pan_definition,
	&director_save_camera_definition,
	&director_load_camera_definition,
	&director_save_camera_named_definition,
	&director_load_camera_named_definition,
	&director_debug_camera_definition,
	&game_difficulty_level_get_ignore_easy_definition,
	&game_difficulty_level_get_definition,
	&game_pvs_scripted_set_object_definition,
	&game_pvs_scripted_set_camera_point_definition,
	&game_pvs_scripted_clear_definition,
	&player_control_unzoom_all_definition,
	&player_input_enable_definition,
	&player_input_mostly_inhibit_definition,
	&player_flashlight_on_definition,
	&player_active_camouflage_on_definition,
	&scripted_player_control_set_camera_control_definition,
	&player_control_action_test_reset_definition,
	&player_control_action_test_jump_definition,
	&player_control_action_test_primary_trigger_definition,
	&player_control_action_test_grenade_trigger_definition,
	&player_control_action_test_vision_trigger_definition,
	&player_control_action_test_zoom_definition,
	&player_control_action_test_rotate_weapons_definition,
	&player_control_action_test_rotate_grenades_definition,
	&player_control_action_test_melee_definition,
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
	&player0_looking_up_definition,
	&player0_looking_down_definition,
	&player_control_action_test_look_up_begin_definition,
	&player_control_action_test_look_down_begin_definition,
	&player_control_action_test_look_pitch_end_definition,
	&player_control_action_test_lookstick_forward_definition,
	&player_control_action_test_lookstick_backward_definition,
	&test_player_teleport_definition,
	&main_reset_map_definition,
	&main_switch_structure_bsp_definition,
	&main_switch_structure_bsp_alias_definition,
	&global_structure_bsp_index_get_definition,
	&main_crash_definition,
	&main_print_version_definition,
	&main_status_print_definition,
	&movie_record_definition,
	&movie_record_distributed_definition,
	&screenshot_single_definition,
	&screenshot_multiple_definition,
	&screenshot_jittered_definition,
	&screenshot_cubemap_definition,
	&main_menu_launch_definition,
	&main_halt_and_display_errors_definition,
	&main_game_launch_legacy_definition,
	&main_game_launch_set_multiplayer_variant_definition,
	&main_game_launch_set_multiplayer_splitscreen_count_definition,
	&main_game_launch_set_difficulty_definition,
	&main_game_launch_set_coop_player_count_definition,
	&main_game_launch_set_initial_structure_bsp_index_definition,
	&main_game_launch_set_tick_rate_definition,
	&main_game_launch_definition,
	&game_time_set_rate_scale_definition,
	&texture_cache_flush_definition,
	&geometry_cache_flush_definition,
	&sound_cache_flush_definition,
	&animation_cache_flush_definition,
	&font_cache_flush_definition,
	&texture_cache_test_malloc_definition,
	&debug_dump_memory_definition,
	&debug_dump_memory_by_file_definition,
	&debug_dump_memory_for_file_definition,
	&tag_groups_dump_memory_definition,
	&tags_verify_all_definition,
	&profile_reset_definition,
	&profile_sections_activate_definition,
	&profile_sections_deactivate_definition,
	&profile_set_mode_by_name_definition,
	&collision_log_enable_definition,
	&damage_control_get_definition,
	&damage_control_set_definition,
	&ai_profile_change_render_spray_definition,
	&ai_debug_sound_point_set_definition,
	&ai_scripting_break_on_vocalization_definition,
	&scripted_player_effect_screen_fade_in_definition,
	&scripted_player_effect_screen_fade_out_definition,
	&cinematic_start_definition,
	&cinematic_stop_definition,
	&cinematic_skip_start_definition,
	&cinematic_skip_stop_definition,
	&cinematic_show_letterbox_definition,
	&cinematic_show_letterbox_immediate_definition,
	&cinematic_set_title_definition,
	&cinematic_set_title_delayed_definition,
	&cinematic_scripting_suppress_bsp_object_creation_definition,
	&hs_subtitle_definition,
	&attract_mode_start_definition,
	&attract_mode_set_countdown_length_definition,
	&game_won_definition,
	&game_lost_definition,
	&main_revert_map_scripting_definition,
	&game_is_cooperative_definition,
	&game_is_playtest_definition,
	&game_can_use_flashlights_set_definition,
	&main_save_and_exit_campaign_definition,
	&main_save_map_definition,
	&game_engine_debug_spawning_definition,
	&game_engine_king_set_hill_definition,
	&main_load_core_definition,
	&main_load_core_name_definition,
	&main_save_core_definition,
	&main_save_core_name_definition,
	&main_game_load_from_core_definition,
	&main_game_load_from_core_name_definition,
	&game_state_toggle_periodic_uploading_to_debug_server_definition,
	&game_state_set_test_options_definition,
	&saved_film_play_hack_definition,
	&game_safe_to_save_definition,
	&game_safe_to_speak_definition,
	&game_all_quiet_definition,
	&game_save_safe_definition,
	&game_save_cancel_definition,
	&game_save_no_timeout_definition,
	&game_save_immediate_definition,
	&game_saving_definition,
	&game_state_reverted_definition,
	&scripted_sound_set_tag_parameter_unsafe_definition,
	&scripted_sound_predict_definition,
	&scripted_sound_trigger_definition,
	&scripted_sound_new_definition,
	&scripted_sound_new_cutscene_definition,
	&scripted_sound_new_with_effect_definition,
	&scripted_sound_time_legacy_do_not_use_definition,
	&scripted_sound_time_explicit_hs_ticks_definition,
	&scripted_sound_language_time_explicit_hs_ticks_definition,
	&scripted_sound_stop_definition,
	&scripted_sound_new_3d_definition,
	&scripted_foley_predict_definition,
	&scripted_looping_sound_start_definition,
	&scripted_looping_sound_stop_definition,
	&scripted_looping_sound_stop_immediately_definition,
	&scripted_looping_sound_set_scale_definition,
	&scripted_looping_sound_set_alternate_definition,
	&scripting_looping_sound_spam_definition,
	&sound_classes_show_in_channel_debug_definition,
	&sound_classes_debug_sound_start_definition,
	&debug_sound_classes_enable_definition,
	&scripting_sound_class_set_gain_definition,
	&scripting_sound_class_set_gain_db_definition,
	&scripting_sound_class_enable_ducker_definition,
	&platform_sound_set_debug_sound_environment_parameter_definition,
	&scripted_game_sound_player_effects_set_global_effect_definition,
	&scripted_game_sound_player_effects_set_global_effect_scale_definition,
	&sound_set_trace_callback_level_definition,
	&sound_dump_miles_debug_definition,
	&vehicle_hover_definition,
	&vehicle_count_bipeds_killed_definition,
	&biped_ragdoll_definition,
	&scripted_hud_set_fade_definition,
	&scripted_show_hud_definition,
	&scripted_show_hud_help_text_definition,
	&scripted_show_hud_messages_definition,
	&scripted_hud_set_flashing_state_definition,
	&scripted_hud_restart_flashing_definition,
	&player_training_show_scripted_training_text_definition,
	&player_training_set_scripted_training_text_definition,
	&player_training_enable_scripted_definition,
	&player_training_activate_flashlight_definition,
	&player_training_activate_crouch_definition,
	&player_training_activate_stealth_definition,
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
	&scripted_hud_get_timer_hs_ticks_definition,
	&scripted_time_code_show_definition,
	&scripted_time_code_start_definition,
	&scripted_time_code_reset_definition,
	&rasterizer_profile_shaders_include_definition,
	&rasterizer_profile_shaders_include_all_definition,
	&rasterizer_profile_shaders_include_all_except_definition,
	&rasterizer_profile_shaders_exclude_definition,
	&rasterizer_profile_shaders_exclude_all_definition,
	&rasterizer_profile_shaders_exclude_all_except_definition,
	&rasterizer_debug_display_bitmap_definition,
	&rasterizer_decals_flush_definition,
	&rasterizer_lens_flares_clear_for_frame_definition,
	&rasterizer_test_screen_set_definition,
	&rasterizer_test_screen_supablur_set_definition,
	&rasterizer_test_screen_off_definition,
	&rasterizer_f2_definition,
	&rasterizer_f3_definition,
	&rasterizer_f4_definition,
	&rasterizer_f5_definition,
	&rasterizer_f6_definition,
	&rasterizer_decal_depth_bias_definition,
	&rasterizer_decal_depth_bias_slope_scale_definition,
	&rasterizer_hud_ten_foot_definition,
	&rasterizer_blur_definition,
	&rasterizer_solid_model_color_definition,
	&rasterizer_solid_structure_color_definition,
	&rasterizer_solid_structure_instanced_geometry_color_definition,
	&rasterizer_solid_sky_color_definition,
	&rasterizer_solid_decorator_color_definition,
	&rasterizer_solid_decorator_model_color_definition,
	&rasterizer_solid_decorator_decal_color_definition,
	&rasterizer_solid_decorator_sprite_color_definition,
	&decorator_rebuild_all_definition,
	&rasterizer_script_screen_effect_set_value_definition,
	&rasterizer_screen_effect_start_definition,
	&rasterizer_screen_effect_set_depth_of_field_definition,
	&rasterizer_screen_effect_set_crossfade_definition,
	&rasterizer_screen_effect_set_crossfade2_definition,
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
	&structure_lightmap_test_expose_definition,
	&player_profile_create_from_command_line_definition,
	&player_profile_create_and_corrupt_from_command_line_definition,
	&game_arcani_get_unlockability_definition,
	&game_arcani_unlock_stylus_definition,
	&user_interface_controller_hack_invert_look_all_controllers_definition,
	&user_interface_controller_hack_look_speed_all_controllers_definition,
	&player0_controller_set_look_invert_definition,
	&player0_controller_get_look_invert_definition,
	&user_interface_controller_unlock_all_single_player_levels_definition,
	&hs_user_interface_controller_get_last_level_played_definition,
	&debug_user_interface_load_main_menu_definition,
	&debug_enable_text_bounds_definition,
	&debug_render_title_safe_bounds_definition,
	&set_debug_frame_element_bounds_definition,
	&user_interface_test_screen_definition,
	&user_interface_test_transition_out_console_screen_definition,
	&user_interface_debug_set_display_screen_tag_path_definition,
	&user_interface_debug_show_current_screen_tag_definition,
	&user_interface_set_beta_version_definition,
	&user_interface_memory_dump_definition,
	&hs_user_interface_set_automation_mode_definition,
	&user_interface_set_automation_hopper_type_definition,
	&user_interface_set_automation_variant_type_and_map_definition,
	&user_interface_set_automation_desired_local_user_count_definition,
	&user_interface_set_automation_desired_desired_network_game_player_count_definition,
	&user_interface_set_automation_desired_network_game_length_seconds_definition,
	&user_interface_set_automation_desired_network_session_name_definition,
	&user_interface_set_automation_desired_controller_team_definition,
	&user_interface_set_automation_desired_controller_player_profile_definition,
	&user_interface_objectives_clear_definition,
	&user_interface_objectives_show_up_to_definition,
	&user_interface_objectives_finish_up_to_definition,
	&input_feedback_suppress_definition,
	&remote_camera_force_update_definition,
	&network_status_filter_definition,
	&network_simulation_reset_definition,
	&network_simulation_start_latency_spike_definition,
	&network_simulation_start_loss_spike_definition,
	&network_test_ping_definition,
	&network_test_channels_loopback_definition,
	&network_test_channels_delete_definition,
	&network_test_leave_squad_definition,
	&network_test_host_handoff_definition,
	&network_test_delegate_leadership_definition,
	&network_test_set_map_name_definition,
	&network_test_set_campaign_difficulty_definition,
	&network_test_set_player_color_definition,
	&network_test_reset_objects_definition,
	&simulation_fatal_error_definition,
	&network_test_hopper_list_definition,
	&network_test_hopper_print_definition,
	&network_test_hopper_set_game_definition,
	&network_set_machine_name_ascii_definition,
	&network_event_set_display_level_by_name_definition,
	&network_event_set_log_level_by_name_definition,
	&network_event_dump_categories_definition,
	&online_task_display_active_tasks_definition,
	&play_bink_movie_definition,
	&play_credits_movie_definition,
	&bink_playback_done_definition,
	&platform_sound_set_global_doppler_factor_definition,
	&platform_sound_set_global_mixbin_headroom_definition,
	&platform_sound_set_sound_environment_source_parameter_definition,
	&data_mine_set_mission_segment_definition,
	&data_mine_display_mission_segment_definition,
	&data_mine_insert_generic_text_position_definition,
	&data_mine_upload_to_debug_server_definition,
	&data_mine_playback_definition,
	&data_mine_playback_last_definition,
	&data_mine_playback_exit_definition,
	&data_mine_enable_definition,
	&data_mine_track_event_definition,
	&data_mine_display_event_definition,
	&data_mine_list_events_definition,
	&data_mine_show_tracked_events_definition,
	&data_mine_show_displayed_events_definition,
	&data_mine_display_session_data_definition,
	&data_mine_display_disk_writes_definition,
	&data_mine_set_user_experience_setting_and_close_debug_menu_definition,
	&data_mine_open_debug_menu_definition,
	&error_enable_display_by_string_definition,
	&render_layer_enable_definition,
	&render_layer_enable_all_definition,
	&rasterizer_profile_overdraw_z_definition,
	&rasterizer_profile_overdraw_definition,
	&rasterizer_profile_layers_overdraw_z_definition,
	&rasterizer_profile_layers_overdraw_definition,
	&test_memory_allocators_definition,
	&test_memory_allocators_dump_to_file_definition,
	&test_display_video_standard_definition,
	&test_xcr_monkey_enable_definition,
	&test_web_map_snapshot_definition,
	&test_telnet_status_enable_definition,
	&test_telnet_status_interval_definition,
	&network_webstats_disable_definition,
	&network_webstats_test_submit_definition,
	&netdebug_prefer_internet_definition,
	&rasterizer_disable_lightmap_shadows_definition,
	&editor_scripted_flag_new_at_camera_definition,
	&editor_scripted_flag_new_at_look_at_point_definition,
	&editor_flags_clear_definition,
	&editor_flags_dump_default_definition,
	&editor_flags_dump_definition,
	&editor_flags_dump_named_definition,
	&editor_flags_dump_named_filtered_definition,
	&editor_set_default_flag_name_definition,
	&editor_set_default_flag_description_definition,
	&editor_set_flag_filter_string_definition,
	&editor_flags_export_default_definition,
	&editor_flags_export_definition,
	&editor_flags_export_named_definition,
	&editor_flags_export_named_filtered_definition,
	&create_and_upload_bug_files_definition,
	&create_and_upload_bug_files_no_minidump_definition,
	&create_and_upload_bug_files_auto_name_definition,
	&object_list_children_by_definition_definition,
	&voice_set_outgoing_channel_count_definition,
	&voice_set_voice_repeater_peer_index_definition,
	&network_test_leaderboard_clear_definition,
	&network_test_leaderboard_set_definition,
	&dump_loaded_tags_definition,
	&hs_interpolator_start_definition,
	&hs_interpolator_start_smooth_definition,
	&hs_interpolator_stop_definition,
	&hs_interpolator_restart_definition,
	&hs_interpolator_is_active_definition,
	&hs_interpolator_is_finished_definition,
	&hs_interpolator_set_current_value_definition,
	&hs_interpolator_get_current_value_definition,
	&hs_interpolator_get_start_value_definition,
	&hs_interpolator_get_final_value_definition,
	&hs_interpolator_get_current_phase_definition,
	&hs_interpolator_get_current_time_fraction_definition,
	&hs_interpolator_get_start_time_definition,
	&hs_interpolator_get_final_time_definition,
	&hs_interpolator_evaluate_at_definition,
	&hs_interpolator_evaluate_at_time_fraction_definition,
	&hs_interpolator_evaluate_at_time_definition,
	&hs_interpolator_evaluate_at_time_delta_definition,
	&hs_interpolator_stop_all_definition,
	&hs_interpolator_restart_all_definition,
	&hs_interpolator_flip_last_interpolator_definition,
	&hs_weather_start_definition,
	&hs_weather_stop_definition,
	&hs_weather_set_intensity_definition,
	&animation_cache_stats_reset_definition,
	&cinematic_create_and_attach_players_weapon_definition,
	&cinematic_move_attached_objects_definition,
	&vehicle_enable_ghost_effects_definition,
	&ice_cream_flavor_stock_definition,
	&ice_cream_flavor_available_definition,
	&scripting_game_sound_set_global_environment_definition,
	&platform_sound_reset_dsp_image_definition,
	&game_save_cinematic_skip_definition,
	&cinematic_outro_start_definition,
	&scripting_game_sound_enable_ambience_details_definition,
	&rasterizer_cinematics_set_gamma_power_definition,
	&hs_predict_model_section_definition,
	&hs_predict_structure_section_definition,
	&hs_predict_lightmap_bucket_definition,
	&hs_predict_bitmap_definition,
	&hs_get_prediction_ticks_ahead_definition,
	&rasterizer_bloom_override_enabled_definition,
	&rasterizer_bloom_override_reset_definition,
	&rasterizer_bloom_override_blur_amount_definition,
	&rasterizer_bloom_override_threshold_definition,
	&rasterizer_bloom_override_brightness_definition,
	&rasterizer_bloom_override_box_factor_definition,
	&rasterizer_bloom_override_max_factor_definition,
	&rasterizer_bloom_override_silver_bullet_definition,
	&rasterizer_bloom_override_only_definition,
	&rasterizer_bloom_override_high_res_definition,
	&rasterizer_bloom_override_brightness_alpha_definition,
	&rasterizer_bloom_override_max_factor_alpha_definition,
	&observer_block_for_one_frame_definition,
	&scripting_game_sound_suppress_ambience_update_on_revert_definition,
	&user_interface_test_error_ok_definition,
	&user_interface_test_error_ok_cancel_definition,
	&user_interface_test_confirmation_definition,
	&hs_disable_cinematic_lightmap_shadow_definition,
	&hs_enable_cinematic_lightmap_shadow_definition,
	&precache_animation_by_name_definition,
#ifdef TAG_BUILD
	&clan_data_cache_flush_definition,
#endif
	&online_message_send_test_definition,
	&test_web_event_local_cheater_definition,
	&test_web_event_remote_cheater_definition,
	&test_cheating_detect_definition,
	&test_network_storage_simulate_definition,
	&scenario_dump_scenario_signature_enable_definition,
	&scenario_force_signature_failure_enable_definition,
	&scenario_force_name_failure_enable_definition,
	&scenario_ignore_failures_enable_definition,
	&scenario_dump_scenario_signature_disable_definition,
	&scenario_force_signature_failure_disable_definition,
	&scenario_force_name_failure_disable_definition,
	&scenario_ignore_failures_disable_definition,
#ifndef TAG_BUILD
	&hopper_verify_force_failures_enable_definition,
	&hopper_verify_ignore_failures_enable_definition,
	&hopper_verify_force_failures_disable_definition,
	&hopper_verify_ignore_failures_disable_definition,
#endif
	&loading_screen_fade_to_white_definition,
	&rasterizer_debug_frame_usage_definition,
	&rasterizer_debug_crap_pixel_shader_definition,
	&enable_render_light_suppressor_definition,
	&disable_render_light_suppressor_definition
};

long const hs_function_table_count = NUMBEROF(hs_function_table);
