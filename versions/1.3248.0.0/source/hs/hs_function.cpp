#include "mcc/vista.h"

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
// These services are available in MCC even in a desktop build.
void test_web_map_snapshot(char const *name);
void test_telnet_status_enable(bool enable);
void test_telnet_status_interval(long interval_milliseconds);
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

#define HS_FUNCTION_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_function.h"

#define hs_random_range(lower_bound, upper_bound) _random_range(get_random_seed_address(), "hs-random-range", HS_FUNCTION_H, 176, (lower_bound), (upper_bound))
#define hs_real_random_range(lower_bound, upper_bound) _real_random_range(get_random_seed_address(), "hs-real-random-range", HS_FUNCTION_H, 177, (lower_bound), (upper_bound))
#define main_switch_structure_bsp_alias(structure_bsp_index) main_switch_structure_bsp(structure_bsp_index)

#define HS_C_TYPE(type) HS_C_TYPE_##type

#define HS_C_TYPE__hs_type_boolean bool
#define HS_C_TYPE__hs_type_real real
#define HS_C_TYPE__hs_type_short_integer short
#define HS_C_TYPE__hs_type_long_integer long
#define HS_C_TYPE__hs_type_string s_hs_string_slot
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

// HS values occupy 32-bit slots. Strings use a signed offset into the scenario's script data.
char const *hs_string_argument(long const *value);

struct s_hs_string_slot
{
	long offset;

	operator char const *() const
	{
		return hs_string_argument(&offset);
	}
};

#define HS_ARGUMENT(type, index) (*reinterpret_cast<HS_C_TYPE(type) const *>(&actual_parameters[(index)]))

// Keep callback entry points externally visible while the script registry is incomplete.
#define HS_EVALUATE_VOID(return_type, function, call) \
void function##_evaluate( \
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
void function##_evaluate( \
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
void function##_evaluate( \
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
void function##_evaluate( \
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
void function##_evaluate( \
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
void function##_evaluate( \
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

#define HS_FUNCTION_0(return_type, function) \
	HS_EVALUATE_0_##return_type(return_type, function, function())

#define HS_FUNCTION_1(return_type, function, type0) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0)))

#define HS_FUNCTION_2(return_type, function, type0, type1) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1)))

#define HS_FUNCTION_3(return_type, function, type0, type1, type2) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2)))

#define HS_FUNCTION_4(return_type, function, type0, type1, type2, type3) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3)))

#define HS_FUNCTION_5(return_type, function, type0, type1, type2, type3, type4) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4)))

#define HS_FUNCTION_6(return_type, function, type0, type1, type2, type3, type4, type5) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4), HS_ARGUMENT(type5, 5)))

#define HS_FUNCTION_7(return_type, function, type0, type1, type2, type3, type4, type5, type6) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4), HS_ARGUMENT(type5, 5), HS_ARGUMENT(type6, 6)))

#define HS_FUNCTION_8(return_type, function, type0, type1, type2, type3, type4, type5, type6, type7) \
	HS_EVALUATE_##return_type(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3), HS_ARGUMENT(type4, 4), HS_ARGUMENT(type5, 5), HS_ARGUMENT(type6, 6), HS_ARGUMENT(type7, 7)))

#define HS_FUNCTION_COMMAND_SCRIPT_0(return_type, function) \
	HS_EVALUATE_COMMAND_SCRIPT_0(return_type, function, function())

#define HS_FUNCTION_COMMAND_SCRIPT_1(return_type, function, type0) \
	HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0)))

#define HS_FUNCTION_COMMAND_SCRIPT_2(return_type, function, type0, type1) \
	HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1)))

#define HS_FUNCTION_COMMAND_SCRIPT_3(return_type, function, type0, type1, type2) \
	HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2)))

#define HS_FUNCTION_COMMAND_SCRIPT_4(return_type, function, type0, type1, type2, type3) \
	HS_EVALUATE_COMMAND_SCRIPT(return_type, function, function(HS_ARGUMENT(type0, 0), HS_ARGUMENT(type1, 1), HS_ARGUMENT(type2, 2), HS_ARGUMENT(type3, 3)))

/* ---------- declarations */

void scripting_game_sound_suppress_ambience_update_on_revert(void);
void user_interface_test_error_ok(short error_code);
void user_interface_test_error_ok_cancel(short error_code);
void user_interface_test_confirmation(short error_code);
void sound_set_trace_callback_level(long level);
void sound_dump_miles_debug(void);
void rasterizer_decal_depth_bias(real bias);
void rasterizer_decal_depth_bias_slope_scale(real scale);
void rasterizer_hud_ten_foot(short hud_type);
void rasterizer_blur(short quality);
void loading_screen_fade_to_white(void);
void rasterizer_debug_frame_usage(bool enable);
void rasterizer_debug_crap_pixel_shader(bool enable);
void enable_render_light_suppressor(void);
void disable_render_light_suppressor(void);
void ai_scripting_overcomes_oversteer(long ai_index, bool overcomes_oversteer);
bool bink_playback_done(void);
void network_webstats_test_submit(char const *player_name);
void user_interface_set_automation_desired_controller_player_profile(short controller, char const *profile_name, char const *gamertag);

inline void hs_object_definition_predict_old(long definition_index)
{
	hs_object_definition_predict_all(definition_index);
}

inline void rasterizer_disable_lightmap_shadows(bool disable)
{
	stencilshadow_control.lightmap_shadow_extrusion = disable ? 0.0f : 1.0f;
}

/* ---------- evaluators */

HS_FUNCTION_1(_hs_type_boolean, hs_not, _hs_type_boolean); // not
HS_FUNCTION_3(_hs_type_real, hs_pin, _hs_type_real, _hs_type_real, _hs_type_real); // pin
HS_FUNCTION_1(_hs_type_void, hs_print, _hs_type_string); // print
HS_FUNCTION_0(_hs_type_object_list, hs_players); // players
HS_FUNCTION_1(_hs_type_void, scenario_kill_trigger_volume_enable, _hs_type_trigger_volume); // kill_volume_enable
HS_FUNCTION_1(_hs_type_void, scenario_kill_trigger_volume_disable, _hs_type_trigger_volume); // kill_volume_disable
HS_FUNCTION_2(_hs_type_void, hs_teleport_players_not_in_trigger_volume, _hs_type_trigger_volume, _hs_type_cutscene_flag); // volume_teleport_players_not_inside
HS_FUNCTION_2(_hs_type_boolean, scenario_trigger_volume_test_object, _hs_type_trigger_volume, _hs_type_object); // volume_test_object
HS_FUNCTION_2(_hs_type_boolean, hs_trigger_volume_test_objects_any, _hs_type_trigger_volume, _hs_type_object_list); // volume_test_objects
HS_FUNCTION_2(_hs_type_boolean, hs_trigger_volume_test_objects_all, _hs_type_trigger_volume, _hs_type_object_list); // volume_test_objects_all
HS_FUNCTION_1(_hs_type_object_list, scenario_trigger_volume_return_objects, _hs_type_trigger_volume); // volume_return_objects
HS_FUNCTION_2(_hs_type_object_list, scenario_trigger_volume_return_objects_by_type, _hs_type_trigger_volume, _hs_type_long_integer); // volume_return_objects_by_type
HS_FUNCTION_2(_hs_type_object, hs_object_list_get_element, _hs_type_object_list, _hs_type_short_integer); // list_get
HS_FUNCTION_1(_hs_type_short_integer, object_list_count, _hs_type_object_list); // list_count
HS_FUNCTION_1(_hs_type_short_integer, object_list_count_not_dead, _hs_type_object_list); // list_count_not_dead
HS_FUNCTION_2(_hs_type_void, hs_effect_new, _hs_type_effect, _hs_type_cutscene_flag); // effect_new
HS_FUNCTION_3(_hs_type_void, hs_effect_new_from_object_marker, _hs_type_effect, _hs_type_object, _hs_type_string_id); // effect_new_on_object_marker
HS_FUNCTION_2(_hs_type_void, hs_damage_new, _hs_type_damage, _hs_type_cutscene_flag); // damage_new
HS_FUNCTION_2(_hs_type_void, hs_damage_object, _hs_type_damage, _hs_type_object); // damage_object
HS_FUNCTION_2(_hs_type_void, hs_damage_object_list, _hs_type_damage, _hs_type_object_list); // damage_objects
HS_FUNCTION_1(_hs_type_void, hs_damage_players, _hs_type_damage); // damage_players
HS_FUNCTION_1(_hs_type_void, hs_object_create, _hs_type_object_name); // object_create
HS_FUNCTION_1(_hs_type_void, hs_object_create_clone, _hs_type_object_name); // object_create_clone
HS_FUNCTION_1(_hs_type_void, hs_object_create_anew, _hs_type_object_name); // object_create_anew
HS_FUNCTION_1(_hs_type_void, hs_object_create_containing, _hs_type_string); // object_create_containing
HS_FUNCTION_1(_hs_type_void, hs_object_create_clone_containing, _hs_type_string); // object_create_clone_containing
HS_FUNCTION_1(_hs_type_void, hs_object_create_anew_containing, _hs_type_string); // object_create_anew_containing
HS_FUNCTION_1(_hs_type_void, hs_object_destroy, _hs_type_object); // object_destroy
HS_FUNCTION_1(_hs_type_void, hs_object_destroy_containing, _hs_type_string); // object_destroy_containing
HS_FUNCTION_0(_hs_type_void, hs_object_destroy_all); // object_destroy_all
HS_FUNCTION_1(_hs_type_void, hs_object_destroy_all_type_mask, _hs_type_long_integer); // object_destroy_type_mask
HS_FUNCTION_1(_hs_type_void, hs_objects_delete_by_definition, _hs_type_object_definition); // objects_delete_by_definition
HS_FUNCTION_2(_hs_type_void, hs_object_hide, _hs_type_object, _hs_type_boolean); // object_hide
HS_FUNCTION_2(_hs_type_void, hs_object_set_shadowless, _hs_type_object, _hs_type_boolean); // object_set_shadowless
HS_FUNCTION_2(_hs_type_void, scripted_object_function_set, _hs_type_long_integer, _hs_type_real); // object_function_set
HS_FUNCTION_4(_hs_type_void, object_scripting_set_function_variable, _hs_type_object, _hs_type_string_id, _hs_type_real, _hs_type_real); // object_set_function_variable
HS_FUNCTION_2(_hs_type_void, object_scripting_clear_function_variable, _hs_type_object, _hs_type_string_id); // object_clear_function_variable
HS_FUNCTION_1(_hs_type_void, object_scripting_clear_all_function_variables, _hs_type_object); // object_clear_all_function_variables
HS_FUNCTION_2(_hs_type_void, object_scripting_dynamic_simulation_disable, _hs_type_object, _hs_type_boolean); // object_dynamic_simulation_disable
HS_FUNCTION_2(_hs_type_void, object_scripting_set_phantom_power, _hs_type_object, _hs_type_boolean); // object_set_phantom_power
HS_FUNCTION_1(_hs_type_void, object_scripting_wake_physics, _hs_type_object); // object_wake_physics
HS_FUNCTION_2(_hs_type_void, object_set_ranged_attack_inhibited, _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_set_melee_attack_inhibited, _hs_type_object, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, objects_dump_memory);
HS_FUNCTION_1(_hs_type_real, object_scripting_get_health, _hs_type_object); // object_get_health
HS_FUNCTION_1(_hs_type_real, object_scripting_get_shield, _hs_type_object); // object_get_shield
HS_FUNCTION_3(_hs_type_void, object_scripting_set_shield_effect, _hs_type_object, _hs_type_real, _hs_type_real); // object_set_shield_effect
HS_FUNCTION_2(_hs_type_void, object_scripting_set_physics, _hs_type_object, _hs_type_boolean); // object_set_physics
HS_FUNCTION_1(_hs_type_object, object_scripting_get_parent, _hs_type_object); // object_get_parent
HS_FUNCTION_4(_hs_type_void, objects_scripting_attach, _hs_type_object, _hs_type_string_id, _hs_type_object, _hs_type_string_id); // objects_attach
HS_FUNCTION_2(_hs_type_object, object_at_marker, _hs_type_object, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_void, objects_scripting_detach, _hs_type_object, _hs_type_object); // objects_detach
HS_FUNCTION_3(_hs_type_void, objects_scripting_set_scale, _hs_type_object, _hs_type_real, _hs_type_short_integer); // object_set_scale
HS_FUNCTION_2(_hs_type_void, object_scripting_set_velocity, _hs_type_object, _hs_type_real); // object_set_velocity
HS_FUNCTION_4(_hs_type_void, object_scripting_set_velocity2, _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real); // object_set_velocity
HS_FUNCTION_1(_hs_type_void, object_scripting_set_deleted_when_deactivated, _hs_type_object); // object_set_deleted_when_deactivated
HS_FUNCTION_2(_hs_type_void, object_scripting_copy_player_appearance, _hs_type_object, _hs_type_long_integer); // object_copy_player_appearance
HS_FUNCTION_2(_hs_type_boolean, object_model_target_destroyed, _hs_type_object, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_short_integer, object_model_targets_destroyed, _hs_type_object, _hs_type_string_id);
HS_FUNCTION_3(_hs_type_void, object_damage_damage_section, _hs_type_object, _hs_type_string_id, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, object_scripting_cannot_die, _hs_type_object, _hs_type_boolean); // object_cannot_die
HS_FUNCTION_1(_hs_type_boolean, object_scripting_vitality_pinned, _hs_type_object); // object_vitality_pinned
HS_FUNCTION_0(_hs_type_void, garbage_collect_now);
HS_FUNCTION_0(_hs_type_void, garbage_collect_unsafe);
HS_FUNCTION_0(_hs_type_void, game_engine_garbage_collect); // garbage_collect_multiplayer
HS_FUNCTION_1(_hs_type_void, object_cannot_take_damage, _hs_type_object_list);
HS_FUNCTION_1(_hs_type_void, object_can_take_damage, _hs_type_object_list);
HS_FUNCTION_2(_hs_type_void, object_cinematic_lod, _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_cinematic_collision, _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_cinematic_visibility, _hs_type_object, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, object_uses_cinematic_lighting, _hs_type_object, _hs_type_boolean);
HS_FUNCTION_5(_hs_type_void, cinematic_lighting_set_primary_light, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_5(_hs_type_void, cinematic_lighting_set_secondary_light, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, cinematic_lighting_set_ambient_light, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, hs_objects_predict_old, _hs_type_object_list); // objects_predict
HS_FUNCTION_1(_hs_type_void, hs_objects_predict_high, _hs_type_object_list); // objects_predict_high
HS_FUNCTION_1(_hs_type_void, hs_objects_predict_low, _hs_type_object_list); // objects_predict_low
HS_FUNCTION_1(_hs_type_void, hs_object_definition_predict_all, _hs_type_object_definition); // object_type_predict_high
HS_FUNCTION_1(_hs_type_void, hs_object_definition_predict_low, _hs_type_object_definition); // object_type_predict_low
HS_FUNCTION_1(_hs_type_void, hs_object_definition_predict_old, _hs_type_object_definition); // object_type_predict
HS_FUNCTION_2(_hs_type_void, hs_object_teleport, _hs_type_object, _hs_type_cutscene_flag); // object_teleport
HS_FUNCTION_2(_hs_type_void, hs_object_set_facing, _hs_type_object, _hs_type_cutscene_flag); // object_set_facing
HS_FUNCTION_2(_hs_type_void, hs_object_set_shield, _hs_type_object, _hs_type_real); // object_set_shield
HS_FUNCTION_2(_hs_type_void, hs_object_set_shield_stun, _hs_type_object, _hs_type_real); // object_set_shield_stun
HS_FUNCTION_1(_hs_type_void, hs_object_set_shield_stun_infinite, _hs_type_object); // object_set_shield_stun_infinite
HS_FUNCTION_3(_hs_type_void, hs_object_set_permutation, _hs_type_object, _hs_type_string_id, _hs_type_string_id); // object_set_permutation
HS_FUNCTION_3(_hs_type_void, hs_object_set_region_state, _hs_type_object, _hs_type_string_id, _hs_type_enum_model_state); // object_set_region_state
HS_FUNCTION_3(_hs_type_boolean, hs_objects_can_see_object, _hs_type_object_list, _hs_type_object, _hs_type_real); // objects_can_see_object
HS_FUNCTION_3(_hs_type_boolean, hs_objects_can_see_flag, _hs_type_object_list, _hs_type_cutscene_flag, _hs_type_real); // objects_can_see_flag
HS_FUNCTION_2(_hs_type_real, hs_objects_distance_to_object, _hs_type_object_list, _hs_type_object); // objects_distance_to_object
HS_FUNCTION_2(_hs_type_real, hs_objects_distance_to_flag, _hs_type_object_list, _hs_type_cutscene_flag); // objects_distance_to_flag
HS_FUNCTION_0(_hs_type_void, hs_map_info); // map_info
HS_FUNCTION_3(_hs_type_void, hs_position_predict, _hs_type_real, _hs_type_real, _hs_type_real); // position_predict
HS_FUNCTION_1(_hs_type_void, hs_shader_predict, _hs_type_shader); // shader_predict
HS_FUNCTION_1(_hs_type_void, hs_bitmap_predict, _hs_type_bitmap); // bitmap_predict
HS_FUNCTION_0(_hs_type_void, hs_recompile); // script_recompile
HS_FUNCTION_0(_hs_type_void, hs_doc); // script_doc
HS_FUNCTION_1(_hs_type_void, hs_help, _hs_type_string); // help
HS_FUNCTION_0(_hs_type_object_list, game_engine_get_game_object_list); // game_engine_objects
HS_FUNCTION_2(_hs_type_short_integer, hs_random_range, _hs_type_short_integer, _hs_type_short_integer); // random_range
HS_FUNCTION_2(_hs_type_real, hs_real_random_range, _hs_type_real, _hs_type_real); // real_random_range
HS_FUNCTION_0(_hs_type_void, physics_constants_reset);
HS_FUNCTION_1(_hs_type_void, physics_constants_set_gravity_halo_relative, _hs_type_real); // physics_set_gravity
HS_FUNCTION_3(_hs_type_void, global_physics_velocity_frame_set, _hs_type_real, _hs_type_real, _hs_type_real); // physics_set_velocity_frame
HS_FUNCTION_1(_hs_type_void, disable_character_ground_adhesion_forces, _hs_type_real); // physics_disable_character_ground_adhesion_forces
HS_FUNCTION_0(_hs_type_void, havok_debug_start);
HS_FUNCTION_2(_hs_type_void, havok_dump_world, _hs_type_string, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, havok_dump_world_close_movie);
HS_FUNCTION_0(_hs_type_void, havok_profile_start);
HS_FUNCTION_0(_hs_type_void, havok_profile_end);
HS_FUNCTION_0(_hs_type_void, havok_reset_allocated_state);
HS_FUNCTION_1(_hs_type_void, breakable_surfaces_enable, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, breakable_surfaces_reset);
HS_FUNCTION_2(_hs_type_boolean, recorded_animation_play, _hs_type_unit, _hs_type_cutscene_recording); // recording_play
HS_FUNCTION_2(_hs_type_boolean, recorded_animation_play_and_delete, _hs_type_unit, _hs_type_cutscene_recording); // recording_play_and_delete
HS_FUNCTION_2(_hs_type_boolean, recorded_animation_play_and_hover, _hs_type_vehicle, _hs_type_cutscene_recording); // recording_play_and_hover
HS_FUNCTION_1(_hs_type_void, recorded_animation_kill, _hs_type_unit); // recording_kill
HS_FUNCTION_1(_hs_type_short_integer, recorded_animation_get_time_left_for_scripting, _hs_type_unit); // recording_time
HS_FUNCTION_1(_hs_type_boolean, lights_enable, _hs_type_boolean); // render_lights
HS_FUNCTION_3(_hs_type_void, render_texture_camera_set_object_marker, _hs_type_object, _hs_type_string_id, _hs_type_real); // texture_camera_set_object_marker
HS_FUNCTION_0(_hs_type_void, render_texture_camera_off); // texture_camera_off
HS_FUNCTION_4(_hs_type_void, render_light_set_cinematic_shadow, _hs_type_boolean, _hs_type_object, _hs_type_string_id, _hs_type_real); // render_lights_enable_cinematic_shadow
HS_FUNCTION_0(_hs_type_void, scenario_fog_report); // fog_report
HS_FUNCTION_0(_hs_type_void, scenario_fog_report_summary); // fog_report_summary
HS_FUNCTION_0(_hs_type_void, scenario_fog_report_verbose); // fog_report_verbose
HS_FUNCTION_4(_hs_type_void, scenario_fog_mode_control, _hs_type_boolean, _hs_type_boolean, _hs_type_boolean, _hs_type_boolean); // fog_mode_control
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_off); // fog_override_off
HS_FUNCTION_1(_hs_type_void, scenario_fog_override_mode, _hs_type_long_integer); // fog_override_mode
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_mode_off); // fog_override_mode_off
HS_FUNCTION_4(_hs_type_void, scenario_fog_override_atmospheric_fog, _hs_type_real, _hs_type_string, _hs_type_real, _hs_type_real); // fog_override_atmospheric_fog
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_atmospheric_fog_off); // fog_override_atmospheric_fog_off
HS_FUNCTION_4(_hs_type_void, scenario_fog_override_secondary_fog, _hs_type_real, _hs_type_string, _hs_type_real, _hs_type_real); // fog_override_secondary_fog
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_secondary_fog_off); // fog_override_secondary_fog_off
HS_FUNCTION_2(_hs_type_void, scenario_fog_override_sky_fog, _hs_type_real, _hs_type_string); // fog_override_sky_fog
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_sky_fog_off); // fog_override_sky_fog_off
HS_FUNCTION_5(_hs_type_void, scenario_fog_override_planar_fog, _hs_type_real, _hs_type_string, _hs_type_real, _hs_type_real, _hs_type_real); // fog_override_planar_fog
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_planar_fog_off); // fog_override_planar_fog_off
HS_FUNCTION_3(_hs_type_void, scenario_fog_override_planar_fog_plane, _hs_type_real, _hs_type_real, _hs_type_real); // fog_override_planar_fog_plane
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_planar_fog_plane_off); // fog_override_planar_fog_plane_off
HS_FUNCTION_1(_hs_type_void, scenario_fog_override_planar_max_atmospheric_depth, _hs_type_real); // fog_override_planar_max_atmospheric_depth
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_planar_max_atmospheric_depth_off); // fog_override_planar_max_atmospheric_depth_off
HS_FUNCTION_1(_hs_type_void, scenario_fog_override_planar_eye_density, _hs_type_real); // fog_override_planar_planar_eye_density
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_planar_eye_density_off); // fog_override_planar_planar_eye_density_off
HS_FUNCTION_1(_hs_type_void, scenario_fog_override_atmospheric_secondary_blend, _hs_type_real); // fog_override_atmospheric_secondary_blend
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_atmospheric_secondary_blend_off); // fog_override_atmospheric_secondary_blend_off
HS_FUNCTION_1(_hs_type_void, scenario_fog_override_atmospheric_planar_blend, _hs_type_real); // fog_override_atmospheric_planar_blend
HS_FUNCTION_0(_hs_type_void, scenario_fog_override_atmospheric_planar_blend_off); // fog_override_atmospheric_planar_blend_off
HS_FUNCTION_1(_hs_type_void, render_debug_structure_cluster_visibility, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_cluster_fog, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_plane, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_plane_infinite_extent, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_zone, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_fog_zone_floodfill, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_all_fog_planes, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_all_cluster_errors, _hs_type_boolean);
HS_FUNCTION_4(_hs_type_void, render_debug_structure_line_opacity, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, render_debug_structure_text_opacity, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, render_debug_structure_opacity, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, render_debug_structure_non_occluded_fog_planes, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, scenery_animation_start, _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id);
HS_FUNCTION_3(_hs_type_void, scenery_animation_start_loop, _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id);
HS_FUNCTION_4(_hs_type_void, scenery_animation_start_relative, _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id, _hs_type_object);
HS_FUNCTION_4(_hs_type_void, scenery_animation_start_relative_loop, _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id, _hs_type_object);
HS_FUNCTION_4(_hs_type_void, scenery_animation_start_at_frame, _hs_type_scenery, _hs_type_animation_graph, _hs_type_string_id, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, scenery_animation_start_idle, _hs_type_scenery); // scenery_animation_idle
HS_FUNCTION_1(_hs_type_short_integer, scenery_animation_get_ticks_remaining_for_scripting, _hs_type_scenery); // scenery_get_animation_time
HS_FUNCTION_1(_hs_type_void, render_effects, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_scripting_can_blink, _hs_type_unit, _hs_type_boolean); // unit_can_blink
HS_FUNCTION_3(_hs_type_void, unit_scripting_set_active_camo, _hs_type_unit, _hs_type_boolean, _hs_type_real); // unit_set_active_camo
HS_FUNCTION_1(_hs_type_void, unit_scripting_open, _hs_type_unit); // unit_open
HS_FUNCTION_1(_hs_type_void, unit_scripting_close, _hs_type_unit); // unit_close
HS_FUNCTION_1(_hs_type_void, unit_kill, _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, unit_kill_silent, _hs_type_unit);
HS_FUNCTION_1(_hs_type_boolean, unit_scripting_is_emitting, _hs_type_unit); // unit_is_emitting
HS_FUNCTION_1(_hs_type_short_integer, unit_get_custom_animation_scripting_ticks_remaining, _hs_type_unit); // unit_get_custom_animation_time
HS_FUNCTION_1(_hs_type_void, unit_scripting_stop_custom_animation, _hs_type_unit); // unit_stop_custom_animation
HS_FUNCTION_4(_hs_type_boolean, unit_start_user_animation, _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean); // custom_animation
HS_FUNCTION_4(_hs_type_boolean, unit_start_user_animation_loop, _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean); // custom_animation_loop
HS_FUNCTION_4(_hs_type_boolean, unit_scripting_start_user_animation_list, _hs_type_object_list, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean); // custom_animation_list
HS_FUNCTION_1(_hs_type_boolean, unit_is_playing_custom_animation, _hs_type_unit);
HS_FUNCTION_1(_hs_type_void, object_set_custom_animations_hold_on_last_frame, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, object_set_custom_animations_prevent_lipsync_head_movement, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, unit_scripting_actively_controlled, _hs_type_unit, _hs_type_boolean); // unit_set_actively_controlled
HS_FUNCTION_1(_hs_type_short_integer, unit_get_team_index, _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, unit_scripting_aim_without_turning, _hs_type_unit, _hs_type_boolean); // unit_aim_without_turning
HS_FUNCTION_2(_hs_type_void, unit_scripting_set_enterable_by_player, _hs_type_unit, _hs_type_boolean); // unit_set_enterable_by_player
HS_FUNCTION_1(_hs_type_boolean, unit_scripting_get_enterable_by_player, _hs_type_unit); // unit_get_enterable_by_player
HS_FUNCTION_2(_hs_type_void, unit_scripting_set_only_takes_damage_from_players_team_bit, _hs_type_unit, _hs_type_boolean); // unit_only_takes_damage_from_players_team
HS_FUNCTION_3(_hs_type_void, unit_scripting_enter_vehicle, _hs_type_unit, _hs_type_vehicle, _hs_type_string_id); // unit_enter_vehicle
HS_FUNCTION_2(_hs_type_void, unit_scripting_board_vehicle, _hs_type_unit, _hs_type_string_id); // unit_board_vehicle
HS_FUNCTION_2(_hs_type_void, unit_scripting_set_emotion, _hs_type_unit, _hs_type_short_integer); // unit_set_emotion
HS_FUNCTION_2(_hs_type_void, unit_scripting_set_emotion_animation, _hs_type_unit, _hs_type_string_id); // unit_set_emotion_animation
HS_FUNCTION_4(_hs_type_void, unit_scripting_set_emotional_state, _hs_type_unit, _hs_type_string_id, _hs_type_real, _hs_type_short_integer); // unit_set_emotional_state
HS_FUNCTION_2(_hs_type_void, unit_enable_eye_tracking, _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_boolean, unit_scripting_in_vehicle, _hs_type_unit); // unit_in_vehicle
HS_FUNCTION_3(_hs_type_boolean, unit_scripting_vehicle_test_seat_list, _hs_type_vehicle, _hs_type_string_id, _hs_type_object_list); // vehicle_test_seat_list
HS_FUNCTION_3(_hs_type_boolean, unit_scripting_vehicle_test_seat, _hs_type_vehicle, _hs_type_string_id, _hs_type_unit); // vehicle_test_seat
HS_FUNCTION_2(_hs_type_void, unit_set_prefer_tight_camera_track, _hs_type_unit, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, unit_scripting_exit_vehicle, _hs_type_unit); // unit_exit_vehicle
HS_FUNCTION_2(_hs_type_void, unit_scripting_exit_vehicle2, _hs_type_unit, _hs_type_short_integer); // unit_exit_vehicle
HS_FUNCTION_3(_hs_type_void, unit_scripting_set_maximum_vitality, _hs_type_unit, _hs_type_real, _hs_type_real); // unit_set_maximum_vitality
HS_FUNCTION_3(_hs_type_void, units_scripting_set_maximum_vitality, _hs_type_object_list, _hs_type_real, _hs_type_real); // units_set_maximum_vitality
HS_FUNCTION_3(_hs_type_void, unit_scripting_set_current_vitality, _hs_type_unit, _hs_type_real, _hs_type_real); // unit_set_current_vitality
HS_FUNCTION_3(_hs_type_void, units_scripting_set_current_vitality, _hs_type_object_list, _hs_type_real, _hs_type_real); // units_set_current_vitality
HS_FUNCTION_3(_hs_type_short_integer, vehicle_scripting_load_magic, _hs_type_object, _hs_type_unit_seat_mapping, _hs_type_object_list); // vehicle_load_magic
HS_FUNCTION_2(_hs_type_short_integer, vehicle_scripting_unload, _hs_type_object, _hs_type_unit_seat_mapping); // vehicle_unload
HS_FUNCTION_2(_hs_type_void, unit_scripting_set_animation_mode, _hs_type_unit, _hs_type_string_id); // unit_set_animation_mode
HS_FUNCTION_0(_hs_type_void, unit_scripting_magic_melee_attack); // magic_melee_attack
HS_FUNCTION_1(_hs_type_object_list, unit_scripting_unit_riders, _hs_type_unit); // vehicle_riders
HS_FUNCTION_1(_hs_type_unit, unit_scripting_unit_driver, _hs_type_unit); // vehicle_driver
HS_FUNCTION_1(_hs_type_unit, unit_scripting_unit_gunner, _hs_type_unit); // vehicle_gunner
HS_FUNCTION_1(_hs_type_real, unit_scripting_get_health, _hs_type_unit); // unit_get_health
HS_FUNCTION_1(_hs_type_real, unit_scripting_get_shield, _hs_type_unit); // unit_get_shield
HS_FUNCTION_1(_hs_type_short_integer, unit_scripting_get_grenade_count, _hs_type_unit); // unit_get_total_grenade_count
HS_FUNCTION_2(_hs_type_boolean, unit_scripting_has_weapon, _hs_type_unit, _hs_type_object_definition); // unit_has_weapon
HS_FUNCTION_2(_hs_type_boolean, unit_scripting_has_weapon_readied, _hs_type_unit, _hs_type_object_definition); // unit_has_weapon_readied
HS_FUNCTION_2(_hs_type_void, unit_scripting_lower_weapon, _hs_type_unit, _hs_type_short_integer); // unit_lower_weapon
HS_FUNCTION_2(_hs_type_void, unit_scripting_raise_weapon, _hs_type_unit, _hs_type_short_integer); // unit_raise_weapon
HS_FUNCTION_1(_hs_type_void, unit_animation_set_forced_seat, _hs_type_string_id); // unit_animation_forced_seat
HS_FUNCTION_1(_hs_type_void, unit_scripting_doesnt_drop_items, _hs_type_object_list); // unit_doesnt_drop_items
HS_FUNCTION_2(_hs_type_void, unit_scripting_impervious, _hs_type_object_list, _hs_type_boolean); // unit_impervious
HS_FUNCTION_2(_hs_type_void, unit_scripting_suspended, _hs_type_unit, _hs_type_boolean); // unit_suspended
HS_FUNCTION_4(_hs_type_void, unit_add_starting_profile_equipment, _hs_type_unit, _hs_type_starting_profile, _hs_type_boolean, _hs_type_boolean); // unit_add_equipment
HS_FUNCTION_3(_hs_type_void, weapon_hold_trigger_hs, _hs_type_weapon, _hs_type_long_integer, _hs_type_boolean); // weapon_hold_trigger
HS_FUNCTION_1(_hs_type_void, objects_enable_warthog_chaingun_light, _hs_type_boolean); // weapon_enable_warthog_chaingun_light
HS_FUNCTION_2(_hs_type_void, device_set_never_appears_locked, _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_set_power, _hs_type_device, _hs_type_real);
HS_FUNCTION_1(_hs_type_real, device_get_power, _hs_type_device);
HS_FUNCTION_2(_hs_type_boolean, device_set_desired_position, _hs_type_device, _hs_type_real); // device_set_position
HS_FUNCTION_1(_hs_type_real, device_get_position, _hs_type_device);
HS_FUNCTION_2(_hs_type_void, device_set_actual_position, _hs_type_device, _hs_type_real); // device_set_position_immediate
HS_FUNCTION_1(_hs_type_real, device_group_get_value, _hs_type_device_group); // device_group_get
HS_FUNCTION_3(_hs_type_boolean, device_group_set_desired_value, _hs_type_device, _hs_type_device_group, _hs_type_real); // device_group_set
HS_FUNCTION_2(_hs_type_void, device_group_set_actual_value, _hs_type_device_group, _hs_type_real); // device_group_set_immediate
HS_FUNCTION_2(_hs_type_void, device_one_sided_set, _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_operates_automatically_set, _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_closes_automatically_set, _hs_type_device, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, device_group_change_only_once_more_set, _hs_type_device_group, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_boolean, device_set_position_track, _hs_type_device, _hs_type_string_id, _hs_type_real);
HS_FUNCTION_2(_hs_type_boolean, device_set_overlay_track, _hs_type_device, _hs_type_string_id);
HS_FUNCTION_6(_hs_type_void, device_animate_position, _hs_type_device, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_boolean);
HS_FUNCTION_5(_hs_type_void, device_animate_overlay, _hs_type_device, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, cheat_all_powerups);
HS_FUNCTION_0(_hs_type_void, cheat_all_weapons);
HS_FUNCTION_0(_hs_type_void, cheat_all_vehicles);
HS_FUNCTION_0(_hs_type_void, cheat_teleport_to_camera);
HS_FUNCTION_1(_hs_type_void, cheat_active_camouflage, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cheat_active_camouflage_by_user, _hs_type_short_integer, _hs_type_boolean); // cheat_active_camouflage_by_player
HS_FUNCTION_0(_hs_type_void, cheats_load);
HS_FUNCTION_1(_hs_type_void, cheat_drop_tag_name, _hs_type_string); // drop
HS_FUNCTION_1(_hs_type_void, ai_globals_set_ai_active, _hs_type_boolean); // ai_enable
HS_FUNCTION_0(_hs_type_boolean, ai_globals_get_ai_active); // ai_enabled
HS_FUNCTION_1(_hs_type_void, ai_globals_grenades_enabled, _hs_type_boolean); // ai_grenades
HS_FUNCTION_1(_hs_type_void, ai_globals_dialogue_enable, _hs_type_boolean); // ai_dialogue_enable
HS_FUNCTION_0(_hs_type_void, ai_dialogue_log_reset);
HS_FUNCTION_1(_hs_type_void, ai_dialogue_log_dump, _hs_type_string);
HS_FUNCTION_1(_hs_type_object, ai_scripting_get_object, _hs_type_ai); // ai_get_object
HS_FUNCTION_1(_hs_type_unit, ai_scripting_get_unit, _hs_type_ai); // ai_get_unit
HS_FUNCTION_2(_hs_type_void, ai_scripting_attach_unit, _hs_type_unit, _hs_type_ai); // ai_attach
HS_FUNCTION_2(_hs_type_void, ai_scripting_attach_units, _hs_type_object_list, _hs_type_ai); // ai_attach_units
HS_FUNCTION_1(_hs_type_void, ai_scripting_detach_unit, _hs_type_unit); // ai_detach
HS_FUNCTION_1(_hs_type_void, ai_scripting_detach_units, _hs_type_object_list); // ai_detach_units
HS_FUNCTION_1(_hs_type_void, ai_scripting_place, _hs_type_ai); // ai_place
HS_FUNCTION_2(_hs_type_void, ai_scripting_place2, _hs_type_ai, _hs_type_short_integer); // ai_place
HS_FUNCTION_2(_hs_type_void, ai_scripting_place_in_vehicle, _hs_type_ai, _hs_type_ai); // ai_place_in_vehicle
HS_FUNCTION_2(_hs_type_void, ai_scripting_cannot_die, _hs_type_ai, _hs_type_boolean); // ai_cannot_die
HS_FUNCTION_1(_hs_type_boolean, ai_scripting_vitality_pinned, _hs_type_ai); // ai_vitality_pinned
HS_FUNCTION_2(_hs_type_void, ai_scripting_overcomes_oversteer, _hs_type_ai, _hs_type_boolean); // ai_overcomes_oversteer
HS_FUNCTION_1(_hs_type_void, ai_scripting_kill, _hs_type_ai); // ai_kill
HS_FUNCTION_1(_hs_type_void, ai_scripting_kill_silent, _hs_type_ai); // ai_kill_silent
HS_FUNCTION_1(_hs_type_void, ai_scripting_erase, _hs_type_ai); // ai_erase
HS_FUNCTION_0(_hs_type_void, ai_scripting_erase_all); // ai_erase_all
HS_FUNCTION_2(_hs_type_void, ai_scripting_disposable, _hs_type_ai, _hs_type_boolean); // ai_disposable
HS_FUNCTION_1(_hs_type_void, ai_scripting_select_squad, _hs_type_ai); // ai_select
HS_FUNCTION_0(_hs_type_void, ai_scripting_deselect); // ai_deselect
HS_FUNCTION_2(_hs_type_void, ai_scripting_set_deaf, _hs_type_ai, _hs_type_boolean); // ai_set_deaf
HS_FUNCTION_2(_hs_type_void, ai_scripting_set_blind, _hs_type_ai, _hs_type_boolean); // ai_set_blind
HS_FUNCTION_2(_hs_type_void, ai_magically_see, _hs_type_ai, _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_magically_see_object, _hs_type_ai, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, ai_scripting_set_active_camo, _hs_type_ai, _hs_type_boolean); // ai_set_active_camo
HS_FUNCTION_2(_hs_type_void, ai_scripting_suppress_combat, _hs_type_ai, _hs_type_boolean); // ai_suppress_combat
HS_FUNCTION_2(_hs_type_void, ai_scripting_migrate, _hs_type_ai, _hs_type_ai); // ai_migrate
HS_FUNCTION_2(_hs_type_void, ai_scripting_allegiance, _hs_type_enum_team, _hs_type_enum_team); // ai_allegiance
HS_FUNCTION_2(_hs_type_void, ai_scripting_allegiance_remove, _hs_type_enum_team, _hs_type_enum_team); // ai_allegiance_remove
HS_FUNCTION_2(_hs_type_void, ai_scripting_braindead, _hs_type_ai, _hs_type_boolean); // ai_braindead
HS_FUNCTION_2(_hs_type_void, ai_scripting_braindead_by_unit, _hs_type_object_list, _hs_type_boolean); // ai_braindead_by_unit
HS_FUNCTION_2(_hs_type_void, ai_scripting_ignore, _hs_type_object_list, _hs_type_boolean); // ai_disregard
HS_FUNCTION_2(_hs_type_void, ai_scripting_prefer_target, _hs_type_object_list, _hs_type_boolean); // ai_prefer_target
HS_FUNCTION_1(_hs_type_void, ai_scripting_teleport_to_starting_location_if_outside_bsp, _hs_type_ai); // ai_teleport_to_starting_location_if_outside_bsp
HS_FUNCTION_1(_hs_type_void, ai_scripting_renew, _hs_type_ai); // ai_renew
HS_FUNCTION_2(_hs_type_void, ai_scripting_force_active, _hs_type_ai, _hs_type_boolean); // ai_force_active
HS_FUNCTION_2(_hs_type_void, ai_scripting_force_active_by_unit, _hs_type_unit, _hs_type_boolean); // ai_force_active_by_unit
HS_FUNCTION_2(_hs_type_void, ai_scripting_playfight, _hs_type_ai, _hs_type_boolean); // ai_playfight
HS_FUNCTION_0(_hs_type_void, ai_scripting_reconnect); // ai_reconnect
HS_FUNCTION_2(_hs_type_void, ai_scripting_berserk, _hs_type_ai, _hs_type_boolean); // ai_berserk
HS_FUNCTION_2(_hs_type_void, ai_scripting_set_team, _hs_type_ai, _hs_type_enum_team); // ai_set_team
HS_FUNCTION_2(_hs_type_void, ai_scripting_allow_dormant, _hs_type_ai, _hs_type_boolean); // ai_allow_dormant
HS_FUNCTION_1(_hs_type_boolean, ai_scripting_is_attacking, _hs_type_ai); // ai_is_attacking
HS_FUNCTION_1(_hs_type_short_integer, ai_fighting_count, _hs_type_ai);
HS_FUNCTION_1(_hs_type_short_integer, ai_scripting_living_count, _hs_type_ai); // ai_living_count
HS_FUNCTION_1(_hs_type_real, ai_scripting_living_fraction, _hs_type_ai); // ai_living_fraction
HS_FUNCTION_1(_hs_type_real, ai_scripting_strength, _hs_type_ai); // ai_strength
HS_FUNCTION_1(_hs_type_short_integer, ai_scripting_swarm_count, _hs_type_ai); // ai_swarm_count
HS_FUNCTION_1(_hs_type_short_integer, ai_scripting_nonswarm_count, _hs_type_ai); // ai_nonswarm_count
HS_FUNCTION_1(_hs_type_object_list, object_list_from_ai_reference, _hs_type_ai); // ai_actors
HS_FUNCTION_2(_hs_type_boolean, ai_scripting_allegiance_broken, _hs_type_enum_team, _hs_type_enum_team); // ai_allegiance_broken
HS_FUNCTION_2(_hs_type_void, ai_scripting_set_orders, _hs_type_ai, _hs_type_ai_orders); // ai_set_orders
HS_FUNCTION_1(_hs_type_short_integer, ai_spawn_count, _hs_type_ai);
HS_FUNCTION_1(_hs_type_ai, object_get_ai, _hs_type_object);
HS_FUNCTION_2(_hs_type_boolean, ai_scripting_trigger_test, _hs_type_string, _hs_type_ai); // ai_trigger_test
HS_FUNCTION_0(_hs_type_boolean, ai_scripting_pathfinding_generate_all); // generate_pathfinding
HS_FUNCTION_0(_hs_type_void, ai_scripting_render_paths_all); // ai_render_paths_all
HS_FUNCTION_1(_hs_type_vehicle, ai_vehicle_get, _hs_type_ai);
HS_FUNCTION_1(_hs_type_vehicle, ai_vehicle_get_from_starting_location, _hs_type_ai);
HS_FUNCTION_3(_hs_type_boolean, ai_vehicle_reserve_seat, _hs_type_vehicle, _hs_type_string_id, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_boolean, ai_vehicle_reserve, _hs_type_vehicle, _hs_type_boolean);
HS_FUNCTION_3(_hs_type_void, ai_vehicle_enter, _hs_type_ai, _hs_type_unit, _hs_type_unit_seat_mapping);
HS_FUNCTION_2(_hs_type_void, ai_vehicle_enter2, _hs_type_ai, _hs_type_unit); // ai_vehicle_enter
HS_FUNCTION_3(_hs_type_void, ai_vehicle_enter_immediate, _hs_type_ai, _hs_type_unit, _hs_type_unit_seat_mapping);
HS_FUNCTION_2(_hs_type_void, ai_vehicle_enter_immediate2, _hs_type_ai, _hs_type_unit); // ai_vehicle_enter_immediate
HS_FUNCTION_1(_hs_type_short_integer, ai_enter_squad_vehicles, _hs_type_ai);
HS_FUNCTION_2(_hs_type_void, ai_scripting_exit_vehicle, _hs_type_ai, _hs_type_unit_seat_mapping); // ai_vehicle_exit
HS_FUNCTION_1(_hs_type_void, ai_scripting_exit_vehicle2, _hs_type_ai); // ai_vehicle_exit
HS_FUNCTION_1(_hs_type_boolean, ai_vehicle_overturned, _hs_type_vehicle); // vehicle_overturned
HS_FUNCTION_1(_hs_type_void, ai_vehicle_flip, _hs_type_vehicle); // vehicle_flip
HS_FUNCTION_1(_hs_type_short_integer, ai_scripting_combat_status, _hs_type_ai); // ai_combat_status
HS_FUNCTION_1(_hs_type_boolean, flock_start, _hs_type_string_id);
HS_FUNCTION_1(_hs_type_boolean, flock_stop, _hs_type_string_id);
HS_FUNCTION_1(_hs_type_boolean, ai_scripting_flock_create, _hs_type_string_id); // flock_create
HS_FUNCTION_1(_hs_type_boolean, ai_scripting_flock_delete, _hs_type_string_id); // flock_delete
HS_FUNCTION_0(_hs_type_void, ai_scripting_verify_tags); // ai_verify_tags
HS_FUNCTION_1(_hs_type_boolean, ai_scripting_wall_lean, _hs_type_ai); // ai_wall_lean
HS_FUNCTION_2(_hs_type_real, ai_play_line, _hs_type_ai, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_real, ai_play_line_at_player, _hs_type_ai, _hs_type_string_id);
HS_FUNCTION_2(_hs_type_real, ai_play_line_on_object, _hs_type_object, _hs_type_string_id);
HS_FUNCTION_3(_hs_type_boolean, ai_scene_start1, _hs_type_string_id, _hs_type_ai_command_script, _hs_type_ai); // ai_scene
HS_FUNCTION_4(_hs_type_boolean, ai_scene_start2, _hs_type_string_id, _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai); // ai_scene
HS_FUNCTION_2(_hs_type_void, ai_attach_cs, _hs_type_ai, _hs_type_ai_command_script); // cs_run_command_script
HS_FUNCTION_2(_hs_type_void, ai_queue_cs, _hs_type_ai, _hs_type_ai_command_script); // cs_queue_command_script
HS_FUNCTION_2(_hs_type_void, ai_stack_cs, _hs_type_ai, _hs_type_ai_command_script); // cs_stack_command_script
HS_FUNCTION_3(_hs_type_void, ai_attach_joint_cs2, _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai); // cs_run_joint_command_script
HS_FUNCTION_4(_hs_type_void, ai_attach_joint_cs3, _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai, _hs_type_ai); // cs_run_joint_command_script
HS_FUNCTION_2(_hs_type_boolean, cs_command_script_running, _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_2(_hs_type_boolean, cs_command_script_queued, _hs_type_ai, _hs_type_ai_command_script);
HS_FUNCTION_1(_hs_type_short_integer, cs_number_queued, _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_switch, _hs_type_string_id);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_switch_by_index, _hs_type_short_integer); // cs_switch_index
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_transfer_replace, _hs_type_ai); // cs_transfer
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_transfer_stack, _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_transfer_queue, _hs_type_ai);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_fly_to, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_fly_to2, _hs_type_point_ref, _hs_type_real); // cs_fly_to
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_fly_to_and_face, _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_fly_to_and_face2, _hs_type_point_ref, _hs_type_point_ref, _hs_type_real); // cs_fly_to_and_face
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_fly_by, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_fly_by2, _hs_type_point_ref, _hs_type_real); // cs_fly_by
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_go_to, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_go_to2, _hs_type_point_ref, _hs_type_real); // cs_go_to
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_go_by, _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_go_by2, _hs_type_point_ref, _hs_type_point_ref, _hs_type_real); // cs_go_by
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_go_to_and_face, _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_start_to, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_go_to_nearest, _hs_type_point_ref);
HS_FUNCTION_0(_hs_type_boolean, cs_moving);
HS_FUNCTION_2(_hs_type_void, cs_look, _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_1(_hs_type_void, cs_look_player, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_look_object, _hs_type_boolean, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, cs_aim, _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_1(_hs_type_void, cs_aim_player, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_aim_object, _hs_type_boolean, _hs_type_object);
HS_FUNCTION_2(_hs_type_void, cs_face, _hs_type_boolean, _hs_type_point_ref);
HS_FUNCTION_1(_hs_type_void, cs_face_player, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_face_object, _hs_type_boolean, _hs_type_object);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_move_in_direction, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_pause, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cs_shoot_at_target, _hs_type_boolean); // cs_shoot
HS_FUNCTION_2(_hs_type_void, cs_shoot_at_target2, _hs_type_boolean, _hs_type_object); // cs_shoot
HS_FUNCTION_2(_hs_type_void, cs_shoot_at_point, _hs_type_boolean, _hs_type_point_ref); // cs_shoot_point
HS_FUNCTION_1(_hs_type_void, cs_vehicle_speed, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_grenade, _hs_type_point_ref, _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_jump, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_jump_to_point, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_vocalize, _hs_type_short_integer);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_play_sound, _hs_type_sound);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_play_sound2, _hs_type_sound, _hs_type_real); // cs_play_sound
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_play_sound3, _hs_type_sound, _hs_type_real, _hs_type_real); // cs_play_sound
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_stop_sound, _hs_type_sound);
HS_FUNCTION_COMMAND_SCRIPT_4(_hs_type_void, cs_start_custom_animation, _hs_type_animation_graph, _hs_type_string_id, _hs_type_real, _hs_type_boolean); // cs_custom_animation
HS_FUNCTION_0(_hs_type_void, cs_stop_custom_animation);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_play_line, _hs_type_string_id);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_die, _hs_type_short_integer);
HS_FUNCTION_2(_hs_type_void, cs_teleport, _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_2(_hs_type_void, cs_animate, _hs_type_long_integer, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, cs_movement_mode, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, cs_crouch, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_crouch2, _hs_type_boolean, _hs_type_real); // cs_crouch
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_set_pathfinding_radius, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_go_to_vehicle, _hs_type_vehicle);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_set_behavior, _hs_type_ai_behavior);
HS_FUNCTION_COMMAND_SCRIPT_4(_hs_type_void, cs_formation, _hs_type_short_integer, _hs_type_ai, _hs_type_point_ref, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_1(_hs_type_void, cs_deploy_turret, _hs_type_point_ref);
HS_FUNCTION_COMMAND_SCRIPT_4(_hs_type_void, cs_approach, _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_4(_hs_type_void, cs_start_approach, _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_approach_player, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_3(_hs_type_void, cs_start_approach_player, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_COMMAND_SCRIPT_0(_hs_type_void, cs_approach_stop);
HS_FUNCTION_1(_hs_type_void, cs_ignore_obstacles, _hs_type_boolean);
HS_FUNCTION_2(_hs_type_void, cs_turn_sharpness, _hs_type_boolean, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cs_vehicle_speed_instantaneous, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cs_boost, _hs_type_boolean); // cs_vehicle_boost
HS_FUNCTION_1(_hs_type_void, cs_abort_on_alert, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_abort_on_damage, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_abort_on_combat_status, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, cs_enable_targeting, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_enable_looking, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_enable_moving, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_enable_dialogue, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_suppress_dialogue_global, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cs_set_style, _hs_type_style);
HS_FUNCTION_1(_hs_type_void, cs_force_combat_status, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, cs_enable_pathfinding_failsafe, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, director_script_camera, _hs_type_boolean); // camera_control
HS_FUNCTION_2(_hs_type_void, scripted_camera_set_absolute, _hs_type_cutscene_camera_point, _hs_type_short_integer); // camera_set
HS_FUNCTION_3(_hs_type_void, scripted_camera_set, _hs_type_cutscene_camera_point, _hs_type_short_integer, _hs_type_object); // camera_set_relative
HS_FUNCTION_2(_hs_type_void, scripted_camera_set_animation, _hs_type_animation_graph, _hs_type_string_id); // camera_set_animation
HS_FUNCTION_4(_hs_type_void, scripted_camera_set_animation_relative, _hs_type_animation_graph, _hs_type_string_id, _hs_type_unit, _hs_type_cutscene_flag); // camera_set_animation_relative
HS_FUNCTION_5(_hs_type_void, scripted_camera_predict_resources_at_frame, _hs_type_animation_graph, _hs_type_string_id, _hs_type_unit, _hs_type_cutscene_flag, _hs_type_long_integer); // camera_predict_resources_at_frame
HS_FUNCTION_1(_hs_type_void, scripted_camera_predict_resources_at_point, _hs_type_cutscene_camera_point); // camera_predict_resources_at_point
HS_FUNCTION_1(_hs_type_void, scripted_camera_set_first_person, _hs_type_unit); // camera_set_first_person
HS_FUNCTION_0(_hs_type_short_integer, scripted_camera_time_in_hs_ticks); // camera_time
HS_FUNCTION_2(_hs_type_void, scripted_camera_set_field_of_view, _hs_type_real, _hs_type_short_integer); // camera_set_field_of_view
HS_FUNCTION_2(_hs_type_void, scripted_camera_set_pan, _hs_type_cutscene_camera_point, _hs_type_short_integer); // camera_set_pan
HS_FUNCTION_7(_hs_type_void, scripted_camera_pan, _hs_type_cutscene_camera_point, _hs_type_cutscene_camera_point, _hs_type_short_integer, _hs_type_short_integer, _hs_type_real, _hs_type_short_integer, _hs_type_real); // camera_pan
HS_FUNCTION_0(_hs_type_void, director_save_camera); // debug_camera_save
HS_FUNCTION_0(_hs_type_void, director_load_camera); // debug_camera_load
HS_FUNCTION_1(_hs_type_void, director_save_camera_named, _hs_type_string); // debug_camera_save_name
HS_FUNCTION_1(_hs_type_void, director_load_camera_named, _hs_type_string); // debug_camera_load_name
HS_FUNCTION_1(_hs_type_void, director_debug_camera, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_enum_game_difficulty, game_difficulty_level_get_ignore_easy); // game_difficulty_get
HS_FUNCTION_0(_hs_type_enum_game_difficulty, game_difficulty_level_get); // game_difficulty_get_real
HS_FUNCTION_1(_hs_type_void, game_pvs_scripted_set_object, _hs_type_object); // pvs_set_object
HS_FUNCTION_1(_hs_type_void, game_pvs_scripted_set_camera_point, _hs_type_cutscene_camera_point); // pvs_set_camera
HS_FUNCTION_0(_hs_type_void, game_pvs_scripted_clear); // pvs_clear
HS_FUNCTION_0(_hs_type_void, player_control_unzoom_all); // players_unzoom_all
HS_FUNCTION_1(_hs_type_void, player_input_enable, _hs_type_boolean); // player_enable_input
HS_FUNCTION_1(_hs_type_void, player_input_mostly_inhibit, _hs_type_boolean); // player_disable_movement
HS_FUNCTION_0(_hs_type_boolean, player_flashlight_on);
HS_FUNCTION_0(_hs_type_boolean, player_active_camouflage_on);
HS_FUNCTION_1(_hs_type_boolean, scripted_player_control_set_camera_control, _hs_type_boolean); // player_camera_control
HS_FUNCTION_0(_hs_type_void, player_control_action_test_reset); // player_action_test_reset
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_jump); // player_action_test_jump
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_primary_trigger); // player_action_test_primary_trigger
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_grenade_trigger); // player_action_test_grenade_trigger
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_vision_trigger); // player_action_test_vision_trigger
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_zoom); // player_action_test_zoom
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_rotate_weapons); // player_action_test_rotate_weapons
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_rotate_grenades); // player_action_test_rotate_grenades
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_melee); // player_action_test_melee
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_action); // player_action_test_action
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_accept); // player_action_test_accept
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_cancel); // player_action_test_cancel
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_look_relative_up); // player_action_test_look_relative_up
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_look_relative_down); // player_action_test_look_relative_down
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_look_relative_left); // player_action_test_look_relative_left
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_look_relative_right); // player_action_test_look_relative_right
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_look_relative_all_directions); // player_action_test_look_relative_all_directions
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_move_relative_all_directions); // player_action_test_move_relative_all_directions
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_start); // player_action_test_start
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_back); // player_action_test_back
HS_FUNCTION_0(_hs_type_boolean, player0_looking_up);
HS_FUNCTION_0(_hs_type_boolean, player0_looking_down);
HS_FUNCTION_0(_hs_type_void, player_control_action_test_look_up_begin); // player_action_test_look_up_begin
HS_FUNCTION_0(_hs_type_void, player_control_action_test_look_down_begin); // player_action_test_look_down_begin
HS_FUNCTION_0(_hs_type_void, player_control_action_test_look_pitch_end); // player_action_test_look_pitch_end
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_lookstick_forward); // player_action_test_lookstick_forward
HS_FUNCTION_0(_hs_type_boolean, player_control_action_test_lookstick_backward); // player_action_test_lookstick_backward
HS_FUNCTION_2(_hs_type_void, test_player_teleport, _hs_type_long_integer, _hs_type_long_integer); // debug_teleport_player
HS_FUNCTION_0(_hs_type_void, main_reset_map); // map_reset
HS_FUNCTION_1(_hs_type_void, main_switch_structure_bsp, _hs_type_short_integer); // switch_bsp
HS_FUNCTION_1(_hs_type_void, main_switch_structure_bsp_alias, _hs_type_structure_bsp); // switch_bsp_by_name
HS_FUNCTION_0(_hs_type_short_integer, global_structure_bsp_index_get); // structure_bsp_index
HS_FUNCTION_1(_hs_type_void, main_crash, _hs_type_string); // crash
HS_FUNCTION_0(_hs_type_void, main_print_version); // version
HS_FUNCTION_3(_hs_type_void, movie_record, _hs_type_short_integer, _hs_type_long_integer, _hs_type_short_integer); // record_movie
HS_FUNCTION_5(_hs_type_void, movie_record_distributed, _hs_type_short_integer, _hs_type_long_integer, _hs_type_short_integer, _hs_type_long_integer, _hs_type_long_integer); // record_movie_distributed
HS_FUNCTION_1(_hs_type_void, screenshot_single, _hs_type_string); // screenshot
HS_FUNCTION_2(_hs_type_void, screenshot_multiple, _hs_type_short_integer, _hs_type_string); // screenshot_big
HS_FUNCTION_2(_hs_type_void, screenshot_jittered, _hs_type_short_integer, _hs_type_string); // screenshot_big_jittered
HS_FUNCTION_1(_hs_type_void, screenshot_cubemap, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, main_menu_launch); // main_menu
HS_FUNCTION_0(_hs_type_void, main_halt_and_display_errors); // main_halt
HS_FUNCTION_1(_hs_type_void, main_game_launch_legacy, _hs_type_string); // map_name
HS_FUNCTION_1(_hs_type_void, main_game_launch_set_multiplayer_variant, _hs_type_string); // game_multiplayer
HS_FUNCTION_1(_hs_type_void, main_game_launch_set_multiplayer_splitscreen_count, _hs_type_long_integer); // game_splitscreen
HS_FUNCTION_1(_hs_type_void, main_game_launch_set_difficulty, _hs_type_enum_game_difficulty); // game_difficulty
HS_FUNCTION_1(_hs_type_void, main_game_launch_set_coop_player_count, _hs_type_long_integer); // game_coop_players
HS_FUNCTION_1(_hs_type_void, main_game_launch_set_initial_structure_bsp_index, _hs_type_long_integer); // game_initial_bsp
HS_FUNCTION_1(_hs_type_void, main_game_launch_set_tick_rate, _hs_type_long_integer); // game_tick_rate
HS_FUNCTION_1(_hs_type_void, main_game_launch, _hs_type_string); // game_start
HS_FUNCTION_3(_hs_type_void, game_time_set_rate_scale, _hs_type_real, _hs_type_real, _hs_type_real); // game_rate
HS_FUNCTION_0(_hs_type_void, sound_cache_flush);
HS_FUNCTION_0(_hs_type_void, font_cache_flush);
HS_FUNCTION_0(_hs_type_void, debug_dump_memory); // debug_memory
HS_FUNCTION_0(_hs_type_void, debug_dump_memory_by_file); // debug_memory_by_file
HS_FUNCTION_1(_hs_type_void, debug_dump_memory_for_file, _hs_type_string); // debug_memory_for_file
HS_FUNCTION_1(_hs_type_void, collision_log_enable, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, damage_control_get, _hs_type_string);
HS_FUNCTION_2(_hs_type_void, damage_control_set, _hs_type_string, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, ai_profile_change_render_spray); // ai_lines
HS_FUNCTION_0(_hs_type_void, ai_debug_sound_point_set);
HS_FUNCTION_1(_hs_type_void, ai_scripting_break_on_vocalization, _hs_type_string_id); // ai_dialogue_break_on_vocalization
HS_FUNCTION_4(_hs_type_void, scripted_player_effect_screen_fade_in, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer); // fade_in
HS_FUNCTION_4(_hs_type_void, scripted_player_effect_screen_fade_out, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer); // fade_out
HS_FUNCTION_0(_hs_type_void, cinematic_start);
HS_FUNCTION_0(_hs_type_void, cinematic_stop);
HS_FUNCTION_0(_hs_type_void, cinematic_skip_start); // cinematic_skip_start_internal
HS_FUNCTION_0(_hs_type_void, cinematic_skip_stop); // cinematic_skip_stop_internal
HS_FUNCTION_1(_hs_type_void, cinematic_show_letterbox, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cinematic_show_letterbox_immediate, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, cinematic_set_title, _hs_type_cutscene_title);
HS_FUNCTION_2(_hs_type_void, cinematic_set_title_delayed, _hs_type_cutscene_title, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, cinematic_scripting_suppress_bsp_object_creation, _hs_type_boolean); // cinematic_suppress_bsp_object_creation
HS_FUNCTION_2(_hs_type_void, hs_subtitle, _hs_type_string_id, _hs_type_real); // cinematic_subtitle
HS_FUNCTION_0(_hs_type_void, attract_mode_start);
HS_FUNCTION_1(_hs_type_void, attract_mode_set_countdown_length, _hs_type_long_integer); // attract_mode_set_seconds
HS_FUNCTION_0(_hs_type_void, game_won);
HS_FUNCTION_1(_hs_type_void, game_lost, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, main_revert_map_scripting); // game_revert
HS_FUNCTION_0(_hs_type_boolean, game_is_cooperative);
HS_FUNCTION_0(_hs_type_boolean, game_is_playtest);
HS_FUNCTION_1(_hs_type_void, game_can_use_flashlights_set, _hs_type_boolean); // game_can_use_flashlights
HS_FUNCTION_0(_hs_type_void, main_save_and_exit_campaign); // game_save_and_quit
HS_FUNCTION_0(_hs_type_void, main_save_map); // game_save_unsafe
HS_FUNCTION_2(_hs_type_void, game_engine_debug_spawning, _hs_type_string, _hs_type_boolean); // debug_spawning
HS_FUNCTION_1(_hs_type_void, game_engine_king_set_hill, _hs_type_long_integer); // king_set_hill
HS_FUNCTION_0(_hs_type_void, main_load_core); // core_load
HS_FUNCTION_1(_hs_type_void, main_load_core_name, _hs_type_string); // core_load_name
HS_FUNCTION_0(_hs_type_void, main_save_core); // core_save
HS_FUNCTION_1(_hs_type_void, main_save_core_name, _hs_type_string); // core_save_name
HS_FUNCTION_0(_hs_type_void, main_game_load_from_core); // core_load_game
HS_FUNCTION_1(_hs_type_void, main_game_load_from_core_name, _hs_type_string); // core_load_game_name
HS_FUNCTION_1(_hs_type_void, game_state_toggle_periodic_uploading_to_debug_server, _hs_type_boolean); // core_regular_upload_to_debug_server
HS_FUNCTION_1(_hs_type_void, game_state_set_test_options, _hs_type_string); // core_set_upload_option
HS_FUNCTION_0(_hs_type_boolean, game_safe_to_save);
HS_FUNCTION_0(_hs_type_boolean, game_safe_to_speak);
HS_FUNCTION_0(_hs_type_boolean, game_all_quiet);
HS_FUNCTION_0(_hs_type_void, game_save_safe); // game_save
HS_FUNCTION_0(_hs_type_void, game_save_cancel);
HS_FUNCTION_0(_hs_type_void, game_save_no_timeout);
HS_FUNCTION_0(_hs_type_void, game_save_immediate);
HS_FUNCTION_0(_hs_type_boolean, game_saving);
HS_FUNCTION_0(_hs_type_boolean, game_state_reverted); // game_reverted
HS_FUNCTION_8(_hs_type_void, scripted_sound_set_tag_parameter_unsafe, _hs_type_string, _hs_type_string, _hs_type_long_integer, _hs_type_long_integer, _hs_type_long_integer, _hs_type_real, _hs_type_real, _hs_type_real); // sound_set_tag_parameter_unsafe
HS_FUNCTION_1(_hs_type_void, scripted_sound_predict, _hs_type_sound); // sound_impulse_predict
HS_FUNCTION_4(_hs_type_void, scripted_sound_trigger, _hs_type_sound, _hs_type_object, _hs_type_real, _hs_type_long_integer); // sound_impulse_trigger
HS_FUNCTION_3(_hs_type_void, scripted_sound_new, _hs_type_sound, _hs_type_object, _hs_type_real); // sound_impulse_start
HS_FUNCTION_5(_hs_type_void, scripted_sound_new_cutscene, _hs_type_sound, _hs_type_object, _hs_type_real, _hs_type_real, _hs_type_real); // sound_impulse_start_cinematic
HS_FUNCTION_4(_hs_type_void, scripted_sound_new_with_effect, _hs_type_sound, _hs_type_object, _hs_type_real, _hs_type_string_id); // sound_impulse_start_effect
HS_FUNCTION_1(_hs_type_long_integer, scripted_sound_time_legacy_do_not_use, _hs_type_sound); // sound_impulse_time
HS_FUNCTION_2(_hs_type_long_integer, scripted_sound_time_explicit_hs_ticks, _hs_type_sound, _hs_type_long_integer); // sound_impulse_time
HS_FUNCTION_1(_hs_type_long_integer, scripted_sound_language_time_explicit_hs_ticks, _hs_type_sound); // sound_impulse_language_time
HS_FUNCTION_1(_hs_type_void, scripted_sound_stop, _hs_type_sound); // sound_impulse_stop
HS_FUNCTION_3(_hs_type_void, scripted_sound_new_3d, _hs_type_sound, _hs_type_real, _hs_type_real); // sound_impulse_start_3d
HS_FUNCTION_1(_hs_type_void, scripted_foley_predict, _hs_type_looping_sound); // sound_looping_predict
HS_FUNCTION_3(_hs_type_void, scripted_looping_sound_start, _hs_type_looping_sound, _hs_type_object, _hs_type_real); // sound_looping_start
HS_FUNCTION_1(_hs_type_void, scripted_looping_sound_stop, _hs_type_looping_sound); // sound_looping_stop
HS_FUNCTION_1(_hs_type_void, scripted_looping_sound_stop_immediately, _hs_type_looping_sound); // sound_looping_stop_immediately
HS_FUNCTION_2(_hs_type_void, scripted_looping_sound_set_scale, _hs_type_looping_sound, _hs_type_real); // sound_looping_set_scale
HS_FUNCTION_2(_hs_type_void, scripted_looping_sound_set_alternate, _hs_type_looping_sound, _hs_type_boolean); // sound_looping_set_alternate
HS_FUNCTION_0(_hs_type_void, scripting_looping_sound_spam); // sound_loop_spam
HS_FUNCTION_2(_hs_type_void, sound_classes_show_in_channel_debug, _hs_type_string, _hs_type_boolean); // sound_class_show_channel
HS_FUNCTION_2(_hs_type_void, sound_classes_debug_sound_start, _hs_type_string, _hs_type_boolean); // sound_class_debug_sound_start
HS_FUNCTION_2(_hs_type_void, debug_sound_classes_enable, _hs_type_string, _hs_type_boolean); // debug_sounds_enable
HS_FUNCTION_3(_hs_type_void, scripting_sound_class_set_gain, _hs_type_string, _hs_type_real, _hs_type_short_integer); // sound_class_set_gain
HS_FUNCTION_3(_hs_type_void, scripting_sound_class_set_gain_db, _hs_type_string, _hs_type_real, _hs_type_short_integer); // sound_class_set_gain_db
HS_FUNCTION_2(_hs_type_void, scripting_sound_class_enable_ducker, _hs_type_string, _hs_type_boolean); // sound_class_enable_ducker
HS_FUNCTION_2(_hs_type_void, platform_sound_set_debug_sound_environment_parameter, _hs_type_long_integer, _hs_type_real); // debug_sound_environment_parameter
HS_FUNCTION_2(_hs_type_void, scripted_game_sound_player_effects_set_global_effect, _hs_type_string_id, _hs_type_real); // sound_set_global_effect
HS_FUNCTION_2(_hs_type_void, scripted_game_sound_player_effects_set_global_effect_scale, _hs_type_string_id, _hs_type_real); // sound_set_global_effect_scale
HS_FUNCTION_1(_hs_type_void, sound_set_trace_callback_level, _hs_type_long_integer);
HS_FUNCTION_0(_hs_type_void, sound_dump_miles_debug);
HS_FUNCTION_2(_hs_type_void, vehicle_hover, _hs_type_vehicle, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_long_integer, vehicle_count_bipeds_killed, _hs_type_vehicle);
HS_FUNCTION_1(_hs_type_void, biped_ragdoll, _hs_type_unit);
HS_FUNCTION_2(_hs_type_void, scripted_hud_set_fade, _hs_type_real, _hs_type_real); // hud_cinematic_fade
HS_FUNCTION_1(_hs_type_boolean, scripted_show_hud, _hs_type_boolean); // show_hud
HS_FUNCTION_1(_hs_type_boolean, scripted_show_hud_help_text, _hs_type_boolean); // show_hud_help_text
HS_FUNCTION_1(_hs_type_boolean, scripted_show_hud_messages, _hs_type_boolean); // show_hud_messages
HS_FUNCTION_1(_hs_type_void, player_training_show_scripted_training_text, _hs_type_boolean); // hud_show_training_text
HS_FUNCTION_1(_hs_type_void, player_training_set_scripted_training_text, _hs_type_string_id); // hud_set_training_text
HS_FUNCTION_1(_hs_type_void, player_training_enable_scripted, _hs_type_boolean); // hud_enable_training
HS_FUNCTION_0(_hs_type_void, player_training_activate_flashlight);
HS_FUNCTION_0(_hs_type_void, player_training_activate_crouch);
HS_FUNCTION_0(_hs_type_void, player_training_activate_stealth);
HS_FUNCTION_4(_hs_type_void, hud_unit_activate_nav_point_with_flag, _hs_type_navpoint, _hs_type_unit, _hs_type_cutscene_flag, _hs_type_real); // activate_nav_point_flag
HS_FUNCTION_4(_hs_type_void, hud_unit_activate_nav_point_with_object, _hs_type_navpoint, _hs_type_unit, _hs_type_object, _hs_type_real); // activate_nav_point_object
HS_FUNCTION_4(_hs_type_void, hud_activate_team_nav_point_with_flag, _hs_type_navpoint, _hs_type_enum_team, _hs_type_cutscene_flag, _hs_type_real); // activate_team_nav_point_flag
HS_FUNCTION_4(_hs_type_void, hud_activate_team_nav_point_with_object, _hs_type_navpoint, _hs_type_enum_team, _hs_type_object, _hs_type_real); // activate_team_nav_point_object
HS_FUNCTION_2(_hs_type_void, hud_unit_deactivate_nav_point_with_flag, _hs_type_unit, _hs_type_cutscene_flag); // deactivate_nav_point_flag
HS_FUNCTION_2(_hs_type_void, hud_unit_deactivate_nav_point_with_object, _hs_type_unit, _hs_type_object); // deactivate_nav_point_object
HS_FUNCTION_2(_hs_type_void, hud_deactivate_team_nav_point_with_flag, _hs_type_enum_team, _hs_type_cutscene_flag); // deactivate_team_nav_point_flag
HS_FUNCTION_2(_hs_type_void, hud_deactivate_team_nav_point_with_object, _hs_type_enum_team, _hs_type_object); // deactivate_team_nav_point_object
HS_FUNCTION_0(_hs_type_void, terminal_clear); // cls
HS_FUNCTION_1(_hs_type_void, errors_overflow_suppression_enable, _hs_type_boolean); // error_overflow_suppression
HS_FUNCTION_3(_hs_type_void, scripted_player_effect_set_translation, _hs_type_real, _hs_type_real, _hs_type_real); // player_effect_set_max_translation
HS_FUNCTION_3(_hs_type_void, scripted_player_effect_set_rotation, _hs_type_real, _hs_type_real, _hs_type_real); // player_effect_set_max_rotation
HS_FUNCTION_2(_hs_type_void, scripted_player_effect_set_rumble, _hs_type_real, _hs_type_real); // player_effect_set_max_vibration
HS_FUNCTION_2(_hs_type_void, scripted_player_effect_start, _hs_type_real, _hs_type_real); // player_effect_start
HS_FUNCTION_1(_hs_type_void, scripted_player_effect_stop, _hs_type_real); // player_effect_stop
HS_FUNCTION_1(_hs_type_void, scripted_time_code_show, _hs_type_boolean); // time_code_show
HS_FUNCTION_1(_hs_type_void, scripted_time_code_start, _hs_type_boolean); // time_code_start
HS_FUNCTION_0(_hs_type_void, scripted_time_code_reset); // time_code_reset
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_shaders_include, _hs_type_string); // rasterizer_profile_include
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_shaders_include_all); // rasterizer_profile_include_all
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_shaders_include_all_except, _hs_type_string); // rasterizer_profile_include_all_except
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_shaders_exclude, _hs_type_string); // rasterizer_profile_exclude
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_shaders_exclude_all); // rasterizer_profile_exclude_all
HS_FUNCTION_1(_hs_type_void, rasterizer_profile_shaders_exclude_all_except, _hs_type_string); // rasterizer_profile_exclude_all_except
HS_FUNCTION_1(_hs_type_void, rasterizer_debug_display_bitmap, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, rasterizer_decals_flush);
HS_FUNCTION_0(_hs_type_void, rasterizer_lens_flares_clear_for_frame);
HS_FUNCTION_3(_hs_type_void, rasterizer_test_screen_set, _hs_type_long_integer, _hs_type_real, _hs_type_real); // rasterizer_test_screen
HS_FUNCTION_5(_hs_type_void, rasterizer_test_screen_supablur_set, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real); // rasterizer_test_screen_supablur
HS_FUNCTION_0(_hs_type_void, rasterizer_test_screen_off);
HS_FUNCTION_2(_hs_type_void, rasterizer_f2, _hs_type_real, _hs_type_real);
HS_FUNCTION_3(_hs_type_void, rasterizer_f3, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_f4, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_5(_hs_type_void, rasterizer_f5, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_6(_hs_type_void, rasterizer_f6, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_decal_depth_bias, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_decal_depth_bias_slope_scale, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_hud_ten_foot, _hs_type_short_integer);
HS_FUNCTION_1(_hs_type_void, rasterizer_blur, _hs_type_short_integer);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_model_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_structure_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_structure_instanced_geometry_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_sky_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_model_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_decal_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_4(_hs_type_void, rasterizer_solid_decorator_sprite_color, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, rasterizer_script_screen_effect_set_value, _hs_type_short_integer, _hs_type_real); // script_screen_effect_set_value
HS_FUNCTION_1(_hs_type_void, rasterizer_screen_effect_start, _hs_type_boolean); // cinematic_screen_effect_start
HS_FUNCTION_7(_hs_type_void, rasterizer_screen_effect_set_depth_of_field, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real); // cinematic_screen_effect_set_depth_of_field
HS_FUNCTION_1(_hs_type_void, rasterizer_screen_effect_set_crossfade, _hs_type_real); // cinematic_screen_effect_set_crossfade
HS_FUNCTION_2(_hs_type_void, rasterizer_screen_effect_set_crossfade2, _hs_type_real, _hs_type_real); // cinematic_screen_effect_set_crossfade2
HS_FUNCTION_0(_hs_type_void, rasterizer_screen_effect_stop); // cinematic_screen_effect_stop
HS_FUNCTION_1(_hs_type_void, rasterizer_set_near_clip_distance, _hs_type_real); // cinematic_set_near_clip_distance
HS_FUNCTION_1(_hs_type_void, rasterizer_set_far_clip_distance, _hs_type_real); // cinematic_set_far_clip_distance
HS_FUNCTION_3(_hs_type_void, rasterizer_set_cinematic_environment_map_attenuation, _hs_type_real, _hs_type_real, _hs_type_real); // cinematic_set_environment_map_attenuation
HS_FUNCTION_1(_hs_type_void, rasterizer_set_cinematic_environment_map_bitmap, _hs_type_bitmap); // cinematic_set_environment_map_bitmap
HS_FUNCTION_0(_hs_type_void, rasterizer_reset_cinematic_environment_map_bitmap); // cinematic_reset_environment_map_bitmap
HS_FUNCTION_8(_hs_type_void, rasterizer_set_cinematic_environment_map_tint, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real); // cinematic_set_environment_map_tint
HS_FUNCTION_0(_hs_type_void, rasterizer_reset_cinematic_environment_map_tint); // cinematic_reset_environment_map_tint
HS_FUNCTION_3(_hs_type_void, rasterizer_set_cinematic_layer, _hs_type_long_integer, _hs_type_real, _hs_type_real); // cinematic_layer
HS_FUNCTION_2(_hs_type_void, rasterizer_dynamic_reflect_set_state, _hs_type_boolean, _hs_type_boolean); // cinematic_dynamic_reflections
HS_FUNCTION_6(_hs_type_void, player_profile_create_from_command_line, _hs_type_string, _hs_type_short_integer, _hs_type_short_integer, _hs_type_boolean, _hs_type_boolean, _hs_type_boolean); // player_profile_create
HS_FUNCTION_1(_hs_type_void, player_profile_create_and_corrupt_from_command_line, _hs_type_string); // player_profile_create_corrupt
HS_FUNCTION_0(_hs_type_void, user_interface_controller_hack_invert_look_all_controllers); // controller_invert_look
HS_FUNCTION_1(_hs_type_void, user_interface_controller_hack_look_speed_all_controllers, _hs_type_short_integer); // controller_look_speed
HS_FUNCTION_1(_hs_type_void, player0_controller_set_look_invert, _hs_type_boolean); // controller_set_look_invert
HS_FUNCTION_0(_hs_type_boolean, player0_controller_get_look_invert); // controller_get_look_invert
HS_FUNCTION_1(_hs_type_void, user_interface_controller_unlock_all_single_player_levels, _hs_type_short_integer); // controller_unlock_solo_levels
HS_FUNCTION_1(_hs_type_long_integer, hs_user_interface_controller_get_last_level_played, _hs_type_short_integer); // user_interface_controller_get_last_level_played
HS_FUNCTION_0(_hs_type_void, debug_user_interface_load_main_menu); // ui_debug_load_main_menu
HS_FUNCTION_1(_hs_type_void, debug_enable_text_bounds, _hs_type_boolean); // ui_debug_text_bounds
HS_FUNCTION_1(_hs_type_void, debug_render_title_safe_bounds, _hs_type_boolean); // ui_debug_show_title_safe_bounds
HS_FUNCTION_1(_hs_type_void, set_debug_frame_element_bounds, _hs_type_boolean); // ui_debug_element_bounds
HS_FUNCTION_1(_hs_type_void, user_interface_test_screen, _hs_type_string); // ui_debug_screen_tag
HS_FUNCTION_0(_hs_type_void, user_interface_test_transition_out_console_screen); // ui_transition_out_console_window
HS_FUNCTION_1(_hs_type_void, user_interface_debug_set_display_screen_tag_path, _hs_type_boolean); // ui_debug_show_screen_tag_path
HS_FUNCTION_1(_hs_type_void, user_interface_debug_show_current_screen_tag, _hs_type_string); // ui_debug_show_current_screen_tag
HS_FUNCTION_1(_hs_type_void, user_interface_set_beta_version, _hs_type_boolean); // ui_set_beta
HS_FUNCTION_1(_hs_type_void, user_interface_memory_dump, _hs_type_string); // ui_memory_dump
HS_FUNCTION_1(_hs_type_void, hs_user_interface_set_automation_mode, _hs_type_string); // ui_set_automation_mode
HS_FUNCTION_2(_hs_type_void, user_interface_set_automation_variant_type_and_map, _hs_type_short_integer, _hs_type_long_integer); // ui_set_automation_variant_type_and_map
HS_FUNCTION_1(_hs_type_void, user_interface_set_automation_desired_local_user_count, _hs_type_short_integer); // ui_set_automation_desired_local_user_count
HS_FUNCTION_1(_hs_type_void, user_interface_set_automation_desired_desired_network_game_player_count, _hs_type_short_integer); // ui_set_automation_desired_desired_network_game_player_count
HS_FUNCTION_1(_hs_type_void, user_interface_set_automation_desired_network_game_length_seconds, _hs_type_long_integer); // ui_set_automation_desired_network_game_length_seconds
HS_FUNCTION_1(_hs_type_void, user_interface_set_automation_desired_network_session_name, _hs_type_string); // ui_set_automation_desired_network_session_name
HS_FUNCTION_2(_hs_type_void, user_interface_set_automation_desired_controller_team, _hs_type_short_integer, _hs_type_short_integer); // ui_set_automation_desired_controller_team
HS_FUNCTION_3(_hs_type_void, user_interface_set_automation_desired_controller_player_profile, _hs_type_short_integer, _hs_type_string, _hs_type_string); // ui_set_automation_desired_controller_player_profile
HS_FUNCTION_0(_hs_type_void, user_interface_objectives_clear); // objectives_clear
HS_FUNCTION_1(_hs_type_void, user_interface_objectives_show_up_to, _hs_type_long_integer); // objectives_show_up_to
HS_FUNCTION_1(_hs_type_void, user_interface_objectives_finish_up_to, _hs_type_long_integer); // objectives_finish_up_to
HS_FUNCTION_1(_hs_type_void, input_feedback_suppress, _hs_type_boolean); // input_suppress_vibration
HS_FUNCTION_0(_hs_type_void, remote_camera_force_update); // update_remote_camera
HS_FUNCTION_1(_hs_type_void, network_status_filter, _hs_type_string); // net_status_filter
HS_FUNCTION_0(_hs_type_void, network_simulation_reset); // net_sim_reset
HS_FUNCTION_0(_hs_type_void, network_simulation_start_latency_spike); // net_sim_spike_now
HS_FUNCTION_0(_hs_type_void, network_simulation_start_loss_spike); // net_sim_dropspike_now
HS_FUNCTION_0(_hs_type_void, network_test_ping); // net_test_ping
HS_FUNCTION_0(_hs_type_void, network_test_channels_loopback); // net_test_channel_loopback
HS_FUNCTION_0(_hs_type_void, network_test_channels_delete); // net_test_channel_delete
HS_FUNCTION_0(_hs_type_void, network_test_leave_squad); // net_test_leave_squad
HS_FUNCTION_1(_hs_type_void, network_test_host_handoff, _hs_type_long_integer); // net_test_delegate_host
HS_FUNCTION_1(_hs_type_void, network_test_delegate_leadership, _hs_type_long_integer); // net_test_delegate_leader
HS_FUNCTION_1(_hs_type_void, network_test_set_map_name, _hs_type_string); // net_test_map_name
HS_FUNCTION_1(_hs_type_void, network_test_set_campaign_difficulty, _hs_type_short_integer); // net_test_campaign_difficulty
HS_FUNCTION_1(_hs_type_void, network_test_set_player_color, _hs_type_long_integer); // net_test_player_color
HS_FUNCTION_0(_hs_type_void, network_test_reset_objects); // net_test_reset_objects
HS_FUNCTION_0(_hs_type_void, simulation_fatal_error); // net_test_fatal_error
HS_FUNCTION_1(_hs_type_void, network_set_machine_name_ascii, _hs_type_string); // net_set_machine_name
HS_FUNCTION_2(_hs_type_void, network_event_set_display_level_by_name, _hs_type_string, _hs_type_enum_network_event); // net_event_display_category
HS_FUNCTION_2(_hs_type_void, network_event_set_log_level_by_name, _hs_type_string, _hs_type_enum_network_event); // net_event_log_category
HS_FUNCTION_1(_hs_type_void, network_event_dump_categories, _hs_type_string); // net_event_list_categories
HS_FUNCTION_1(_hs_type_void, play_bink_movie, _hs_type_string);
HS_FUNCTION_0(_hs_type_void, play_credits_movie); // play_credits
HS_FUNCTION_0(_hs_type_boolean, bink_playback_done); // bink_done
HS_FUNCTION_1(_hs_type_void, platform_sound_set_global_doppler_factor, _hs_type_real); // set_global_doppler_factor
HS_FUNCTION_2(_hs_type_void, platform_sound_set_global_mixbin_headroom, _hs_type_long_integer, _hs_type_long_integer); // set_global_mixbin_headroom
HS_FUNCTION_2(_hs_type_void, platform_sound_set_sound_environment_source_parameter, _hs_type_long_integer, _hs_type_real); // debug_sound_environment_source_parameter
HS_FUNCTION_1(_hs_type_void, data_mine_set_mission_segment, _hs_type_string);
HS_FUNCTION_2(_hs_type_void, error_enable_display_by_string, _hs_type_string, _hs_type_boolean); // error_enable
HS_FUNCTION_2(_hs_type_void, render_layer_enable, _hs_type_string, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, render_layer_enable_all, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_overdraw_z); // rasterizer_overdraw_z
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_overdraw); // rasterizer_overdraw
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_layers_overdraw_z); // rasterizer_layers_overdraw_z
HS_FUNCTION_0(_hs_type_void, rasterizer_profile_layers_overdraw); // rasterizer_layers_overdraw
HS_FUNCTION_5(_hs_type_void, test_memory_allocators, _hs_type_long_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_long_integer);
HS_FUNCTION_6(_hs_type_void, test_memory_allocators_dump_to_file, _hs_type_long_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_short_integer, _hs_type_long_integer, _hs_type_string); // test_memory_allocators
void test_display_video_standard_evaluate(short function_index, long thread_index, bool initialize)
{
	hs_return(thread_index, 0);
}
HS_FUNCTION_1(_hs_type_void, test_xcr_monkey_enable, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, network_webstats_disable, _hs_type_boolean); // webstats_disable
HS_FUNCTION_1(_hs_type_void, network_webstats_test_submit, _hs_type_string); // webstats_test_submit
HS_FUNCTION_1(_hs_type_void, netdebug_prefer_internet, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_disable_lightmap_shadows, _hs_type_boolean); // script_temporary_disable_lightmap_shadows
HS_FUNCTION_2(_hs_type_void, editor_scripted_flag_new_at_camera, _hs_type_string, _hs_type_string); // flag_new
HS_FUNCTION_2(_hs_type_void, editor_scripted_flag_new_at_look_at_point, _hs_type_string, _hs_type_string); // flag_new_at_look
HS_FUNCTION_0(_hs_type_void, editor_flags_clear); // flags_clear
HS_FUNCTION_0(_hs_type_void, editor_flags_dump_default); // flags_save
HS_FUNCTION_1(_hs_type_void, editor_flags_dump, _hs_type_string); // flags_save_filtered
HS_FUNCTION_1(_hs_type_void, editor_flags_dump_named, _hs_type_string); // flags_save_named
HS_FUNCTION_2(_hs_type_void, editor_flags_dump_named_filtered, _hs_type_string, _hs_type_string); // flags_save_named_filtered
HS_FUNCTION_1(_hs_type_void, editor_set_default_flag_name, _hs_type_string); // flags_default_name
HS_FUNCTION_1(_hs_type_void, editor_set_default_flag_description, _hs_type_string); // flags_default_comment
HS_FUNCTION_1(_hs_type_void, editor_set_flag_filter_string, _hs_type_string); // flags_set_filter
HS_FUNCTION_0(_hs_type_void, editor_flags_export_default); // flags_export
HS_FUNCTION_1(_hs_type_void, editor_flags_export, _hs_type_string); // flags_export_filtered
HS_FUNCTION_1(_hs_type_void, editor_flags_export_named, _hs_type_string); // flags_export_named
HS_FUNCTION_2(_hs_type_void, editor_flags_export_named_filtered, _hs_type_string, _hs_type_string); // flags_export_named_filtered
HS_FUNCTION_1(_hs_type_void, create_and_upload_bug_files, _hs_type_string); // bug_now
HS_FUNCTION_1(_hs_type_void, create_and_upload_bug_files_no_minidump, _hs_type_string); // bug_now_lite
HS_FUNCTION_1(_hs_type_void, create_and_upload_bug_files_auto_name, _hs_type_boolean); // bug_now_auto
HS_FUNCTION_2(_hs_type_object_list, object_list_children_by_definition, _hs_type_object, _hs_type_object_definition); // object_list_children
HS_FUNCTION_2(_hs_type_void, voice_set_outgoing_channel_count, _hs_type_long_integer, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_void, voice_set_voice_repeater_peer_index, _hs_type_long_integer);
HS_FUNCTION_3(_hs_type_long_integer, hs_interpolator_start, _hs_type_string_id, _hs_type_real, _hs_type_real); // interpolator_start
HS_FUNCTION_3(_hs_type_long_integer, hs_interpolator_start_smooth, _hs_type_string_id, _hs_type_real, _hs_type_real); // interpolator_start_smooth
HS_FUNCTION_1(_hs_type_long_integer, hs_interpolator_stop, _hs_type_string_id); // interpolator_stop
HS_FUNCTION_1(_hs_type_long_integer, hs_interpolator_restart, _hs_type_string_id); // interpolator_restart
HS_FUNCTION_1(_hs_type_boolean, hs_interpolator_is_active, _hs_type_string_id); // interpolator_is_active
HS_FUNCTION_1(_hs_type_boolean, hs_interpolator_is_finished, _hs_type_string_id); // interpolator_is_finished
HS_FUNCTION_2(_hs_type_long_integer, hs_interpolator_set_current_value, _hs_type_string_id, _hs_type_real); // interpolator_set_current_value
HS_FUNCTION_2(_hs_type_real, hs_interpolator_get_current_value, _hs_type_string_id, _hs_type_boolean); // interpolator_get_current_value
HS_FUNCTION_2(_hs_type_real, hs_interpolator_get_start_value, _hs_type_string_id, _hs_type_boolean); // interpolator_get_start_value
HS_FUNCTION_2(_hs_type_real, hs_interpolator_get_final_value, _hs_type_string_id, _hs_type_boolean); // interpolator_get_final_value
HS_FUNCTION_1(_hs_type_real, hs_interpolator_get_current_phase, _hs_type_string_id); // interpolator_get_current_phase
HS_FUNCTION_1(_hs_type_real, hs_interpolator_get_current_time_fraction, _hs_type_string_id); // interpolator_get_current_time_fraction
HS_FUNCTION_1(_hs_type_real, hs_interpolator_get_start_time, _hs_type_string_id); // interpolator_get_start_time
HS_FUNCTION_1(_hs_type_real, hs_interpolator_get_final_time, _hs_type_string_id); // interpolator_get_final_time
HS_FUNCTION_3(_hs_type_real, hs_interpolator_evaluate_at, _hs_type_string_id, _hs_type_real, _hs_type_boolean); // interpolator_evaluate_at
HS_FUNCTION_3(_hs_type_real, hs_interpolator_evaluate_at_time_fraction, _hs_type_string_id, _hs_type_real, _hs_type_boolean); // interpolator_evaluate_at_time_fraction
HS_FUNCTION_3(_hs_type_real, hs_interpolator_evaluate_at_time, _hs_type_string_id, _hs_type_real, _hs_type_boolean); // interpolator_evaluate_at_time
HS_FUNCTION_3(_hs_type_real, hs_interpolator_evaluate_at_time_delta, _hs_type_string_id, _hs_type_real, _hs_type_boolean); // interpolator_evaluate_at_time_delta
HS_FUNCTION_0(_hs_type_void, hs_interpolator_stop_all); // interpolator_stop_all
HS_FUNCTION_0(_hs_type_void, hs_interpolator_restart_all); // interpolator_restart_all
HS_FUNCTION_0(_hs_type_void, hs_interpolator_flip_last_interpolator); // interpolator_flip
HS_FUNCTION_3(_hs_type_void, cinematic_create_and_attach_players_weapon, _hs_type_object, _hs_type_string_id, _hs_type_string_id); // cinematic_clone_players_weapon
HS_FUNCTION_4(_hs_type_void, cinematic_move_attached_objects, _hs_type_object, _hs_type_string_id, _hs_type_string_id, _hs_type_string_id);
HS_FUNCTION_1(_hs_type_void, vehicle_enable_ghost_effects, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, ice_cream_flavor_stock, _hs_type_long_integer);
HS_FUNCTION_1(_hs_type_boolean, ice_cream_flavor_available, _hs_type_long_integer);
HS_FUNCTION_6(_hs_type_void, scripting_game_sound_set_global_environment, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_long_integer, _hs_type_real); // set_global_sound_environment
HS_FUNCTION_0(_hs_type_void, game_save_cinematic_skip);
HS_FUNCTION_0(_hs_type_void, cinematic_outro_start);
HS_FUNCTION_1(_hs_type_void, scripting_game_sound_enable_ambience_details, _hs_type_boolean); // cinematic_enable_ambience_details
HS_FUNCTION_1(_hs_type_void, rasterizer_cinematics_set_gamma_power, _hs_type_real); // set_rasterizer_gamma
HS_FUNCTION_2(_hs_type_void, hs_predict_model_section, _hs_type_render_model_definition, _hs_type_long_integer); // predict_model_section
HS_FUNCTION_3(_hs_type_void, hs_predict_structure_section, _hs_type_structure_bsp, _hs_type_long_integer, _hs_type_boolean); // predict_structure_section
HS_FUNCTION_2(_hs_type_void, hs_predict_lightmap_bucket, _hs_type_structure_bsp, _hs_type_long_integer); // predict_lightmap_bucket
HS_FUNCTION_2(_hs_type_void, hs_predict_bitmap, _hs_type_bitmap, _hs_type_long_integer); // predict_bitmap
HS_FUNCTION_0(_hs_type_long_integer, hs_get_prediction_ticks_ahead); // get_prediction_offset
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_enabled, _hs_type_boolean); // rasterizer_bloom_override
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_reset, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_blur_amount, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_threshold, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_brightness, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_box_factor, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_max_factor, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_silver_bullet, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_only, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_high_res, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_brightness_alpha, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, rasterizer_bloom_override_max_factor_alpha, _hs_type_real);
HS_FUNCTION_0(_hs_type_void, observer_block_for_one_frame); // cache_block_for_one_frame
HS_FUNCTION_0(_hs_type_void, scripting_game_sound_suppress_ambience_update_on_revert); // sound_suppress_ambience_update_on_revert
HS_FUNCTION_1(_hs_type_void, user_interface_test_error_ok, _hs_type_short_integer); // ui_test_error_ok
HS_FUNCTION_1(_hs_type_void, user_interface_test_error_ok_cancel, _hs_type_short_integer); // ui_test_error_ok_cancel
HS_FUNCTION_1(_hs_type_void, user_interface_test_confirmation, _hs_type_short_integer); // ui_test_confirmation
HS_FUNCTION_0(_hs_type_void, hs_disable_cinematic_lightmap_shadow); // cinematic_lightmap_shadow_disable
HS_FUNCTION_0(_hs_type_void, hs_enable_cinematic_lightmap_shadow); // cinematic_lightmap_shadow_enable
HS_FUNCTION_0(_hs_type_void, loading_screen_fade_to_white);
HS_FUNCTION_1(_hs_type_void, rasterizer_debug_frame_usage, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, rasterizer_debug_crap_pixel_shader, _hs_type_boolean);
HS_FUNCTION_0(_hs_type_void, enable_render_light_suppressor);
HS_FUNCTION_0(_hs_type_void, disable_render_light_suppressor);


inline void hs_discard_argument(bool) {}
inline void hs_discard_argument(char const *) {}

// These commands still evaluate their script arguments in MCC. Only the engine action is disabled.
#define HS_DISABLED_0(function) \
void function##_evaluate(short function_index, long thread_index, bool initialize) \
{ \
	hs_return(thread_index, 0); \
}

#define HS_DISABLED_1(function, type) \
	HS_EVALUATE_VOID(_hs_type_void, function, hs_discard_argument(HS_ARGUMENT(type, 0)))

HS_DISABLED_0(main_status_print);
HS_DISABLED_1(data_mine_display_mission_segment, _hs_type_boolean);
HS_DISABLED_1(data_mine_insert_generic_text_position, _hs_type_string);
HS_DISABLED_0(data_mine_upload_to_debug_server);
HS_DISABLED_1(data_mine_playback, _hs_type_string);
HS_DISABLED_0(data_mine_playback_last);
HS_DISABLED_0(data_mine_playback_exit);
HS_DISABLED_1(data_mine_enable, _hs_type_boolean);
HS_DISABLED_1(data_mine_track_event, _hs_type_string);
HS_DISABLED_1(data_mine_display_event, _hs_type_string);
HS_DISABLED_0(data_mine_list_events);
HS_DISABLED_0(data_mine_show_tracked_events);
HS_DISABLED_0(data_mine_show_displayed_events);
HS_DISABLED_0(data_mine_display_session_data);
HS_DISABLED_1(data_mine_display_disk_writes, _hs_type_boolean);
HS_DISABLED_1(data_mine_set_user_experience_setting_and_close_debug_menu, _hs_type_string);
HS_DISABLED_0(data_mine_open_debug_menu);
HS_FUNCTION_1(_hs_type_void, test_web_map_snapshot, _hs_type_string);
HS_FUNCTION_1(_hs_type_void, test_telnet_status_enable, _hs_type_boolean);
HS_FUNCTION_1(_hs_type_void, test_telnet_status_interval, _hs_type_long_integer);

// Script names identify the callbacks added after Vista.
real objects_distance_to_position(long, real, real, real);
HS_FUNCTION_4(_hs_type_real, objects_distance_to_position, _hs_type_object_list, _hs_type_real, _hs_type_real, _hs_type_real);

void film_play(char const *);
HS_FUNCTION_1(_hs_type_void, film_play, _hs_type_string);

void breadcrumbs_activate_team_nav_point_position(short, short, real, real, real, char const *, real);
HS_FUNCTION_7(_hs_type_void, breadcrumbs_activate_team_nav_point_position, _hs_type_navpoint, _hs_type_enum_team, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_string, _hs_type_real);

void breadcrumbs_activate_team_nav_point_flag(short, short, short, real);
HS_FUNCTION_4(_hs_type_void, breadcrumbs_activate_team_nav_point_flag, _hs_type_navpoint, _hs_type_enum_team, _hs_type_cutscene_flag, _hs_type_real);

void breadcrumbs_activate_team_nav_point_object(short, short, long, real);
HS_FUNCTION_4(_hs_type_void, breadcrumbs_activate_team_nav_point_object, _hs_type_navpoint, _hs_type_enum_team, _hs_type_object, _hs_type_real);

void breadcrumbs_deactivate_team_nav_point(long, char const *);
HS_FUNCTION_2(_hs_type_void, breadcrumbs_deactivate_team_nav_point, _hs_type_enum_team, _hs_type_string);

void breadcrumbs_deactivate_team_nav_point_flag(short, short);
HS_FUNCTION_2(_hs_type_void, breadcrumbs_deactivate_team_nav_point_flag, _hs_type_enum_team, _hs_type_cutscene_flag);

void breadcrumbs_deactivate_team_nav_point_object(short, long);
HS_FUNCTION_2(_hs_type_void, breadcrumbs_deactivate_team_nav_point_object, _hs_type_enum_team, _hs_type_object);

void cinematic_start_movie(char const *);
HS_FUNCTION_1(_hs_type_void, cinematic_start_movie, _hs_type_string);

void drop_variant(char const *, char const *);
HS_FUNCTION_2(_hs_type_void, drop_variant, _hs_type_string, _hs_type_string);

void determinism_debug_manager_enable_logging(bool);
HS_FUNCTION_1(_hs_type_void, determinism_debug_manager_enable_logging, _hs_type_boolean);

void determinism_debug_manager_set_trace_flags(long);
HS_FUNCTION_1(_hs_type_void, determinism_debug_manager_set_trace_flags, _hs_type_long_integer);

void determinism_debug_manager_enable_game_state_checksum(bool);
HS_FUNCTION_1(_hs_type_void, determinism_debug_manager_enable_game_state_checksum, _hs_type_boolean);

void determinism_debug_manager_enable_trace(bool);
HS_FUNCTION_1(_hs_type_void, determinism_debug_manager_enable_trace, _hs_type_boolean);

void determinism_debug_manager_set_consumer_sample_level(char const *, long);
HS_FUNCTION_2(_hs_type_void, determinism_debug_manager_set_consumer_sample_level, _hs_type_string, _hs_type_long_integer);

void determinism_log_compare_log_files(char const *, char const *);
HS_FUNCTION_2(_hs_type_void, determinism_log_compare_log_files, _hs_type_string, _hs_type_string);

void determinism_debug_manager_enable_log_file_comparision_on_oos(bool);
HS_FUNCTION_1(_hs_type_void, determinism_debug_manager_enable_log_file_comparision_on_oos, _hs_type_boolean);

void debug_sound_channels_by_substring(char const *);
HS_FUNCTION_1(_hs_type_void, debug_sound_channels_by_substring, _hs_type_string);

void flush_ddm(void);
HS_FUNCTION_0(_hs_type_void, flush_ddm);

HS_FUNCTION_0(_hs_type_long_integer, game_time_get);

HS_FUNCTION_0(_hs_type_long_integer, game_tick_rate);

long game_tick_rate_scalar(void);
HS_FUNCTION_0(_hs_type_long_integer, game_tick_rate_scalar);

HS_FUNCTION_0(_hs_type_real, game_tick_length);

void TestPrintBool(char const *, bool);
HS_FUNCTION_2(_hs_type_void, TestPrintBool, _hs_type_string, _hs_type_boolean);

void TestPrintReal(char const *, real);
HS_FUNCTION_2(_hs_type_void, TestPrintReal, _hs_type_string, _hs_type_real);

void debug_menu_rebuild(void);
HS_FUNCTION_0(_hs_type_void, debug_menu_rebuild);

void debug_camera_load_text(char const *);
HS_FUNCTION_1(_hs_type_void, debug_camera_load_text, _hs_type_string);



HS_FUNCTION_5(_hs_type_boolean, unit_start_user_animation_relative, _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean, _hs_type_object);
HS_FUNCTION_5(_hs_type_boolean, unit_start_user_animation_relative_loop, _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean, _hs_type_object);
HS_FUNCTION_5(_hs_type_boolean, unit_custom_animation_at_frame, _hs_type_unit, _hs_type_animation_graph, _hs_type_string_id, _hs_type_boolean, _hs_type_short_integer);
HS_FUNCTION_5(_hs_type_boolean, ai_scene_start3, _hs_type_string_id, _hs_type_ai_command_script, _hs_type_ai, _hs_type_ai, _hs_type_ai);

inline void hs_weather_start(real transition_time)
{
	c_weather_scripting::weather_start(transition_time);
}

inline void hs_weather_stop(real transition_time)
{
	c_weather_scripting::weather_stop(transition_time);
}

inline void hs_weather_set_intensity(real transition_time, real intensity)
{
	c_weather_scripting::weather_set_target_intensity(transition_time, intensity);
}

HS_FUNCTION_1(_hs_type_void, hs_weather_start, _hs_type_real);
HS_FUNCTION_1(_hs_type_void, hs_weather_stop, _hs_type_real);
HS_FUNCTION_2(_hs_type_void, hs_weather_set_intensity, _hs_type_real, _hs_type_real);
