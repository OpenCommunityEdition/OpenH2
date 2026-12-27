/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/path_obstacle_avoidance.h"
#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cseries/async.h"
#include "cseries/profile.h"
#include "cseries/profile_render.h"
#include "cutscene/recorded_animations.h"
#include "devices/devices.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "errors/error_report_render.h"
#include "game/cheats.h"
#include "game/game_engine.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_globals_external.h"
#include "hs/hs_runtime.h"
#include "input/input_xbox.h"
#include "interface/hud.h"
#include "interface/motion_sensor.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_render.h"
#include "main/main_time.h"
#include "models/model_animations.h"
#include "models/model_skinning.h"
#include "models/render_models.h"
#include "networking/delivery/network_simulation.h"
#include "networking/network_client_manager.h"
#include "networking/network_connection.h"
#include "networking/network_globals.h"
#include "objects/damage.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_debug.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_shapes.h"
#include "physics/physics.h"
#include "physics/point_physics.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_lights.h"
#include "render/render_lod.h"
#include "render/render_objects.h"
#include "render/render_sprite.h"
#include "render/render_submit.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#ifdef TAG_BUILD
#include "scenario/scenario_resource_definitions.h"
#endif
#include "sound/sound_manager.h"
#include "structures/structure_detail_objects.h"
#include "structures/structures.h"
#include "tag_files/windows_file_wrappers.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicles.h"
#include "visibility/visibility.h"

/* ---------- macros */

#define HS_GLOBAL_EXTERNAL(NAME, TYPE, POINTER) \
	static hs_global_external NAME##_definition = { #NAME, TYPE, POINTER }

/* ---------- globals */

HS_GLOBAL_EXTERNAL(debug_no_drawing, _hs_type_boolean, &debug_no_drawing);
HS_GLOBAL_EXTERNAL(debug_force_all_player_views_to_default_player, _hs_type_boolean, &debug_force_all_player_views_to_default_player);
HS_GLOBAL_EXTERNAL(debug_render_freeze, _hs_type_boolean, &debug_render_freeze);
HS_GLOBAL_EXTERNAL(display_framerate, _hs_type_boolean, &display_framerate);
HS_GLOBAL_EXTERNAL(display_frame_deltas, _hs_type_boolean, &display_frame_deltas);
HS_GLOBAL_EXTERNAL(console_pauses_game, _hs_type_boolean, &debug_console_pauses_game);
HS_GLOBAL_EXTERNAL(framerate_infinite, _hs_type_boolean, &debug_disable_frame_rate_throttle);
HS_GLOBAL_EXTERNAL(framerate_lock, _hs_type_boolean, &debug_force_frame_rate_update);
HS_GLOBAL_EXTERNAL(framerate_debug, _hs_type_boolean, &debug_frame_rate);
HS_GLOBAL_EXTERNAL(framerate_use_system_time, _hs_type_boolean, &debug_frame_rate_based_on_system_time);
HS_GLOBAL_EXTERNAL(framerate_stabilization, _hs_type_boolean, &debug_frame_rate_stabilization);
#ifdef _XBOX
HS_GLOBAL_EXTERNAL(debug_physical_memory, _hs_type_boolean, &debug_physical_memory);
#else
HS_GLOBAL_EXTERNAL(debug_physical_memory, _hs_type_boolean, NULL);
#endif
HS_GLOBAL_EXTERNAL(terminal_render, _hs_type_boolean, &terminal_render_enable);
HS_GLOBAL_EXTERNAL(console_dump_to_file, _hs_type_boolean, &console_dump_to_file);
HS_GLOBAL_EXTERNAL(rasterizer_near_clip_distance, _hs_type_real, &rasterizer_clip_defaults.z_near);
HS_GLOBAL_EXTERNAL(rasterizer_far_clip_distance, _hs_type_real, &rasterizer_clip_defaults.z_far);
HS_GLOBAL_EXTERNAL(rasterizer_far_clip_nudge, _hs_type_boolean, &rasterizer_debug_options.far_clip_nudge);
HS_GLOBAL_EXTERNAL(rasterizer_wbuffer_clip_enable, _hs_type_boolean, &rasterizer_debug_options.wbuffer_clip_enable);
HS_GLOBAL_EXTERNAL(rasterizer_frame_bounds_left, _hs_type_short_integer, &rasterizer_globals.frame_bounds.x0);
HS_GLOBAL_EXTERNAL(rasterizer_frame_bounds_right, _hs_type_short_integer, &rasterizer_globals.frame_bounds.x1);
HS_GLOBAL_EXTERNAL(rasterizer_frame_bounds_top, _hs_type_short_integer, &rasterizer_globals.frame_bounds.y0);
HS_GLOBAL_EXTERNAL(rasterizer_frame_bounds_bottom, _hs_type_short_integer, &rasterizer_globals.frame_bounds.y1);
HS_GLOBAL_EXTERNAL(rasterizer_floating_point_zbuffer, _hs_type_boolean, &rasterizer_debug_options.floating_point_zbuffer);
HS_GLOBAL_EXTERNAL(rasterizer_vblank_interval, _hs_type_short_integer, &rasterizer_debug_options.vblank_interval);
HS_GLOBAL_EXTERNAL(rasterizer_flicker_filter, _hs_type_long_integer, &rasterizer_debug_options.flicker_filter);
HS_GLOBAL_EXTERNAL(rasterizer_soft_display_filter, _hs_type_boolean, &rasterizer_debug_options.soft_display_filter);
HS_GLOBAL_EXTERNAL(rasterizer_stats, _hs_type_short_integer, &rasterizer_debug_options.stats);
HS_GLOBAL_EXTERNAL(rasterizer_mode, _hs_type_short_integer, &rasterizer_debug_options.mode);
HS_GLOBAL_EXTERNAL(rasterizer_wireframe, _hs_type_boolean, &rasterizer_debug_options.wireframe_enabled);
HS_GLOBAL_EXTERNAL(rasterizer_shaders, _hs_type_boolean, &rasterizer_debug_options.shaders);
HS_GLOBAL_EXTERNAL(rasterizer_smart, _hs_type_boolean, &rasterizer_debug_options.smart);
HS_GLOBAL_EXTERNAL(rasterizer_debug_model_lod, _hs_type_short_integer, &rasterizer_debug_options.debug_model_lod);
HS_GLOBAL_EXTERNAL(rasterizer_debug_transparents, _hs_type_boolean, &rasterizer_debug_options.debug_transparents);
HS_GLOBAL_EXTERNAL(rasterizer_debug_meter_shader, _hs_type_boolean, &rasterizer_debug_options.debug_meter_shader);
HS_GLOBAL_EXTERNAL(rasterizer_models, _hs_type_boolean, &rasterizer_debug_options.models);
HS_GLOBAL_EXTERNAL(rasterizer_model_transparents, _hs_type_boolean, &rasterizer_debug_options.model_transparents);
HS_GLOBAL_EXTERNAL(rasterizer_draw_first_person_weapon_first, _hs_type_boolean, &rasterizer_debug_options.draw_first_person_weapon_first);
HS_GLOBAL_EXTERNAL(rasterizer_stencil_mask, _hs_type_boolean, &rasterizer_debug_options.stencil_mask);
HS_GLOBAL_EXTERNAL(rasterizer_environment, _hs_type_boolean, &rasterizer_debug_options.environment);
HS_GLOBAL_EXTERNAL(rasterizer_decals, _hs_type_boolean, &rasterizer_debug_options.decals);
HS_GLOBAL_EXTERNAL(rasterizer_water, _hs_type_boolean, &rasterizer_debug_options.water);
HS_GLOBAL_EXTERNAL(rasterizer_lens_flares, _hs_type_boolean, &rasterizer_debug_options.lens_flares);
HS_GLOBAL_EXTERNAL(rasterizer_lens_flares_dof_region, _hs_type_short_integer, &rasterizer_debug_options.lens_flares_dof_region);
HS_GLOBAL_EXTERNAL(rasterizer_dynamic_unlit_geometry, _hs_type_boolean, &rasterizer_debug_options.dynamic_unlit_geometry);
HS_GLOBAL_EXTERNAL(rasterizer_dynamic_lit_geometry, _hs_type_boolean, &rasterizer_debug_options.dynamic_lit_geometry);
HS_GLOBAL_EXTERNAL(rasterizer_dynamic_screen_geometry, _hs_type_boolean, &rasterizer_debug_options.draw_dynamic_screen_geometry);
HS_GLOBAL_EXTERNAL(rasterizer_hud_motion_sensor, _hs_type_boolean, &rasterizer_debug_options.draw_hud_motion_sensor);
HS_GLOBAL_EXTERNAL(rasterizer_detail_objects, _hs_type_boolean, &rasterizer_debug_options.detail_objects);
HS_GLOBAL_EXTERNAL(rasterizer_debug_geometry, _hs_type_boolean, &rasterizer_debug_options.debug_geometry);
HS_GLOBAL_EXTERNAL(rasterizer_debug_geometry_multipass, _hs_type_boolean, &rasterizer_debug_options.debug_geometry_multipass);
HS_GLOBAL_EXTERNAL(rasterizer_fog_atmosphere, _hs_type_boolean, &rasterizer_debug_options.fog_atmosphere);
HS_GLOBAL_EXTERNAL(rasterizer_fog_plane, _hs_type_boolean, &rasterizer_debug_options.fog_plane);
HS_GLOBAL_EXTERNAL(rasterizer_bump_mapping, _hs_type_boolean, &rasterizer_debug_options.bump_mapping);
HS_GLOBAL_EXTERNAL(rasterizer_environment_alpha_testing, _hs_type_boolean, &rasterizer_debug_options.environment_alpha_testing);
HS_GLOBAL_EXTERNAL(rasterizer_environment_specular_mask, _hs_type_boolean, &rasterizer_debug_options.environment_specular_mask);
HS_GLOBAL_EXTERNAL(rasterizer_shadows_convolution, _hs_type_boolean, &rasterizer_debug_options.shadows_convolution);
HS_GLOBAL_EXTERNAL(rasterizer_shadows_debug, _hs_type_boolean, &rasterizer_debug_options.shadows_debug);
HS_GLOBAL_EXTERNAL(rasterizer_water_mipmapping, _hs_type_boolean, &rasterizer_debug_options.water_mipmapping);
HS_GLOBAL_EXTERNAL(rasterizer_active_camouflage, _hs_type_boolean, &rasterizer_debug_options.active_camouflage);
HS_GLOBAL_EXTERNAL(rasterizer_active_camouflage_multipass, _hs_type_boolean, &rasterizer_debug_options.active_camouflage_multipass);
HS_GLOBAL_EXTERNAL(rasterizer_plasma_energy, _hs_type_boolean, &rasterizer_debug_options.plasma_energy);
HS_GLOBAL_EXTERNAL(rasterizer_lens_flares_occlusion, _hs_type_boolean, &rasterizer_debug_options.lens_flares_occlusion);
HS_GLOBAL_EXTERNAL(rasterizer_lens_flares_occlusion_debug, _hs_type_boolean, &rasterizer_debug_options.lens_flares_occlusion_debug);
HS_GLOBAL_EXTERNAL(rasterizer_ray_of_buddha, _hs_type_boolean, &rasterizer_debug_options.ray_of_buddha);
HS_GLOBAL_EXTERNAL(rasterizer_screen_flashes, _hs_type_boolean, &rasterizer_debug_options.screen_flashes);
HS_GLOBAL_EXTERNAL(rasterizer_screen_effects, _hs_type_boolean, &rasterizer_debug_options.screen_effects);
HS_GLOBAL_EXTERNAL(rasterizer_DXTC_noise, _hs_type_boolean, &rasterizer_debug_options.DXTC_noise);
HS_GLOBAL_EXTERNAL(rasterizer_secondary_render_target_debug, _hs_type_boolean, &rasterizer_debug_options.secondary_render_target_debug);
HS_GLOBAL_EXTERNAL(rasterizer_profile_log, _hs_type_boolean, &rasterizer_debug_options.profile_log);
HS_GLOBAL_EXTERNAL(rasterizer_detail_objects_offset_multiplier, _hs_type_real, &rasterizer_debug_options.detail_objects_offset_multiplier);
HS_GLOBAL_EXTERNAL(rasterizer_zbias, _hs_type_long_integer, &rasterizer_debug_options.zbias);
HS_GLOBAL_EXTERNAL(rasterizer_zoffset, _hs_type_real, &rasterizer_debug_options.zoffset);
HS_GLOBAL_EXTERNAL(rasterizer_safe_frame_bounds, _hs_type_boolean, &rasterizer_debug_options.safe_frame_bounds);
HS_GLOBAL_EXTERNAL(rasterizer_zsprites, _hs_type_boolean, &rasterizer_debug_options.zsprites);
HS_GLOBAL_EXTERNAL(rasterizer_filthy_decal_fog_hack, _hs_type_boolean, &rasterizer_debug_options.filthy_decal_fog_hack);
HS_GLOBAL_EXTERNAL(rasterizer_splitscreen_VB_optimization, _hs_type_boolean, &rasterizer_debug_options.splitscreen_VB_optimization);
HS_GLOBAL_EXTERNAL(rasterizer_counters_enabled, _hs_type_boolean, &rasterizer_debug_options.counters_enabled);
HS_GLOBAL_EXTERNAL(rasterizer_markers_enabled, _hs_type_boolean, &rasterizer_debug_options.markers_enabled);
HS_GLOBAL_EXTERNAL(rasterizer_profile_print_locks, _hs_type_boolean, &rasterizer_debug_options.profile_print_locks);
HS_GLOBAL_EXTERNAL(rasterizer_profile_objectlock_time, _hs_type_real, &rasterizer_debug_options.profile_objectlock_time);
HS_GLOBAL_EXTERNAL(rasterizer_tiny, _hs_type_boolean, &rasterizer_debug_options.tiny);
HS_GLOBAL_EXTERNAL(rasterizer_busywork, _hs_type_long_integer, &rasterizer_debug_options.busywork);
HS_GLOBAL_EXTERNAL(ssc_debug, _hs_type_boolean, &stencilshadow_control.debug);
HS_GLOBAL_EXTERNAL(ssc_debug_lights, _hs_type_boolean, &stencilshadow_control.debug_lights);
HS_GLOBAL_EXTERNAL(ssc_debug_lights_gel, _hs_type_boolean, &stencilshadow_control.debug_lights_gel);
HS_GLOBAL_EXTERNAL(ssc_debug_text_mode, _hs_type_short_integer, &stencilshadow_control.debug_text_mode);
HS_GLOBAL_EXTERNAL(ssc_debug_hulls, _hs_type_boolean, &stencilshadow_control.debug_hulls);
HS_GLOBAL_EXTERNAL(ssc_debug_edges, _hs_type_boolean, &stencilshadow_control.debug_edges);
HS_GLOBAL_EXTERNAL(ssc_viewport_scale, _hs_type_real, &stencilshadow_control.viewport_scale);
HS_GLOBAL_EXTERNAL(ssc_lightmaps, _hs_type_boolean, &stencilshadow_control.lightmaps);
HS_GLOBAL_EXTERNAL(ssc_lightmap_control, _hs_type_long_integer, &stencilshadow_control.lightmap_control);
HS_GLOBAL_EXTERNAL(ssc_lightmap_shadow_darkening, _hs_type_real, &stencilshadow_control.lightmap_shadow_darkening);
HS_GLOBAL_EXTERNAL(ssc_scissor_enable, _hs_type_boolean, &stencilshadow_control.scissor_enable);
HS_GLOBAL_EXTERNAL(ssc_shadow, _hs_type_boolean, &stencilshadow_control.shadow);
HS_GLOBAL_EXTERNAL(ssc_shadow_view, _hs_type_boolean, &stencilshadow_control.shadow_view);
HS_GLOBAL_EXTERNAL(ssc_shadow_debug_cluster, _hs_type_long_integer, &stencilshadow_control.shadow_debug_cluster);
HS_GLOBAL_EXTERNAL(ssc_shadow_multi_region, _hs_type_boolean, &stencilshadow_control.shadow_multi_region);
HS_GLOBAL_EXTERNAL(ssc_shadow_cyborg, _hs_type_boolean, &stencilshadow_control.shadow_cyborg);
HS_GLOBAL_EXTERNAL(ssc_carmack_optimization, _hs_type_boolean, &stencilshadow_control.carmack_optimization);
HS_GLOBAL_EXTERNAL(ssc_carmack_reverse, _hs_type_boolean, &stencilshadow_control.carmack_reverse);
HS_GLOBAL_EXTERNAL(ssc_back_projection, _hs_type_boolean, &stencilshadow_control.back_projection);
HS_GLOBAL_EXTERNAL(ssc_single_pass_vol, _hs_type_boolean, &stencilshadow_control.single_pass_vol);
HS_GLOBAL_EXTERNAL(ssc_dsq, _hs_type_boolean, &stencilshadow_control.dsq);
HS_GLOBAL_EXTERNAL(ssc_dsq_vis, _hs_type_boolean, &stencilshadow_control.dsq_vis);
HS_GLOBAL_EXTERNAL(ssc_isq, _hs_type_boolean, &stencilshadow_control.isq);
HS_GLOBAL_EXTERNAL(ssc_isq_sse, _hs_type_boolean, &stencilshadow_control.isq_sse);
HS_GLOBAL_EXTERNAL(ssc_isq_point_debug, _hs_type_boolean, &stencilshadow_control.isq_point_debug);
HS_GLOBAL_EXTERNAL(ssc_subcluster_debug, _hs_type_boolean, &stencilshadow_control.subcluster_debug);
HS_GLOBAL_EXTERNAL(ssc_subcluster_freeze, _hs_type_boolean, &stencilshadow_control.subcluster_freeze);
HS_GLOBAL_EXTERNAL(ssc_subcluster_optimization, _hs_type_boolean, &stencilshadow_control.subcluster_optimization);
HS_GLOBAL_EXTERNAL(ssc_subcluster_all_visible, _hs_type_boolean, &stencilshadow_control.subcluster_all_visible);
HS_GLOBAL_EXTERNAL(ssc_overbright, _hs_type_real, &stencilshadow_control.overbright);
HS_GLOBAL_EXTERNAL(ssc_ambient_diffuse, _hs_type_real, &stencilshadow_control.ambient_diffuse);
HS_GLOBAL_EXTERNAL(ssc_ambient_diffuse_bump, _hs_type_real, &stencilshadow_control.ambient_diffuse_bump);
HS_GLOBAL_EXTERNAL(ssc_ambient_diffuse_radiosity, _hs_type_real, &stencilshadow_control.ambient_diffuse_radiosity);
HS_GLOBAL_EXTERNAL(ssc_ambient_envmap, _hs_type_real, &stencilshadow_control.ambient_envmap);
HS_GLOBAL_EXTERNAL(ssc_light_gel, _hs_type_boolean, &stencilshadow_control.light_gel);
HS_GLOBAL_EXTERNAL(ssc_light_n_dot_e_mask, _hs_type_boolean, &stencilshadow_control.light_n_dot_e_mask);
HS_GLOBAL_EXTERNAL(ssc_light_diffuse, _hs_type_real, &stencilshadow_control.light_diffuse);
HS_GLOBAL_EXTERNAL(ssc_light_diffuse_shadow, _hs_type_boolean, &stencilshadow_control.light_diffuse_shadow);
HS_GLOBAL_EXTERNAL(ssc_light_diffuse_mask_flags, _hs_type_long_integer, &stencilshadow_control.light_diffuse_mask_flags);
HS_GLOBAL_EXTERNAL(ssc_light_diffuse_n_dot_l, _hs_type_boolean, &stencilshadow_control.light_diffuse_n_dot_l);
HS_GLOBAL_EXTERNAL(ssc_light_specular, _hs_type_real, &stencilshadow_control.light_specular);
HS_GLOBAL_EXTERNAL(ssc_light_specular_shadow, _hs_type_boolean, &stencilshadow_control.light_specular_shadow);
HS_GLOBAL_EXTERNAL(ssc_light_specular_mask_flags, _hs_type_long_integer, &stencilshadow_control.light_specular_mask_flags);
HS_GLOBAL_EXTERNAL(ssc_texture_diffuse, _hs_type_real, &stencilshadow_control.texture_diffuse);
HS_GLOBAL_EXTERNAL(ssc_texture_specular, _hs_type_real, &stencilshadow_control.texture_specular);
HS_GLOBAL_EXTERNAL(ssc_texture_mode, _hs_type_short_integer, &stencilshadow_control.texture_mode);
HS_GLOBAL_EXTERNAL(ssc_stencil_mode, _hs_type_short_integer, &stencilshadow_control.stencil_mode);
HS_GLOBAL_EXTERNAL(ssc_bump_mode, _hs_type_short_integer, &stencilshadow_control.bump_mode);
HS_GLOBAL_EXTERNAL(ssc_bump_aniso, _hs_type_short_integer, &stencilshadow_control.bump_aniso);
HS_GLOBAL_EXTERNAL(ssc_bump_mode_debug, _hs_type_boolean, &stencilshadow_control.bump_mode_debug);
HS_GLOBAL_EXTERNAL(ssc_env_zge, _hs_type_boolean, &stencilshadow_control.env_zge);
HS_GLOBAL_EXTERNAL(ssc_env_brev, _hs_type_boolean, &stencilshadow_control.env_brev);
HS_GLOBAL_EXTERNAL(ssc_env_voltex, _hs_type_boolean, &stencilshadow_control.env_voltex);
HS_GLOBAL_EXTERNAL(ssc_env_malice, _hs_type_boolean, &stencilshadow_control.env_malice);
HS_GLOBAL_EXTERNAL(ssc_pop_fix, _hs_type_boolean, &stencilshadow_control.pop_fix);
HS_GLOBAL_EXTERNAL(ssc_pop_fix_factor, _hs_type_real, &stencilshadow_control.pop_fix_factor);
HS_GLOBAL_EXTERNAL(ssc_bloom, _hs_type_boolean, &stencilshadow_control.bloom);
HS_GLOBAL_EXTERNAL(ssc_bloom_lights_always_bloom, _hs_type_boolean, &stencilshadow_control.bloom_lights_always_bloom);
HS_GLOBAL_EXTERNAL(ssc_bloom_diffuse, _hs_type_real, &stencilshadow_control.bloom_diffuse);
HS_GLOBAL_EXTERNAL(ssc_bloom_specular, _hs_type_real, &stencilshadow_control.bloom_specular);
HS_GLOBAL_EXTERNAL(ssc_bloom_emissive, _hs_type_real, &stencilshadow_control.bloom_emissive);
HS_GLOBAL_EXTERNAL(ssc_bloom_mode, _hs_type_long_integer, &stencilshadow_control.bloom_mode);
HS_GLOBAL_EXTERNAL(ssc_bloom_point_sprites, _hs_type_long_integer, &stencilshadow_control.bloom_point_sprites);
HS_GLOBAL_EXTERNAL(ssc_bloom_point_sprite_size, _hs_type_real, &stencilshadow_control.bloom_point_sprite_size);
HS_GLOBAL_EXTERNAL(ssc_bloom_red, _hs_type_real, &stencilshadow_control.bloom_red);
HS_GLOBAL_EXTERNAL(ssc_bloom_green, _hs_type_real, &stencilshadow_control.bloom_green);
HS_GLOBAL_EXTERNAL(ssc_bloom_blue, _hs_type_real, &stencilshadow_control.bloom_blue);
HS_GLOBAL_EXTERNAL(ssc_bloom_persistence_bias, _hs_type_real, &stencilshadow_control.bloom_persistence_bias);
HS_GLOBAL_EXTERNAL(ssc_bloom_persistence_red, _hs_type_real, &stencilshadow_control.bloom_persistence_red);
HS_GLOBAL_EXTERNAL(ssc_bloom_persistence_green, _hs_type_real, &stencilshadow_control.bloom_persistence_green);
HS_GLOBAL_EXTERNAL(ssc_bloom_persistence_blue, _hs_type_real, &stencilshadow_control.bloom_persistence_blue);
HS_GLOBAL_EXTERNAL(ssc_bloom_composite_mode, _hs_type_long_integer, &stencilshadow_control.bloom_composite_mode);
HS_GLOBAL_EXTERNAL(ssc_bloom_alpha_factor, _hs_type_real, &stencilshadow_control.bloom_alpha_factor);
HS_GLOBAL_EXTERNAL(ssc_bloom_blur_amount, _hs_type_real, &stencilshadow_control.bloom_blur_amount);
HS_GLOBAL_EXTERNAL(ssc_bloom_diffuse_texture_response, _hs_type_real, &stencilshadow_control.bloom_diffuse_texture_response);
HS_GLOBAL_EXTERNAL(ssc_bloom_diffuse_texture_mode, _hs_type_long_integer, &stencilshadow_control.bloom_diffuse_texture_mode);
HS_GLOBAL_EXTERNAL(ssc_bloom_diffuse_fresnel_mode, _hs_type_long_integer, &stencilshadow_control.bloom_diffuse_fresnel_mode);
HS_GLOBAL_EXTERNAL(ssc_bloom_specular_texture_mode, _hs_type_long_integer, &stencilshadow_control.bloom_specular_texture_mode);
HS_GLOBAL_EXTERNAL(ssc_bloom_specular_fresnel_mode, _hs_type_long_integer, &stencilshadow_control.bloom_specular_fresnel_mode);
HS_GLOBAL_EXTERNAL(ssc_bloom2, _hs_type_boolean, &stencilshadow_control.bloom2);
HS_GLOBAL_EXTERNAL(ssc_radiosity_hack, _hs_type_short_integer, &stencilshadow_control.radiosity_hack);
HS_GLOBAL_EXTERNAL(ssc_radiosity_hack_shadow, _hs_type_boolean, &stencilshadow_control.radiosity_hack_shadow);
HS_GLOBAL_EXTERNAL(debug_view, _hs_type_long_integer, &rasterizer_debug_options.debug_view);
HS_GLOBAL_EXTERNAL(pad4, _hs_type_short_integer, &rasterizer_debug_options.pad4);
HS_GLOBAL_EXTERNAL(pad3, _hs_type_short_integer, &rasterizer_debug_options.pad3);
HS_GLOBAL_EXTERNAL(pad3_scale, _hs_type_real, &rasterizer_debug_options.pad3_scale);
HS_GLOBAL_EXTERNAL(f0, _hs_type_real, &rasterizer_debug_options.f0);
HS_GLOBAL_EXTERNAL(f1, _hs_type_real, &rasterizer_debug_options.f1);
HS_GLOBAL_EXTERNAL(f2, _hs_type_real, &rasterizer_debug_options.f2);
HS_GLOBAL_EXTERNAL(f3, _hs_type_real, &rasterizer_debug_options.f3);
HS_GLOBAL_EXTERNAL(f4, _hs_type_real, &rasterizer_debug_options.f4);
HS_GLOBAL_EXTERNAL(f5, _hs_type_real, &rasterizer_debug_options.f5);
HS_GLOBAL_EXTERNAL(g0, _hs_type_real, &rasterizer_debug_options.g0);
HS_GLOBAL_EXTERNAL(g1, _hs_type_real, &rasterizer_debug_options.g1);
HS_GLOBAL_EXTERNAL(g2, _hs_type_real, &rasterizer_debug_options.g2);
HS_GLOBAL_EXTERNAL(g3, _hs_type_real, &rasterizer_debug_options.g3);
HS_GLOBAL_EXTERNAL(g4, _hs_type_real, &rasterizer_debug_options.g4);
HS_GLOBAL_EXTERNAL(g5, _hs_type_real, &rasterizer_debug_options.g5);
HS_GLOBAL_EXTERNAL(g6, _hs_type_real, &rasterizer_debug_options.g6);
HS_GLOBAL_EXTERNAL(g7, _hs_type_real, &rasterizer_debug_options.g7);
HS_GLOBAL_EXTERNAL(g8, _hs_type_real, &rasterizer_debug_options.g8);
HS_GLOBAL_EXTERNAL(g9, _hs_type_real, &rasterizer_debug_options.g9);
HS_GLOBAL_EXTERNAL(g10, _hs_type_real, &rasterizer_debug_options.g10);
HS_GLOBAL_EXTERNAL(g11, _hs_type_real, &rasterizer_debug_options.g11);
HS_GLOBAL_EXTERNAL(rasterizer_frame_dump, _hs_type_boolean, &rasterizer_debug_options.frame_dump);
HS_GLOBAL_EXTERNAL(rasterizer_transparent_pixel_counter, _hs_type_boolean, &rasterizer_debug_options.transparent_pixel_counter);
HS_GLOBAL_EXTERNAL(async_display_statistics, _hs_type_boolean, &async_display_statistics);
HS_GLOBAL_EXTERNAL(debug_no_frustum_clip, _hs_type_boolean, &debug_no_frustum_clip);
HS_GLOBAL_EXTERNAL(debug_camera_projection, _hs_type_boolean, &debug_camera_projection);
HS_GLOBAL_EXTERNAL(debug_bink, _hs_type_boolean, &debug_bink);
HS_GLOBAL_EXTERNAL(game_paused, _hs_type_boolean, &debug_pause_game);
HS_GLOBAL_EXTERNAL(debug_game_save, _hs_type_boolean, &debug_game_save);
HS_GLOBAL_EXTERNAL(recover_saved_games_hack, _hs_type_boolean, &recover_saved_games_hack);
HS_GLOBAL_EXTERNAL(debug_detail_objects, _hs_type_boolean, &debug_detail_objects);
HS_GLOBAL_EXTERNAL(debug_structure_sampling, _hs_type_boolean, &debug_structure_sampling);
HS_GLOBAL_EXTERNAL(debug_texture_cache, _hs_type_boolean, &debug_texture_cache);
HS_GLOBAL_EXTERNAL(debug_geometry_cache, _hs_type_boolean, &debug_geometry_cache);
HS_GLOBAL_EXTERNAL(display_precache_progress, _hs_type_boolean, &display_precache_progress);
HS_GLOBAL_EXTERNAL(debug_object_garbage_collection, _hs_type_boolean, &debug_object_garbage_collection);
HS_GLOBAL_EXTERNAL(temporary_hud, _hs_type_boolean, &temporary_hud);
HS_GLOBAL_EXTERNAL(disable_hud, _hs_type_boolean, &disable_hud);
HS_GLOBAL_EXTERNAL(debug_unit_all_animations, _hs_type_boolean, &debug_unit_all_animations);
HS_GLOBAL_EXTERNAL(debug_unit_animations, _hs_type_boolean, &debug_unit_animations);
HS_GLOBAL_EXTERNAL(debug_unit_illumination, _hs_type_boolean, &debug_unit_illumination);
HS_GLOBAL_EXTERNAL(debug_damage_taken, _hs_type_boolean, &debug_damage_taken);
HS_GLOBAL_EXTERNAL(debug_player_melee_attack, _hs_type_boolean, &debug_player_melee_attack);
HS_GLOBAL_EXTERNAL(cheat_deathless_player, _hs_type_boolean, &cheat.deathless_player);
HS_GLOBAL_EXTERNAL(cheat_valhalla, _hs_type_boolean, &cheat.valhalla);
HS_GLOBAL_EXTERNAL(cheat_jetpack, _hs_type_boolean, &cheat.jetpack);
HS_GLOBAL_EXTERNAL(cheat_infinite_ammo, _hs_type_boolean, &cheat.infinite_ammo);
HS_GLOBAL_EXTERNAL(cheat_bottomless_clip, _hs_type_boolean, &cheat.bottomless_clip);
HS_GLOBAL_EXTERNAL(cheat_bump_possession, _hs_type_boolean, &cheat.bump_possession);
HS_GLOBAL_EXTERNAL(cheat_super_jump, _hs_type_boolean, &cheat.super_jump);
HS_GLOBAL_EXTERNAL(cheat_reflexive_damage_effects, _hs_type_boolean, &cheat.reflexive_damage_effects);
HS_GLOBAL_EXTERNAL(cheat_medusa, _hs_type_boolean, &cheat.medusa);
HS_GLOBAL_EXTERNAL(cheat_omnipotent, _hs_type_boolean, &cheat.omnipotent);
HS_GLOBAL_EXTERNAL(cheat_controller, _hs_type_boolean, &cheat.controller_enabled);
#ifdef _XBOX
HS_GLOBAL_EXTERNAL(debug_simulate_gamepad, _hs_type_long_integer, NULL);
#else
HS_GLOBAL_EXTERNAL(debug_simulate_gamepad, _hs_type_long_integer, &g_simulated_controller_index);
#endif
HS_GLOBAL_EXTERNAL(effects_corpse_nonviolent, _hs_type_boolean, &effects_corpse_nonviolent);
HS_GLOBAL_EXTERNAL(debug_effects_nonviolent, _hs_type_boolean, &debug_effects_nonviolent);
HS_GLOBAL_EXTERNAL(debug_sound_cache, _hs_type_boolean, &debug_sound_cache);
HS_GLOBAL_EXTERNAL(debug_sound, _hs_type_boolean, &debug_sound);
HS_GLOBAL_EXTERNAL(debug_looping_sound, _hs_type_boolean, &debug_looping_sound);
HS_GLOBAL_EXTERNAL(debug_sound_channels, _hs_type_boolean, &debug_sound_channels);
HS_GLOBAL_EXTERNAL(debug_sound_reverb, _hs_type_boolean, &debug_sound_reverb);
HS_GLOBAL_EXTERNAL(loud_dialog_hack, _hs_type_boolean, &loud_dialog_hack);
HS_GLOBAL_EXTERNAL(sound_gain_under_dialog, _hs_type_real, &sound_gain_under_dialog);
HS_GLOBAL_EXTERNAL(sound_global_room_gain, _hs_type_real, &sound_global_room_gain);
HS_GLOBAL_EXTERNAL(display_sound_cache_usage, _hs_type_boolean, &display_sound_cache_usage);
HS_GLOBAL_EXTERNAL(debug_speaker_output_peak, _hs_type_boolean, &debug_speaker_output_peak);
HS_GLOBAL_EXTERNAL(debug_speaker_output_rms, _hs_type_boolean, &debug_speaker_output_rms);
HS_GLOBAL_EXTERNAL(use_player_spatialization, _hs_type_boolean, &use_player_spatialization);
HS_GLOBAL_EXTERNAL(debug_sound_reference_counts, _hs_type_boolean, &debug_sound_reference_counts);
HS_GLOBAL_EXTERNAL(debug_sound_environment, _hs_type_boolean, &debug_sound_environment);
HS_GLOBAL_EXTERNAL(object_light_ambient_base, _hs_type_real, &object_light_ambient_base);
HS_GLOBAL_EXTERNAL(object_light_ambient_scale, _hs_type_real, &object_light_ambient_scale);
HS_GLOBAL_EXTERNAL(object_light_secondary_scale, _hs_type_real, &object_light_secondary_scale);
HS_GLOBAL_EXTERNAL(object_light_secondary_direction_lerp, _hs_type_real, &object_light_secondary_direction_lerp);
HS_GLOBAL_EXTERNAL(object_light_interpolate, _hs_type_boolean, &object_light_interpolate);
HS_GLOBAL_EXTERNAL(object_light_accuracy_lower_bound, _hs_type_real, &object_light_accuracy_lower_bound);
HS_GLOBAL_EXTERNAL(object_light_accuracy_upper_bound, _hs_type_real, &object_light_accuracy_upper_bound);
HS_GLOBAL_EXTERNAL(object_light_accuracy_exponent, _hs_type_real, &object_light_accuracy_exponent);
HS_GLOBAL_EXTERNAL(object_light_local_basis, _hs_type_boolean, &object_light_debug_local_light_basis);
HS_GLOBAL_EXTERNAL(rider_ejection, _hs_type_boolean, &rider_ejection);
HS_GLOBAL_EXTERNAL(stun_enable, _hs_type_boolean, &stun_enable);
HS_GLOBAL_EXTERNAL(collision_log_render, _hs_type_boolean, &collision_log_render_enable);
HS_GLOBAL_EXTERNAL(collision_log_detailed, _hs_type_boolean, &collision_log_detailed);
HS_GLOBAL_EXTERNAL(collision_log_extended, _hs_type_boolean, &collision_log_extended);
HS_GLOBAL_EXTERNAL(collision_log_totals_only, _hs_type_boolean, &collision_log_totals_only);
HS_GLOBAL_EXTERNAL(collision_log_time, _hs_type_boolean, &collision_log_time);
HS_GLOBAL_EXTERNAL(havok_collision_tolerance, _hs_type_real, &g_havok_collision_tolerance);
HS_GLOBAL_EXTERNAL(havok_debug_mode, _hs_type_long_integer, &g_havok_debug_mode);
HS_GLOBAL_EXTERNAL(havok_environment_type, _hs_type_long_integer, &g_havok_environment_type);
HS_GLOBAL_EXTERNAL(havok_shape_radius, _hs_type_real, &g_havok_shape_radius);
HS_GLOBAL_EXTERNAL(havok_memory_statistics, _hs_type_boolean, &g_havok_memory_statistics);
HS_GLOBAL_EXTERNAL(havok_jumping_beans, _hs_type_boolean, &g_havok_jumping_beans);
HS_GLOBAL_EXTERNAL(profile_enable, _hs_type_boolean, &profile_global_enable);
HS_GLOBAL_EXTERNAL(profile_graph, _hs_type_boolean, &profile_graph);
HS_GLOBAL_EXTERNAL(profile_graph_zoom, _hs_type_real, &profile_graph_zoom);
HS_GLOBAL_EXTERNAL(profile_graph_speed, _hs_type_real, &profile_graph_speed);
HS_GLOBAL_EXTERNAL(profile_list, _hs_type_boolean, &profile_list);
HS_GLOBAL_EXTERNAL(profile_list_count, _hs_type_long_integer, &profile_list_count);
HS_GLOBAL_EXTERNAL(profile_summary, _hs_type_boolean, &profile_summary_enabled);
HS_GLOBAL_EXTERNAL(profile_rasterizer, _hs_type_boolean, &profile_rasterizer_enabled);
HS_GLOBAL_EXTERNAL(model_animation_compression, _hs_type_boolean, &hs_model_animation_compression_enabled);
HS_GLOBAL_EXTERNAL(model_animation_data_compressed_size, _hs_type_long_integer, &hs_model_animation_data_compressed_size);
HS_GLOBAL_EXTERNAL(model_animation_data_uncompressed_size, _hs_type_long_integer, &hs_model_animation_data_uncompressed_size);
HS_GLOBAL_EXTERNAL(model_animation_data_compression_savings_in_bytes, _hs_type_long_integer, &hs_model_animation_data_compression_savings_in_bytes);
HS_GLOBAL_EXTERNAL(model_animation_data_compression_savings_in_bytes_at_import, _hs_type_long_integer, &hs_model_animation_data_compression_savings_in_bytes_at_import);
HS_GLOBAL_EXTERNAL(model_animation_data_compression_savings_in_percent, _hs_type_real, &hs_model_animation_data_compression_savings_in_percent);
HS_GLOBAL_EXTERNAL(model_animation_bullshit0, _hs_type_long_integer, &hs_model_animation_bullshit[0]);
HS_GLOBAL_EXTERNAL(model_animation_bullshit1, _hs_type_long_integer, &hs_model_animation_bullshit[1]);
HS_GLOBAL_EXTERNAL(model_animation_bullshit2, _hs_type_long_integer, &hs_model_animation_bullshit[2]);
HS_GLOBAL_EXTERNAL(model_animation_bullshit3, _hs_type_long_integer, &hs_model_animation_bullshit[3]);
HS_GLOBAL_EXTERNAL(debug_sprites, _hs_type_boolean, &debug_sprites);
HS_GLOBAL_EXTERNAL(debug_portals, _hs_type_boolean, &debug_portals);
HS_GLOBAL_EXTERNAL(debug_spherical_projection_select, _hs_type_boolean, &debug_spherical_projection_select);
HS_GLOBAL_EXTERNAL(debug_spherical_projection_index, _hs_type_long_integer, &debug_spherical_projection_index);
HS_GLOBAL_EXTERNAL(render_environment, _hs_type_boolean, &render_environment_enabled);
HS_GLOBAL_EXTERNAL(render_objects, _hs_type_boolean, &render_objects_enabled);
HS_GLOBAL_EXTERNAL(render_sky, _hs_type_boolean, &render_sky_enabled);
HS_GLOBAL_EXTERNAL(render_fog, _hs_type_boolean, &render_fog_enabled);
HS_GLOBAL_EXTERNAL(render_lens_flares, _hs_type_boolean, &render_lens_flares_enabled);
HS_GLOBAL_EXTERNAL(render_lights, _hs_type_boolean, &render_lights_enabled);
HS_GLOBAL_EXTERNAL(render_decals, _hs_type_boolean, &render_decals_enabled);
HS_GLOBAL_EXTERNAL(render_contrails, _hs_type_boolean, &render_contrails_enabled);
HS_GLOBAL_EXTERNAL(render_particles, _hs_type_boolean, &render_particles_enabled);
HS_GLOBAL_EXTERNAL(render_psystems, _hs_type_boolean, &render_particle_systems_enabled);
HS_GLOBAL_EXTERNAL(render_wsystems, _hs_type_boolean, &render_weather_particle_systems_enabled);
HS_GLOBAL_EXTERNAL(render_old_rasterizer, _hs_type_boolean, &render_old_rasterizer);
HS_GLOBAL_EXTERNAL(render_submit_profile, _hs_type_boolean, &render_submit_profile_enabled);
HS_GLOBAL_EXTERNAL(render_submit_unordered, _hs_type_boolean, &render_submit_unordered_enabled);
HS_GLOBAL_EXTERNAL(debug_inactive_objects, _hs_type_boolean, &debug_inactive_objects);
HS_GLOBAL_EXTERNAL(render_use_full_pvs, _hs_type_boolean, &render_use_full_pvs);
HS_GLOBAL_EXTERNAL(render_light_traversal, _hs_type_boolean, &render_light_traversal);
HS_GLOBAL_EXTERNAL(render_default_lighting, _hs_type_boolean, &render_default_lighting);
HS_GLOBAL_EXTERNAL(render_default_lighting_at_console, _hs_type_boolean, &render_default_lighting_at_console);
HS_GLOBAL_EXTERNAL(render_default_lighting_automatic, _hs_type_boolean, &render_default_lighting_automatic);
HS_GLOBAL_EXTERNAL(render_light_restrict_by_light_index, _hs_type_long_integer, &render_light_restrict_by_light_index);
HS_GLOBAL_EXTERNAL(render_lod_cpu_memory_limit, _hs_type_long_integer, &render_lod_debug_globals.maximum_CPU_memory_in_kilobytes);
HS_GLOBAL_EXTERNAL(render_lod_gpu_memory_limit, _hs_type_long_integer, &render_lod_debug_globals.maximum_GPU_memory_in_kilobytes);
HS_GLOBAL_EXTERNAL(render_lod_gpu_frontend_limit, _hs_type_real, &render_lod_debug_globals.maximum_GPU_frontend_cost);
HS_GLOBAL_EXTERNAL(render_lod_simple_benefit, _hs_type_boolean, &render_lod_debug_globals.ignore_cost_benefit);
HS_GLOBAL_EXTERNAL(render_lod_force_level_of_detail, _hs_type_long_integer, &render_lod_debug_globals.forced_level_of_detail);
HS_GLOBAL_EXTERNAL(render_lod_distance_scale, _hs_type_real, &render_lod_debug_globals.lod_distance_scale);
HS_GLOBAL_EXTERNAL(visibility_debug_region_projections, _hs_type_boolean, &visibility_debug_region_projections);
HS_GLOBAL_EXTERNAL(visibility_debug_working_portals, _hs_type_boolean, &visibility_debug_working_portals);
HS_GLOBAL_EXTERNAL(visibility_debug_region_volumes, _hs_type_boolean, &visibility_debug_region_volumes);
HS_GLOBAL_EXTERNAL(visibility_debug_volume_intersections, _hs_type_boolean, &visibility_debug_volume_intersections);
HS_GLOBAL_EXTERNAL(visibility_debug_region_volumes_by_cluster_index, _hs_type_boolean, &visibility_debug_region_volumes_by_cluster_index);
HS_GLOBAL_EXTERNAL(visibility_debug_region_volumes_cluster_index, _hs_type_long_integer, &visibility_debug_region_volumes_cluster_index);
HS_GLOBAL_EXTERNAL(visibility_debug_portals, _hs_type_boolean, &visibility_debug_portals);
HS_GLOBAL_EXTERNAL(visibility_debug_subcluster_lighting, _hs_type_boolean, &visibility_debug_subcluster_lighting);
HS_GLOBAL_EXTERNAL(visibility_debug_subcluster_cycle, _hs_type_boolean, &visibility_debug_subcluster_cycle);
HS_GLOBAL_EXTERNAL(visibility_debug_subcluster_lighting_text_list, _hs_type_boolean, &visibility_debug_subcluster_lighting_text_list);
HS_GLOBAL_EXTERNAL(visibility_dont_use_precomputed_lights, _hs_type_boolean, &visibility_dont_use_precomputed_lights);
HS_GLOBAL_EXTERNAL(visibility_perform_final_checks, _hs_type_boolean, &visibility_perform_final_checks);
HS_GLOBAL_EXTERNAL(visibility_merge_working_portals, _hs_type_boolean, &visibility_merge_working_portals);
HS_GLOBAL_EXTERNAL(visibility_merge_fudge_factor, _hs_type_real, &visibility_merge_fudge_factor);
HS_GLOBAL_EXTERNAL(visibility_disable_traversal_order_sorting, _hs_type_boolean, &visibility_disable_traversal_order_sorting);
HS_GLOBAL_EXTERNAL(error_geometry_draw_names, _hs_type_boolean, &error_geometry_draw_names);
HS_GLOBAL_EXTERNAL(error_geometry_tangent_space, _hs_type_long_integer, &error_geometry_tangent_space);
HS_GLOBAL_EXTERNAL(debug_objects, _hs_type_boolean, &debug_objects);
HS_GLOBAL_EXTERNAL(debug_objects_position_velocity, _hs_type_boolean, &debug_objects_position_velocity);
HS_GLOBAL_EXTERNAL(debug_objects_root_node, _hs_type_boolean, &debug_objects_root_node);
HS_GLOBAL_EXTERNAL(debug_objects_bounding_spheres, _hs_type_boolean, &debug_objects_bounding_spheres);
HS_GLOBAL_EXTERNAL(debug_objects_render_models, _hs_type_boolean, &debug_objects_render_models);
HS_GLOBAL_EXTERNAL(debug_objects_collision_models, _hs_type_boolean, &debug_objects_collision_models);
HS_GLOBAL_EXTERNAL(debug_objects_physics, _hs_type_boolean, &debug_objects_physics);
HS_GLOBAL_EXTERNAL(debug_objects_physics_models, _hs_type_boolean, &debug_objects_physics_models);
HS_GLOBAL_EXTERNAL(debug_objects_names, _hs_type_boolean, &debug_objects_names);
HS_GLOBAL_EXTERNAL(debug_objects_functions, _hs_type_boolean, &debug_objects_functions);
HS_GLOBAL_EXTERNAL(debug_objects_pathfinding_spheres, _hs_type_boolean, &debug_objects_pathfinding_spheres);
HS_GLOBAL_EXTERNAL(debug_objects_unit_vectors, _hs_type_boolean, &debug_objects_unit_vectors);
HS_GLOBAL_EXTERNAL(debug_objects_unit_seats, _hs_type_boolean, &debug_objects_unit_seats);
HS_GLOBAL_EXTERNAL(debug_objects_unit_mouth_apeture, _hs_type_boolean, &debug_objects_unit_mouth_apeture);
HS_GLOBAL_EXTERNAL(debug_objects_unit_firing, _hs_type_boolean, &debug_objects_unit_firing);
HS_GLOBAL_EXTERNAL(debug_objects_unit_state, _hs_type_boolean, &debug_objects_unit_state);
HS_GLOBAL_EXTERNAL(debug_objects_biped_physics_pills, _hs_type_boolean, &debug_objects_biped_physics_pills);
HS_GLOBAL_EXTERNAL(debug_objects_biped_autoaim_pills, _hs_type_boolean, &debug_objects_biped_autoaim_pills);
HS_GLOBAL_EXTERNAL(debug_objects_vehicle_powered_mass_points, _hs_type_boolean, &debug_objects_vehicle_powered_mass_points);
HS_GLOBAL_EXTERNAL(debug_objects_devices, _hs_type_boolean, &debug_objects_devices);
HS_GLOBAL_EXTERNAL(render_model_nodes, _hs_type_boolean, &debug_render_model_nodes);
HS_GLOBAL_EXTERNAL(render_model_point_counts, _hs_type_boolean, &debug_render_model_point_counts);
HS_GLOBAL_EXTERNAL(render_model_vertex_counts, _hs_type_boolean, &debug_render_model_vertex_counts);
HS_GLOBAL_EXTERNAL(render_model_names, _hs_type_boolean, &debug_render_model_names);
HS_GLOBAL_EXTERNAL(render_model_triangle_counts, _hs_type_boolean, &debug_render_model_triangle_counts);
HS_GLOBAL_EXTERNAL(render_model_collision_vertex_counts, _hs_type_boolean, &debug_render_model_collision_vertex_counts);
HS_GLOBAL_EXTERNAL(render_model_collision_surface_counts, _hs_type_boolean, &debug_render_model_collision_surface_counts);
HS_GLOBAL_EXTERNAL(render_model_texture_usage, _hs_type_boolean, &debug_render_model_texture_usage);
HS_GLOBAL_EXTERNAL(render_model_geometry_usage, _hs_type_boolean, &debug_render_model_geometry_usage);
HS_GLOBAL_EXTERNAL(render_model_cost, _hs_type_boolean, &debug_render_model_all_costs);
HS_GLOBAL_EXTERNAL(render_model_markers, _hs_type_boolean, &debug_render_model_markers);
HS_GLOBAL_EXTERNAL(render_model_no_geometry, _hs_type_boolean, &debug_render_model_no_geometry);
HS_GLOBAL_EXTERNAL(render_model_skinning_disable, _hs_type_boolean, &debug_render_model_skinning_disable);
HS_GLOBAL_EXTERNAL(debug_damage, _hs_type_boolean, &debug_damage);
HS_GLOBAL_EXTERNAL(debug_damage_verbose, _hs_type_boolean, &debug_damage_verbose);
HS_GLOBAL_EXTERNAL(debug_damage_disable_damage_info, _hs_type_boolean, &debug_damage_disable_damage_info);
HS_GLOBAL_EXTERNAL(debug_scripting, _hs_type_boolean, &debug_scripting);
HS_GLOBAL_EXTERNAL(debug_trigger_volumes, _hs_type_boolean, &debug_trigger_volumes);
HS_GLOBAL_EXTERNAL(debug_point_physics, _hs_type_boolean, &debug_point_physics);
HS_GLOBAL_EXTERNAL(debug_physics_disable_penetration_freeze, _hs_type_boolean, &debug_physics_disable_penetration_freeze);
HS_GLOBAL_EXTERNAL(debug_motion_sensor_draw_all_units, _hs_type_boolean, &debug_motion_sensor_draw_all_units);
HS_GLOBAL_EXTERNAL(collision_debug, _hs_type_boolean, &collision_debug);
HS_GLOBAL_EXTERNAL(collision_debug_spray, _hs_type_boolean, &collision_debug_spray);
HS_GLOBAL_EXTERNAL(collision_debug_features, _hs_type_boolean, &collision_debug_features);
HS_GLOBAL_EXTERNAL(collision_debug_repeat, _hs_type_boolean, &collision_debug_repeat);
HS_GLOBAL_EXTERNAL(collision_debug_flag_front_facing_surfaces, _hs_type_boolean, &collision_debug_flag_front_facing_surfaces);
HS_GLOBAL_EXTERNAL(collision_debug_flag_back_facing_surfaces, _hs_type_boolean, &collision_debug_flag_back_facing_surfaces);
HS_GLOBAL_EXTERNAL(collision_debug_flag_ignore_two_sided_surfaces, _hs_type_boolean, &collision_debug_flag_ignore_two_sided_surfaces);
HS_GLOBAL_EXTERNAL(collision_debug_flag_ignore_invisible_surfaces, _hs_type_boolean, &collision_debug_flag_ignore_invisible_surfaces);
HS_GLOBAL_EXTERNAL(collision_debug_flag_ignore_breakable_surfaces, _hs_type_boolean, &collision_debug_flag_ignore_breakable_surfaces);
HS_GLOBAL_EXTERNAL(collision_debug_flag_structure, _hs_type_boolean, &collision_debug_flag_structure);
HS_GLOBAL_EXTERNAL(collision_debug_flag_media, _hs_type_boolean, &collision_debug_flag_media);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects, _hs_type_boolean, &collision_debug_flag_objects);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_bipeds, _hs_type_boolean, &collision_debug_flag_objects_bipeds);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_vehicles, _hs_type_boolean, &collision_debug_flag_objects_vehicles);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_weapons, _hs_type_boolean, &collision_debug_flag_objects_weapons);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_equipment, _hs_type_boolean, &collision_debug_flag_objects_equipment);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_projectiles, _hs_type_boolean, &collision_debug_flag_objects_projectiles);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_scenery, _hs_type_boolean, &collision_debug_flag_objects_scenery);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_machines, _hs_type_boolean, &collision_debug_flag_objects_machines);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_controls, _hs_type_boolean, &collision_debug_flag_objects_controls);
HS_GLOBAL_EXTERNAL(collision_debug_flag_objects_light_fixtures, _hs_type_boolean, &collision_debug_flag_objects_light_fixtures);
HS_GLOBAL_EXTERNAL(collision_debug_flag_try_to_keep_location_valid, _hs_type_boolean, &collision_debug_flag_try_to_keep_location_valid);
HS_GLOBAL_EXTERNAL(collision_debug_flag_skip_passthrough_bipeds, _hs_type_boolean, &collision_debug_flag_skip_passthrough_bipeds);
HS_GLOBAL_EXTERNAL(collision_debug_flag_use_vehicle_physics, _hs_type_boolean, &collision_debug_flag_use_vehicle_physics);
HS_GLOBAL_EXTERNAL(collision_debug_flag_ignore_cinematic_objects, _hs_type_boolean, &collision_debug_flag_ignore_cinematic_objects);
HS_GLOBAL_EXTERNAL(collision_debug_point_x, _hs_type_real, &collision_debug_point.x);
HS_GLOBAL_EXTERNAL(collision_debug_point_y, _hs_type_real, &collision_debug_point.y);
HS_GLOBAL_EXTERNAL(collision_debug_point_z, _hs_type_real, &collision_debug_point.z);
HS_GLOBAL_EXTERNAL(collision_debug_vector_i, _hs_type_real, &collision_debug_vector.i);
HS_GLOBAL_EXTERNAL(collision_debug_vector_j, _hs_type_real, &collision_debug_vector.j);
HS_GLOBAL_EXTERNAL(collision_debug_vector_k, _hs_type_real, &collision_debug_vector.k);
HS_GLOBAL_EXTERNAL(collision_debug_length, _hs_type_real, &collision_debug_length);
HS_GLOBAL_EXTERNAL(collision_debug_width, _hs_type_real, &collision_debug_width);
HS_GLOBAL_EXTERNAL(collision_debug_height, _hs_type_real, &collision_debug_height);
HS_GLOBAL_EXTERNAL(collision_debug_phantom_bsp, _hs_type_boolean, &collision_debug_phantom_bsp);
HS_GLOBAL_EXTERNAL(debug_obstacle_path, _hs_type_boolean, &debug_obstacle_path);
HS_GLOBAL_EXTERNAL(debug_obstacle_path_on_failure, _hs_type_boolean, &debug_obstacle_path_on_failure);
HS_GLOBAL_EXTERNAL(debug_obstacle_path_start_point_x, _hs_type_real, &debug_obstacle_path_start_point.x);
HS_GLOBAL_EXTERNAL(debug_obstacle_path_start_point_y, _hs_type_real, &debug_obstacle_path_start_point.y);
HS_GLOBAL_EXTERNAL(debug_obstacle_path_start_sector_index, _hs_type_long_integer, &debug_obstacle_path_start_sector_index);
HS_GLOBAL_EXTERNAL(debug_obstacle_path_goal_point_x, _hs_type_real, &debug_obstacle_path_goal_point.x);
HS_GLOBAL_EXTERNAL(debug_obstacle_path_goal_point_y, _hs_type_real, &debug_obstacle_path_goal_point.y);
HS_GLOBAL_EXTERNAL(debug_obstacle_path_goal_sector_index, _hs_type_long_integer, &debug_obstacle_path_goal_sector_index);
HS_GLOBAL_EXTERNAL(debug_camera, _hs_type_boolean, &debug_camera);
HS_GLOBAL_EXTERNAL(debug_tangent_space, _hs_type_boolean, &debug_tangent_space);
HS_GLOBAL_EXTERNAL(debug_player, _hs_type_boolean, &debug_player);
HS_GLOBAL_EXTERNAL(debug_structure, _hs_type_boolean, &debug_structure);
HS_GLOBAL_EXTERNAL(debug_structure_automatic, _hs_type_boolean, &debug_structure_automatic);
HS_GLOBAL_EXTERNAL(debug_structure_surface_references, _hs_type_boolean, &debug_structure_surface_references);
HS_GLOBAL_EXTERNAL(debug_subclusters, _hs_type_boolean, &debug_subclusters);
HS_GLOBAL_EXTERNAL(debug_bsp, _hs_type_boolean, &debug_bsp);
HS_GLOBAL_EXTERNAL(debug_input, _hs_type_boolean, &debug_input);
HS_GLOBAL_EXTERNAL(debug_permanent_decals, _hs_type_boolean, &debug_permanent_decals);
HS_GLOBAL_EXTERNAL(debug_vector_palette, _hs_type_boolean, &debug_vector_palette);
HS_GLOBAL_EXTERNAL(debug_leaf0_index, _hs_type_long_integer, &debug_leaf0_index);
HS_GLOBAL_EXTERNAL(debug_leaf1_index, _hs_type_long_integer, &debug_leaf1_index);
HS_GLOBAL_EXTERNAL(debug_leaf_connection_index, _hs_type_long_integer, &debug_leaf_connection_index);
HS_GLOBAL_EXTERNAL(debug_cluster_index, _hs_type_long_integer, &debug_cluster_index);
HS_GLOBAL_EXTERNAL(debug_fog_planes, _hs_type_boolean, &debug_fog_planes);
HS_GLOBAL_EXTERNAL(breakable_surfaces, _hs_type_boolean, &breakable_surface_effect_enabled);
HS_GLOBAL_EXTERNAL(decals, _hs_type_boolean, &decals_enabled);
HS_GLOBAL_EXTERNAL(debug_decals, _hs_type_boolean, &debug_decals);
HS_GLOBAL_EXTERNAL(debug_object_lights, _hs_type_boolean, &debug_object_lights);
HS_GLOBAL_EXTERNAL(debug_lights, _hs_type_boolean, &debug_lights);
HS_GLOBAL_EXTERNAL(debug_lightmap_sampling, _hs_type_boolean, &debug_lightmap_sampling);
HS_GLOBAL_EXTERNAL(debug_biped_physics, _hs_type_boolean, &debug_biped_physics);
HS_GLOBAL_EXTERNAL(debug_biped_skip_update, _hs_type_boolean, &debug_biped_skip_update);
HS_GLOBAL_EXTERNAL(debug_biped_skip_collision, _hs_type_boolean, &debug_biped_skip_collision);
HS_GLOBAL_EXTERNAL(debug_biped_limp_body_disable, _hs_type_boolean, &debug_biped_limp_body_disable);
HS_GLOBAL_EXTERNAL(debug_collision_skip_objects, _hs_type_boolean, &debug_collision_skip_objects);
HS_GLOBAL_EXTERNAL(debug_collision_skip_vectors, _hs_type_boolean, &debug_collision_skip_vectors);
HS_GLOBAL_EXTERNAL(debug_material_effects, _hs_type_boolean, &debug_material_effects);
HS_GLOBAL_EXTERNAL(ai_profile_disable, _hs_type_boolean, &ai_profile.disable_ai);
HS_GLOBAL_EXTERNAL(ai_profile_random, _hs_type_boolean, &ai_profile.move_randomly);
HS_GLOBAL_EXTERNAL(ai_show, _hs_type_boolean, &ai_profile.show);
HS_GLOBAL_EXTERNAL(ai_show_stats, _hs_type_boolean, &ai_profile.show_stats);
HS_GLOBAL_EXTERNAL(ai_show_actors, _hs_type_boolean, &ai_profile.show_actors);
HS_GLOBAL_EXTERNAL(ai_show_swarms, _hs_type_boolean, &ai_profile.show_swarms);
HS_GLOBAL_EXTERNAL(ai_show_paths, _hs_type_boolean, &ai_profile.show_paths);
HS_GLOBAL_EXTERNAL(ai_show_line_of_sight, _hs_type_boolean, &ai_profile.show_line_of_sight);
HS_GLOBAL_EXTERNAL(ai_show_prop_types, _hs_type_boolean, &ai_profile.show_prop_types);
HS_GLOBAL_EXTERNAL(ai_show_sound_distance, _hs_type_boolean, &ai_profile.show_sound_distance);
HS_GLOBAL_EXTERNAL(ai_render, _hs_type_boolean, &ai_debug.render);
HS_GLOBAL_EXTERNAL(ai_render_all_actors, _hs_type_boolean, &ai_debug.render_all_actors);
HS_GLOBAL_EXTERNAL(ai_render_inactive_actors, _hs_type_boolean, &ai_debug.render_inactive_actors);
HS_GLOBAL_EXTERNAL(ai_render_lineoffire_crouching, _hs_type_boolean, &ai_debug.render_lineoffire_crouching);
HS_GLOBAL_EXTERNAL(ai_render_lineoffire, _hs_type_boolean, &ai_debug.render_lineoffire);
HS_GLOBAL_EXTERNAL(ai_render_lineofsight, _hs_type_boolean, &ai_debug.render_lineofsight);
HS_GLOBAL_EXTERNAL(ai_render_ballistic_lineoffire, _hs_type_boolean, &ai_debug.render_ballistic_lineoffire);
HS_GLOBAL_EXTERNAL(ai_render_encounter_activeregion, _hs_type_boolean, &ai_debug.render_encounter_activeregion);
HS_GLOBAL_EXTERNAL(ai_render_vision_cones, _hs_type_boolean, &ai_debug.render_vision_cones);
HS_GLOBAL_EXTERNAL(ai_render_current_state, _hs_type_boolean, &ai_debug.render_current_state);
HS_GLOBAL_EXTERNAL(ai_render_detailed_state, _hs_type_boolean, &ai_debug.render_detailed_state);
HS_GLOBAL_EXTERNAL(ai_render_props, _hs_type_boolean, &ai_debug.render_props);
HS_GLOBAL_EXTERNAL(ai_render_props_web, _hs_type_boolean, &ai_debug.render_props_web);
HS_GLOBAL_EXTERNAL(ai_render_props_no_friends, _hs_type_boolean, &ai_debug.render_props_no_friends);
HS_GLOBAL_EXTERNAL(ai_render_props_unreachable, _hs_type_boolean, &ai_debug.render_props_unreachable);
HS_GLOBAL_EXTERNAL(ai_render_props_unopposable, _hs_type_boolean, &ai_debug.render_props_unopposable);
HS_GLOBAL_EXTERNAL(ai_render_props_target_weight, _hs_type_boolean, &ai_debug.render_props_target_weight);
HS_GLOBAL_EXTERNAL(ai_render_idle_look, _hs_type_boolean, &ai_debug.render_idle_look);
HS_GLOBAL_EXTERNAL(ai_render_support_surfaces, _hs_type_boolean, &ai_debug.render_support_surfaces);
HS_GLOBAL_EXTERNAL(ai_render_recent_damage, _hs_type_boolean, &ai_debug.render_recent_damage);
HS_GLOBAL_EXTERNAL(ai_render_threats, _hs_type_boolean, &ai_debug.render_threats);
HS_GLOBAL_EXTERNAL(ai_render_emotions, _hs_type_boolean, &ai_debug.render_emotions);
HS_GLOBAL_EXTERNAL(ai_render_audibility, _hs_type_boolean, &ai_debug.render_audibility);
HS_GLOBAL_EXTERNAL(ai_render_aiming_vectors, _hs_type_boolean, &ai_debug.render_aiming_vectors);
HS_GLOBAL_EXTERNAL(ai_render_secondary_looking, _hs_type_boolean, &ai_debug.render_secondary_looking);
HS_GLOBAL_EXTERNAL(ai_render_targets, _hs_type_boolean, &ai_debug.render_targets);
HS_GLOBAL_EXTERNAL(ai_render_targets_last_visible, _hs_type_boolean, &ai_debug.render_targets_last_visible);
HS_GLOBAL_EXTERNAL(ai_render_states, _hs_type_boolean, &ai_debug.render_states);
HS_GLOBAL_EXTERNAL(ai_render_vitality, _hs_type_boolean, &ai_debug.render_vitality);
HS_GLOBAL_EXTERNAL(ai_render_active_cover_seeking, _hs_type_boolean, &ai_debug.render_active_cover_seeking);
HS_GLOBAL_EXTERNAL(ai_render_evaluations, _hs_type_boolean, &ai_debug.render_evaluations);
HS_GLOBAL_EXTERNAL(ai_render_pursuit, _hs_type_boolean, &ai_debug.render_pursuit);
HS_GLOBAL_EXTERNAL(ai_render_shooting, _hs_type_boolean, &ai_debug.render_shooting);
HS_GLOBAL_EXTERNAL(ai_render_trigger, _hs_type_boolean, &ai_debug.render_trigger);
HS_GLOBAL_EXTERNAL(ai_render_projectile_aiming, _hs_type_boolean, &ai_debug.render_projectile_aiming);
HS_GLOBAL_EXTERNAL(ai_render_aiming_validity, _hs_type_boolean, &ai_debug.render_aiming_validity);
HS_GLOBAL_EXTERNAL(ai_render_speech, _hs_type_boolean, &ai_debug.render_speech);
HS_GLOBAL_EXTERNAL(ai_render_teams, _hs_type_boolean, &ai_debug.render_teams);
HS_GLOBAL_EXTERNAL(ai_render_player_ratings, _hs_type_boolean, &ai_debug.render_player_ratings);
HS_GLOBAL_EXTERNAL(ai_render_spatial_effects, _hs_type_boolean, &ai_debug.render_spatial_effects);
HS_GLOBAL_EXTERNAL(ai_render_firing_positions, _hs_type_boolean, &ai_debug.render_firing_positions);
HS_GLOBAL_EXTERNAL(ai_render_gun_positions, _hs_type_boolean, &ai_debug.render_gun_positions);
HS_GLOBAL_EXTERNAL(ai_render_burst_geometry, _hs_type_boolean, &ai_debug.render_burst_geometry);
HS_GLOBAL_EXTERNAL(ai_render_vehicle_avoidance, _hs_type_boolean, &ai_debug.render_vehicle_avoidance);
HS_GLOBAL_EXTERNAL(ai_render_vehicles_enterable, _hs_type_boolean, &ai_debug.render_vehicles_enterable);
HS_GLOBAL_EXTERNAL(ai_render_melee_check, _hs_type_boolean, &ai_debug.render_melee_check);
HS_GLOBAL_EXTERNAL(ai_render_dialogue_variants, _hs_type_boolean, &ai_debug.render_dialogue_variants);
HS_GLOBAL_EXTERNAL(ai_render_grenades, _hs_type_boolean, &ai_debug.render_grenades);
HS_GLOBAL_EXTERNAL(ai_render_danger_zones, _hs_type_boolean, &ai_debug.render_danger_zones);
HS_GLOBAL_EXTERNAL(ai_render_charge_decisions, _hs_type_boolean, &ai_debug.render_charge_decisions);
HS_GLOBAL_EXTERNAL(ai_render_control, _hs_type_boolean, &ai_debug.render_control);
HS_GLOBAL_EXTERNAL(ai_render_activation, _hs_type_boolean, &ai_debug.render_activation);
HS_GLOBAL_EXTERNAL(ai_render_paths, _hs_type_boolean, &ai_debug.render_paths);
HS_GLOBAL_EXTERNAL(ai_render_paths_selected_only, _hs_type_boolean, &ai_debug.render_paths_selected_only);
HS_GLOBAL_EXTERNAL(ai_render_paths_destination, _hs_type_boolean, &ai_debug.render_paths_destination);
HS_GLOBAL_EXTERNAL(ai_render_paths_raw, _hs_type_boolean, &ai_debug.render_paths_raw);
HS_GLOBAL_EXTERNAL(ai_render_paths_current, _hs_type_boolean, &ai_debug.render_paths_current);
HS_GLOBAL_EXTERNAL(ai_render_paths_failed, _hs_type_boolean, &ai_debug.render_paths_failed);
HS_GLOBAL_EXTERNAL(ai_render_paths_smoothed, _hs_type_boolean, &ai_debug.render_paths_smoothed);
HS_GLOBAL_EXTERNAL(ai_render_paths_avoided, _hs_type_boolean, &ai_debug.render_paths_avoided);
HS_GLOBAL_EXTERNAL(ai_render_paths_avoidance_segment, _hs_type_short_integer, &ai_debug.render_paths_avoidance_segment);
HS_GLOBAL_EXTERNAL(ai_render_paths_avoidance_obstacles, _hs_type_boolean, &ai_debug.render_paths_avoidance_obstacles);
HS_GLOBAL_EXTERNAL(ai_render_paths_avoidance_search, _hs_type_boolean, &ai_debug.render_paths_avoidance_search);
HS_GLOBAL_EXTERNAL(ai_render_paths_nodes, _hs_type_boolean, &ai_debug.render_paths_nodes);
HS_GLOBAL_EXTERNAL(ai_render_paths_nodes_all, _hs_type_boolean, &ai_debug.render_paths_nodes_all);
HS_GLOBAL_EXTERNAL(ai_render_paths_nodes_polygons, _hs_type_boolean, &ai_debug.render_paths_nodes_polygons);
HS_GLOBAL_EXTERNAL(ai_render_paths_nodes_costs, _hs_type_boolean, &ai_debug.render_paths_nodes_costs);
HS_GLOBAL_EXTERNAL(ai_render_paths_nodes_closest, _hs_type_boolean, &ai_debug.render_paths_nodes_closest);
HS_GLOBAL_EXTERNAL(ai_render_player_aiming_blocked, _hs_type_boolean, &ai_debug.render_player_aiming_blocked);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance, _hs_type_boolean, &ai_debug.render_vector_avoidance);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance_rays, _hs_type_boolean, &ai_debug.render_vector_avoidance_rays);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance_sense_t, _hs_type_boolean, &ai_debug.render_vector_avoidance_sense_t);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance_avoid_t, _hs_type_boolean, &ai_debug.render_vector_avoidance_avoid_t);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance_clear_time, _hs_type_boolean, &ai_debug.render_vector_avoidance_clear_time);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance_weights, _hs_type_boolean, &ai_debug.render_vector_avoidance_weights);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance_objects, _hs_type_boolean, &ai_debug.render_vector_avoidance_objects);
HS_GLOBAL_EXTERNAL(ai_render_vector_avoidance_intermediate, _hs_type_boolean, &ai_debug.render_vector_avoidance_intermediate);
HS_GLOBAL_EXTERNAL(ai_render_postcombat, _hs_type_boolean, &ai_debug.render_postcombat);
HS_GLOBAL_EXTERNAL(ai_render_clumps, _hs_type_boolean, &ai_debug.render_clumps);
HS_GLOBAL_EXTERNAL(ai_render_clump_props, _hs_type_boolean, &ai_debug.render_clump_props);
HS_GLOBAL_EXTERNAL(ai_render_sectors, _hs_type_boolean, &ai_debug.render_sectors);
HS_GLOBAL_EXTERNAL(ai_render_sector_bsps, _hs_type_boolean, &ai_debug.render_sector_bsps);
HS_GLOBAL_EXTERNAL(ai_render_sector_link_errors, _hs_type_boolean, &ai_debug.render_sector_link_errors);
HS_GLOBAL_EXTERNAL(ai_render_intersection_links, _hs_type_boolean, &ai_debug.render_intersection_links);
HS_GLOBAL_EXTERNAL(ai_render_non_walkable_sectors, _hs_type_boolean, &ai_debug.render_non_walkable_sectors);
HS_GLOBAL_EXTERNAL(ai_render_sector_geometry_errors, _hs_type_boolean, &ai_debug.render_sector_geometry_errors);
HS_GLOBAL_EXTERNAL(ai_pathfinding_generation_verbose, _hs_type_boolean, &ai_debug.pathfinding_generation_verbose);
HS_GLOBAL_EXTERNAL(ai_render_sectors_range_max, _hs_type_long_integer, &ai_debug.render_sectors_max);
HS_GLOBAL_EXTERNAL(ai_render_sectors_range_min, _hs_type_long_integer, &ai_debug.render_sectors_min);
HS_GLOBAL_EXTERNAL(ai_render_link_specific, _hs_type_long_integer, &ai_debug.render_link_specific);
HS_GLOBAL_EXTERNAL(ai_render_links, _hs_type_boolean, &ai_debug.render_links);
HS_GLOBAL_EXTERNAL(ai_orders_print_entries, _hs_type_boolean, &ai_debug.orders_print_entries);
HS_GLOBAL_EXTERNAL(ai_orders_print_entries_verbose, _hs_type_boolean, &ai_debug.orders_print_entries_verbose);
HS_GLOBAL_EXTERNAL(ai_render_orders, _hs_type_boolean, &ai_debug.render_orders);
HS_GLOBAL_EXTERNAL(ai_render_behavior_stack, _hs_type_boolean, &ai_debug.render_behavior_stack);
HS_GLOBAL_EXTERNAL(ai_render_combat_status, _hs_type_boolean, &ai_debug.render_combat_status);
HS_GLOBAL_EXTERNAL(ai_render_decisions, _hs_type_boolean, &ai_debug.render_decisions);
HS_GLOBAL_EXTERNAL(ai_render_command_scripts, _hs_type_boolean, &ai_debug.render_command_scripts);
HS_GLOBAL_EXTERNAL(ai_hide_actor_errors, _hs_type_boolean, &ai_debug.hide_actor_errors);
HS_GLOBAL_EXTERNAL(ai_debug_tracking_data, _hs_type_boolean, &ai_debug.debug_tracking_data);
HS_GLOBAL_EXTERNAL(ai_debug_perception_data, _hs_type_boolean, &ai_debug.debug_perception_data);
HS_GLOBAL_EXTERNAL(ai_debug_combat_status, _hs_type_boolean, &ai_debug.debug_combat_status);
HS_GLOBAL_EXTERNAL(ai_render_tracked_props, _hs_type_boolean, &ai_debug.render_tracked_props);
HS_GLOBAL_EXTERNAL(ai_render_joint_behaviors, _hs_type_boolean, &ai_debug.render_joint_behaviors);
HS_GLOBAL_EXTERNAL(ai_debug_prop_refresh, _hs_type_boolean, &ai_debug.debug_prop_refresh);
HS_GLOBAL_EXTERNAL(ai_current_squad, _hs_type_ai, &global_script_context.current_squad_index);
HS_GLOBAL_EXTERNAL(ai_current_actor, _hs_type_ai, &global_script_context.current_actor_index);
HS_GLOBAL_EXTERNAL(ai_render_vehicle_turns, _hs_type_boolean, &ai_debug.render_vehicle_turns);
HS_GLOBAL_EXTERNAL(ai_render_discarded_firing_positions, _hs_type_boolean, &ai_debug.render_discarded_firing_positions);
HS_GLOBAL_EXTERNAL(ai_inspect_avoidance_failure, _hs_type_boolean, &ai_debug.inspect_avoidance_failure);
HS_GLOBAL_EXTERNAL(ai_render_action_selection_failure, _hs_type_boolean, &ai_debug.render_action_selection_failure);
HS_GLOBAL_EXTERNAL(ai_print_pursuit_checks, _hs_type_boolean, &ai_debug.print_pursuit_checks);
HS_GLOBAL_EXTERNAL(ai_print_rules, _hs_type_boolean, &ai_debug.print_rules);
HS_GLOBAL_EXTERNAL(ai_print_rule_values, _hs_type_boolean, &ai_debug.print_rule_values);
HS_GLOBAL_EXTERNAL(ai_print_major_upgrade, _hs_type_boolean, &ai_debug.print_major_upgrade);
HS_GLOBAL_EXTERNAL(ai_print_respawn, _hs_type_boolean, &ai_debug.print_respawn);
HS_GLOBAL_EXTERNAL(ai_print_evaluation_statistics, _hs_type_boolean, &ai_debug.print_evaluation_statistics);
HS_GLOBAL_EXTERNAL(ai_print_communication, _hs_type_boolean, &ai_debug.print_communication);
HS_GLOBAL_EXTERNAL(ai_print_communication_player, _hs_type_boolean, &ai_debug.print_communication_player);
HS_GLOBAL_EXTERNAL(ai_print_vocalizations, _hs_type_boolean, &ai_debug.print_vocalizations);
HS_GLOBAL_EXTERNAL(ai_print_placement, _hs_type_boolean, &ai_debug.print_placement);
HS_GLOBAL_EXTERNAL(ai_print_speech, _hs_type_boolean, &ai_debug.print_speech);
HS_GLOBAL_EXTERNAL(ai_print_speech_timers, _hs_type_boolean, &ai_debug.print_speech_timers);
HS_GLOBAL_EXTERNAL(ai_print_allegiance, _hs_type_boolean, &ai_debug.print_allegiance);
HS_GLOBAL_EXTERNAL(ai_print_lost_speech, _hs_type_boolean, &ai_debug.print_lost_speech);
HS_GLOBAL_EXTERNAL(ai_print_migration, _hs_type_boolean, &ai_debug.print_migration);
HS_GLOBAL_EXTERNAL(ai_print_automatic_migration, _hs_type_boolean, &ai_debug.print_automatic_migration);
HS_GLOBAL_EXTERNAL(ai_print_scripting, _hs_type_boolean, &ai_debug.print_scripting);
HS_GLOBAL_EXTERNAL(ai_print_surprise, _hs_type_boolean, &ai_debug.print_surprise);
HS_GLOBAL_EXTERNAL(ai_print_command_lists, _hs_type_boolean, &ai_debug.print_command_lists);
HS_GLOBAL_EXTERNAL(ai_print_damage_modifiers, _hs_type_boolean, &ai_debug.print_damage_modifiers);
HS_GLOBAL_EXTERNAL(ai_print_secondary_looking, _hs_type_boolean, &ai_debug.print_secondary_looking);
HS_GLOBAL_EXTERNAL(ai_print_oversteer, _hs_type_boolean, &ai_debug.print_oversteer);
HS_GLOBAL_EXTERNAL(ai_print_conversations, _hs_type_boolean, &ai_debug.print_conversations);
HS_GLOBAL_EXTERNAL(ai_print_killing_sprees, _hs_type_boolean, &ai_debug.print_killing_sprees);
HS_GLOBAL_EXTERNAL(ai_print_acknowledgement, _hs_type_boolean, &ai_debug.print_acknowledgement);
HS_GLOBAL_EXTERNAL(ai_print_unfinished_paths, _hs_type_boolean, &ai_debug.print_unfinished_paths);
HS_GLOBAL_EXTERNAL(ai_print_bsp_transition, _hs_type_boolean, &ai_debug.print_bsp_transition);
HS_GLOBAL_EXTERNAL(ai_print_uncovering, _hs_type_boolean, &ai_debug.print_uncovering);
HS_GLOBAL_EXTERNAL(ai_debug_fast_los, _hs_type_boolean, &ai_debug.fast_los);
HS_GLOBAL_EXTERNAL(ai_debug_oversteer_disable, _hs_type_boolean, &ai_debug.oversteer_disable);
HS_GLOBAL_EXTERNAL(ai_debug_evaluate_all_positions, _hs_type_boolean, &ai_debug.evaluate_all_positions);
HS_GLOBAL_EXTERNAL(ai_debug_path, _hs_type_boolean, &ai_debug.path_enable);
HS_GLOBAL_EXTERNAL(ai_debug_path_start_freeze, _hs_type_boolean, &ai_debug.path_start_freeze);
HS_GLOBAL_EXTERNAL(ai_debug_path_end_freeze, _hs_type_boolean, &ai_debug.path_end_freeze);
HS_GLOBAL_EXTERNAL(ai_debug_path_flood, _hs_type_boolean, &ai_debug.path_flood);
HS_GLOBAL_EXTERNAL(ai_debug_path_maximum_radius, _hs_type_real, &ai_debug.path_maximum_radius);
HS_GLOBAL_EXTERNAL(ai_debug_path_attractor, _hs_type_boolean, &ai_debug.path_attractor);
HS_GLOBAL_EXTERNAL(ai_debug_path_attractor_radius, _hs_type_real, &ai_debug.path_attractor_radius);
HS_GLOBAL_EXTERNAL(ai_debug_path_attractor_weight, _hs_type_real, &ai_debug.path_attractor_weight);
HS_GLOBAL_EXTERNAL(ai_debug_path_accept_radius, _hs_type_real, &ai_debug.path_accept_radius);
HS_GLOBAL_EXTERNAL(ai_debug_ballistic_lineoffire_freeze, _hs_type_boolean, &ai_debug.ballistic_lineoffire_freeze);
HS_GLOBAL_EXTERNAL(ai_debug_communication_random_disabled, _hs_type_boolean, &ai_debug.communication_random_disabled);
HS_GLOBAL_EXTERNAL(ai_debug_communication_timeout_disabled, _hs_type_boolean, &ai_debug.communication_timeout_disabled);
HS_GLOBAL_EXTERNAL(ai_debug_communication_unit_repeat_disabled, _hs_type_boolean, &ai_debug.communication_unit_repeat_disabled);
HS_GLOBAL_EXTERNAL(ai_debug_communication_focus_enable, _hs_type_boolean, &ai_debug.communication_focus_enable);
HS_GLOBAL_EXTERNAL(ai_debug_blind, _hs_type_boolean, &ai_debug.blind);
HS_GLOBAL_EXTERNAL(ai_debug_deaf, _hs_type_boolean, &ai_debug.deaf);
HS_GLOBAL_EXTERNAL(ai_debug_invisible_player, _hs_type_boolean, &ai_debug.invisible_player);
HS_GLOBAL_EXTERNAL(ai_debug_ignore_player, _hs_type_boolean, &ai_debug.ignore_player);
HS_GLOBAL_EXTERNAL(ai_debug_flee_always, _hs_type_boolean, &ai_debug.flee_always);
HS_GLOBAL_EXTERNAL(ai_debug_force_all_active, _hs_type_boolean, &ai_debug.force_all_active);
HS_GLOBAL_EXTERNAL(ai_debug_disable_wounded_sounds, _hs_type_boolean, &ai_debug.disable_wounded_sounds);
HS_GLOBAL_EXTERNAL(ai_debug_force_vocalizations, _hs_type_boolean, &ai_debug.force_vocalizations);
HS_GLOBAL_EXTERNAL(ai_debug_force_crouch, _hs_type_boolean, &ai_debug.force_crouch);
HS_GLOBAL_EXTERNAL(ai_debug_path_disable_smoothing, _hs_type_boolean, &ai_debug.path_disable_smoothing);
HS_GLOBAL_EXTERNAL(ai_debug_path_disable_obstacle_avoidance, _hs_type_boolean, &ai_debug.path_disable_obstacle_avoidance);
HS_GLOBAL_EXTERNAL(ai_fix_defending_guard_firing_positions, _hs_type_boolean, &ai_debug.fix_defending_guard_firing_positions);
HS_GLOBAL_EXTERNAL(ai_fix_actor_variants, _hs_type_boolean, &ai_debug.fix_actor_variants);
HS_GLOBAL_EXTERNAL(net_bitstream_debug, _hs_type_long_integer, &network_globals.bitstream_debug_mode);
HS_GLOBAL_EXTERNAL(net_never_timeout, _hs_type_boolean, &network_globals.disable_timeout);
HS_GLOBAL_EXTERNAL(net_traffic_warnings, _hs_type_boolean, &network_globals.enable_traffic_warnings);
HS_GLOBAL_EXTERNAL(net_traffic_print, _hs_type_boolean, &network_globals.print_all_traffic);
HS_GLOBAL_EXTERNAL(net_experimental, _hs_type_boolean, &network_globals.use_experimental_packets);
HS_GLOBAL_EXTERNAL(net_status_link, _hs_type_boolean, &g_network_status_link);
HS_GLOBAL_EXTERNAL(net_status_sim, _hs_type_boolean, &g_network_status_simulation);
HS_GLOBAL_EXTERNAL(net_status_channels, _hs_type_boolean, &g_network_status_channels);
HS_GLOBAL_EXTERNAL(net_status_connections, _hs_type_boolean, &g_network_status_connections);
HS_GLOBAL_EXTERNAL(net_status_message_queues, _hs_type_boolean, &g_network_status_message_queues);
HS_GLOBAL_EXTERNAL(net_sim, _hs_type_boolean, &g_network_simulation_parameters.enabled);
HS_GLOBAL_EXTERNAL(net_sim_latency, _hs_type_long_integer, &g_network_simulation_parameters.latency_base_msec);
HS_GLOBAL_EXTERNAL(net_sim_latency_wander, _hs_type_long_integer, &g_network_simulation_parameters.latency_variation_magnitude_msec);
HS_GLOBAL_EXTERNAL(net_sim_latency_period, _hs_type_long_integer, &g_network_simulation_parameters.latency_variation_period_msec);
HS_GLOBAL_EXTERNAL(net_sim_latency_random, _hs_type_long_integer, &g_network_simulation_parameters.latency_random_msec);
HS_GLOBAL_EXTERNAL(net_sim_spike_chance, _hs_type_long_integer, &g_network_simulation_parameters.latency_spike_chance_ppt);
HS_GLOBAL_EXTERNAL(net_sim_spike_amount, _hs_type_long_integer, &g_network_simulation_parameters.latency_spike_amount_msec);
HS_GLOBAL_EXTERNAL(net_sim_spike_duration, _hs_type_long_integer, &g_network_simulation_parameters.latency_spike_duration_msec);
HS_GLOBAL_EXTERNAL(net_sim_drop, _hs_type_long_integer, &g_network_simulation_parameters.loss_base_amount_ppt);
HS_GLOBAL_EXTERNAL(net_sim_dropspike_chance, _hs_type_long_integer, &g_network_simulation_parameters.loss_spike_chance_ppt);
HS_GLOBAL_EXTERNAL(net_sim_dropspike_amount, _hs_type_long_integer, &g_network_simulation_parameters.loss_spike_amount_ppt);
HS_GLOBAL_EXTERNAL(net_sim_dropspike_duration, _hs_type_long_integer, &g_network_simulation_parameters.loss_spike_duration_msec);
HS_GLOBAL_EXTERNAL(net_test, _hs_type_boolean, &g_network_test);
HS_GLOBAL_EXTERNAL(net_test_rate, _hs_type_long_integer, &g_network_test_rate);
HS_GLOBAL_EXTERNAL(net_test_update_server, _hs_type_boolean, &g_network_test_legacy_update_server_latency);
HS_GLOBAL_EXTERNAL(net_test_update_client, _hs_type_boolean, &g_network_test_legacy_update_client_latency);
HS_GLOBAL_EXTERNAL(net_test_channel_from_ping, _hs_type_boolean, &g_network_test_channel_create_from_ping);
HS_GLOBAL_EXTERNAL(net_test_channel_ignore, _hs_type_boolean, &g_network_test_channel_ignore);
HS_GLOBAL_EXTERNAL(net_test_channel_accept, _hs_type_boolean, &g_network_test_channel_accept);
HS_GLOBAL_EXTERNAL(player_autoaim, _hs_type_boolean, &player_autoaim_flag);
HS_GLOBAL_EXTERNAL(player_magnetism, _hs_type_boolean, &player_magnetism_flag);
HS_GLOBAL_EXTERNAL(debug_player_teleport, _hs_type_boolean, &debug_render_player_teleport);
HS_GLOBAL_EXTERNAL(display_rumble_status_lines, _hs_type_boolean, &g_display_rumble_status_lines);
HS_GLOBAL_EXTERNAL(texture_cache_graph, _hs_type_boolean, &texture_cache_debug_options.display_cache_graph);
HS_GLOBAL_EXTERNAL(texture_cache_list, _hs_type_boolean, &texture_cache_debug_options.display_cache_list);
HS_GLOBAL_EXTERNAL(texture_cache_force_low_detail, _hs_type_boolean, &texture_cache_debug_options.force_low_detail);
HS_GLOBAL_EXTERNAL(texture_cache_force_medium_detail, _hs_type_boolean, &texture_cache_debug_options.force_medium_detail);
HS_GLOBAL_EXTERNAL(geometry_cache_graph, _hs_type_boolean, &geometry_cache_debug_options.display_cache_graph);
HS_GLOBAL_EXTERNAL(geometry_cache_list, _hs_type_boolean, &geometry_cache_debug_options.display_cache_list);
HS_GLOBAL_EXTERNAL(geometry_cache_hog_memory, _hs_type_boolean, &geometry_cache_debug_options.hog_memory);
HS_GLOBAL_EXTERNAL(director_camera_switch_fast, _hs_type_boolean, &director_camera_switch_fast);
HS_GLOBAL_EXTERNAL(debug_recording, _hs_type_boolean, &debug_recording);
HS_GLOBAL_EXTERNAL(debug_recording_newlines, _hs_type_short_integer, &debug_recording_newlines);
HS_GLOBAL_EXTERNAL(debug_player_color, _hs_type_short_integer, &debug_player_color);
HS_GLOBAL_EXTERNAL(allow_out_of_sync, _hs_type_boolean, &allow_out_of_sync);
HS_GLOBAL_EXTERNAL(global_connection_dont_timeout, _hs_type_boolean, &global_connection_dont_timeout);
#ifdef _XBOX
HS_GLOBAL_EXTERNAL(run_game_scripts, _hs_type_boolean, NULL);
#else
HS_GLOBAL_EXTERNAL(run_game_scripts, _hs_type_boolean, &i_am_special);
#endif
HS_GLOBAL_EXTERNAL(vehicle_status_display, _hs_type_boolean, &vehicle_status_display);
HS_GLOBAL_EXTERNAL(non_linear_turning, _hs_type_real, &non_linear_turning);
HS_GLOBAL_EXTERNAL(biped_meter_display, _hs_type_boolean, &biped_meter_display);
#ifdef _XBOX
HS_GLOBAL_EXTERNAL(display_verbose_disk_usage, _hs_type_boolean, &display_verbose_disk_usage);
HS_GLOBAL_EXTERNAL(display_disk_usage, _hs_type_boolean, &display_disk_usage);
#else
HS_GLOBAL_EXTERNAL(display_verbose_disk_usage, _hs_type_boolean, NULL);
HS_GLOBAL_EXTERNAL(display_disk_usage, _hs_type_boolean, NULL);
#endif
#ifdef TAG_BUILD
HS_GLOBAL_EXTERNAL(default_scenario_ai_type, _hs_type_long_integer, &default_scenario_ai_type);
#else
HS_GLOBAL_EXTERNAL(default_scenario_ai_type, _hs_type_long_integer, NULL);
#endif
HS_GLOBAL_EXTERNAL(bitmap_downsample, _hs_type_boolean, NULL);

hs_global_external *hs_external_globals[] =
{
	&ssc_debug_definition,
	&ssc_debug_lights_definition,
	&ssc_debug_lights_gel_definition,
	&ssc_debug_text_mode_definition,
	&ssc_debug_hulls_definition,
	&ssc_debug_edges_definition,
	&ssc_viewport_scale_definition,
	&ssc_lightmaps_definition,
	&ssc_lightmap_control_definition,
	&ssc_lightmap_shadow_darkening_definition,
	&ssc_scissor_enable_definition,
	&ssc_shadow_definition,
	&ssc_shadow_view_definition,
	&ssc_shadow_debug_cluster_definition,
	&ssc_shadow_multi_region_definition,
	&ssc_shadow_cyborg_definition,
	&ssc_carmack_optimization_definition,
	&ssc_carmack_reverse_definition,
	&ssc_back_projection_definition,
	&ssc_single_pass_vol_definition,
	&ssc_dsq_definition,
	&ssc_dsq_vis_definition,
	&ssc_isq_definition,
	&ssc_isq_sse_definition,
	&ssc_isq_point_debug_definition,
	&ssc_subcluster_debug_definition,
	&ssc_subcluster_freeze_definition,
	&ssc_subcluster_optimization_definition,
	&ssc_subcluster_all_visible_definition,
	&ssc_overbright_definition,
	&ssc_ambient_diffuse_definition,
	&ssc_ambient_diffuse_bump_definition,
	&ssc_ambient_diffuse_radiosity_definition,
	&ssc_ambient_envmap_definition,
	&ssc_light_gel_definition,
	&ssc_light_n_dot_e_mask_definition,
	&ssc_light_diffuse_definition,
	&ssc_light_diffuse_shadow_definition,
	&ssc_light_diffuse_mask_flags_definition,
	&ssc_light_diffuse_n_dot_l_definition,
	&ssc_light_specular_definition,
	&ssc_light_specular_shadow_definition,
	&ssc_light_specular_mask_flags_definition,
	&ssc_texture_diffuse_definition,
	&ssc_texture_specular_definition,
	&ssc_texture_mode_definition,
	&ssc_stencil_mode_definition,
	&ssc_bump_mode_definition,
	&ssc_bump_aniso_definition,
	&ssc_bump_mode_debug_definition,
	&ssc_env_zge_definition,
	&ssc_env_brev_definition,
	&ssc_env_voltex_definition,
	&ssc_env_malice_definition,
	&ssc_pop_fix_definition,
	&ssc_pop_fix_factor_definition,
	&ssc_bloom_definition,
	&ssc_bloom_lights_always_bloom_definition,
	&ssc_bloom_diffuse_definition,
	&ssc_bloom_specular_definition,
	&ssc_bloom_emissive_definition,
	&ssc_bloom_mode_definition,
	&ssc_bloom_point_sprites_definition,
	&ssc_bloom_point_sprite_size_definition,
	&ssc_bloom_red_definition,
	&ssc_bloom_green_definition,
	&ssc_bloom_blue_definition,
	&ssc_bloom_persistence_bias_definition,
	&ssc_bloom_persistence_red_definition,
	&ssc_bloom_persistence_green_definition,
	&ssc_bloom_persistence_blue_definition,
	&ssc_bloom_composite_mode_definition,
	&ssc_bloom_alpha_factor_definition,
	&ssc_bloom_blur_amount_definition,
	&ssc_bloom_diffuse_texture_response_definition,
	&ssc_bloom_diffuse_texture_mode_definition,
	&ssc_bloom_diffuse_fresnel_mode_definition,
	&ssc_bloom_specular_texture_mode_definition,
	&ssc_bloom_specular_fresnel_mode_definition,
	&ssc_bloom2_definition,
	&ssc_radiosity_hack_definition,
	&ssc_radiosity_hack_shadow_definition,
	&rasterizer_near_clip_distance_definition,
	&rasterizer_far_clip_distance_definition,
	&rasterizer_far_clip_nudge_definition,
	&rasterizer_wbuffer_clip_enable_definition,
	&rasterizer_floating_point_zbuffer_definition,
	&rasterizer_vblank_interval_definition,
	&rasterizer_flicker_filter_definition,
	&rasterizer_soft_display_filter_definition,
	&rasterizer_frame_bounds_left_definition,
	&rasterizer_frame_bounds_right_definition,
	&rasterizer_frame_bounds_top_definition,
	&rasterizer_frame_bounds_bottom_definition,
	&rasterizer_stats_definition,
	&rasterizer_mode_definition,
	&rasterizer_wireframe_definition,
	&rasterizer_shaders_definition,
	&rasterizer_smart_definition,
	&rasterizer_debug_model_lod_definition,
	&rasterizer_debug_transparents_definition,
	&rasterizer_debug_meter_shader_definition,
	&rasterizer_models_definition,
	&rasterizer_model_transparents_definition,
	&rasterizer_draw_first_person_weapon_first_definition,
	&rasterizer_stencil_mask_definition,
	&rasterizer_environment_definition,
	&rasterizer_decals_definition,
	&rasterizer_water_definition,
	&rasterizer_lens_flares_definition,
	&rasterizer_lens_flares_dof_region_definition,
	&rasterizer_dynamic_unlit_geometry_definition,
	&rasterizer_dynamic_lit_geometry_definition,
	&rasterizer_dynamic_screen_geometry_definition,
	&rasterizer_hud_motion_sensor_definition,
	&rasterizer_detail_objects_definition,
	&rasterizer_debug_geometry_definition,
	&rasterizer_debug_geometry_multipass_definition,
	&rasterizer_fog_atmosphere_definition,
	&rasterizer_fog_plane_definition,
	&rasterizer_bump_mapping_definition,
	&rasterizer_environment_alpha_testing_definition,
	&rasterizer_environment_specular_mask_definition,
	&rasterizer_shadows_convolution_definition,
	&rasterizer_shadows_debug_definition,
	&rasterizer_water_mipmapping_definition,
	&rasterizer_active_camouflage_definition,
	&rasterizer_active_camouflage_multipass_definition,
	&rasterizer_plasma_energy_definition,
	&rasterizer_lens_flares_occlusion_definition,
	&rasterizer_lens_flares_occlusion_debug_definition,
	&rasterizer_ray_of_buddha_definition,
	&rasterizer_screen_flashes_definition,
	&rasterizer_screen_effects_definition,
	&rasterizer_DXTC_noise_definition,
	&rasterizer_secondary_render_target_debug_definition,
	&rasterizer_profile_log_definition,
	&rasterizer_detail_objects_offset_multiplier_definition,
	&rasterizer_zbias_definition,
	&rasterizer_zoffset_definition,
	&rasterizer_safe_frame_bounds_definition,
	&rasterizer_zsprites_definition,
	&rasterizer_filthy_decal_fog_hack_definition,
	&rasterizer_counters_enabled_definition,
	&rasterizer_markers_enabled_definition,
	&rasterizer_splitscreen_VB_optimization_definition,
	&rasterizer_profile_print_locks_definition,
	&rasterizer_profile_objectlock_time_definition,
	&rasterizer_tiny_definition,
	&rasterizer_busywork_definition,
	&debug_view_definition,
	&pad4_definition,
	&pad3_definition,
	&pad3_scale_definition,
	&f0_definition,
	&f1_definition,
	&f2_definition,
	&f3_definition,
	&f4_definition,
	&f5_definition,
	&g0_definition,
	&g1_definition,
	&g2_definition,
	&g3_definition,
	&g4_definition,
	&g5_definition,
	&g6_definition,
	&g7_definition,
	&g8_definition,
	&g9_definition,
	&g10_definition,
	&g11_definition,
	&rasterizer_frame_dump_definition,
	&rasterizer_transparent_pixel_counter_definition,
	&async_display_statistics_definition,
	&debug_no_frustum_clip_definition,
	&debug_camera_projection_definition,
	&debug_bink_definition,
	&debug_physical_memory_definition,
	&terminal_render_definition,
	&console_dump_to_file_definition,
	&debug_no_drawing_definition,
	&debug_force_all_player_views_to_default_player_definition,
	&debug_render_freeze_definition,
	&debug_object_garbage_collection_definition,
	&temporary_hud_definition,
	&disable_hud_definition,
	&debug_unit_all_animations_definition,
	&debug_unit_animations_definition,
	&debug_unit_illumination_definition,
	&debug_damage_taken_definition,
	&debug_player_melee_attack_definition,
	&cheat_deathless_player_definition,
	&cheat_valhalla_definition,
	&cheat_jetpack_definition,
	&cheat_infinite_ammo_definition,
	&cheat_bottomless_clip_definition,
	&cheat_bump_possession_definition,
	&cheat_super_jump_definition,
	&cheat_reflexive_damage_effects_definition,
	&cheat_medusa_definition,
	&cheat_omnipotent_definition,
	&cheat_controller_definition,
	&debug_simulate_gamepad_definition,
	&effects_corpse_nonviolent_definition,
	&debug_effects_nonviolent_definition,
	&debug_sound_cache_definition,
	&debug_sound_definition,
	&debug_looping_sound_definition,
	&debug_sound_channels_definition,
	&debug_sound_reverb_definition,
	&loud_dialog_hack_definition,
	&sound_gain_under_dialog_definition,
	&sound_global_room_gain_definition,
	&debug_sound_environment_definition,
	&object_light_ambient_base_definition,
	&object_light_ambient_scale_definition,
	&object_light_secondary_scale_definition,
	&object_light_secondary_direction_lerp_definition,
	&object_light_interpolate_definition,
	&object_light_accuracy_lower_bound_definition,
	&object_light_accuracy_upper_bound_definition,
	&object_light_accuracy_exponent_definition,
	&object_light_local_basis_definition,
	&model_animation_compression_definition,
	&model_animation_data_compressed_size_definition,
	&model_animation_data_uncompressed_size_definition,
	&model_animation_data_compression_savings_in_bytes_definition,
	&model_animation_data_compression_savings_in_bytes_at_import_definition,
	&model_animation_data_compression_savings_in_percent_definition,
	&model_animation_bullshit0_definition,
	&model_animation_bullshit1_definition,
	&model_animation_bullshit2_definition,
	&model_animation_bullshit3_definition,
	&rider_ejection_definition,
	&stun_enable_definition,
	&debug_sprites_definition,
	&debug_portals_definition,
	&debug_spherical_projection_select_definition,
	&debug_spherical_projection_index_definition,
	&debug_inactive_objects_definition,
	&render_environment_definition,
	&render_old_rasterizer_definition,
	&render_submit_profile_definition,
	&render_submit_unordered_definition,
	&render_objects_definition,
	&render_sky_definition,
	&render_fog_definition,
	&render_lens_flares_definition,
	&render_lights_definition,
	&render_decals_definition,
	&render_contrails_definition,
	&render_particles_definition,
	&render_psystems_definition,
	&render_wsystems_definition,
	&render_use_full_pvs_definition,
	&render_light_traversal_definition,
	&render_default_lighting_definition,
	&render_default_lighting_at_console_definition,
	&render_default_lighting_automatic_definition,
	&render_light_restrict_by_light_index_definition,
	&render_lod_cpu_memory_limit_definition,
	&render_lod_gpu_memory_limit_definition,
	&render_lod_gpu_frontend_limit_definition,
	&render_lod_simple_benefit_definition,
	&render_lod_force_level_of_detail_definition,
	&render_lod_distance_scale_definition,
	&visibility_debug_region_projections_definition,
	&visibility_debug_working_portals_definition,
	&visibility_debug_region_volumes_definition,
	&visibility_debug_volume_intersections_definition,
	&visibility_debug_region_volumes_by_cluster_index_definition,
	&visibility_debug_region_volumes_cluster_index_definition,
	&visibility_debug_portals_definition,
	&visibility_debug_subcluster_lighting_definition,
	&visibility_debug_subcluster_cycle_definition,
	&visibility_dont_use_precomputed_lights_definition,
	&visibility_perform_final_checks_definition,
	&visibility_debug_subcluster_lighting_text_list_definition,
	&visibility_merge_working_portals_definition,
	&visibility_merge_fudge_factor_definition,
	&visibility_disable_traversal_order_sorting_definition,
	&error_geometry_draw_names_definition,
	&error_geometry_tangent_space_definition,
	&debug_objects_definition,
	&debug_objects_position_velocity_definition,
	&debug_objects_root_node_definition,
	&debug_objects_bounding_spheres_definition,
	&debug_objects_render_models_definition,
	&debug_objects_collision_models_definition,
	&debug_objects_physics_definition,
	&debug_objects_physics_models_definition,
	&debug_objects_names_definition,
	&debug_objects_functions_definition,
	&debug_objects_pathfinding_spheres_definition,
	&debug_objects_unit_vectors_definition,
	&debug_objects_unit_seats_definition,
	&debug_objects_unit_mouth_apeture_definition,
	&debug_objects_unit_firing_definition,
	&debug_objects_unit_state_definition,
	&debug_objects_biped_physics_pills_definition,
	&debug_objects_biped_autoaim_pills_definition,
	&debug_objects_vehicle_powered_mass_points_definition,
	&debug_objects_devices_definition,
	&render_model_nodes_definition,
	&render_model_skinning_disable_definition,
	&render_model_point_counts_definition,
	&render_model_vertex_counts_definition,
	&render_model_names_definition,
	&render_model_triangle_counts_definition,
	&render_model_collision_vertex_counts_definition,
	&render_model_collision_surface_counts_definition,
	&render_model_texture_usage_definition,
	&render_model_geometry_usage_definition,
	&render_model_cost_definition,
	&render_model_markers_definition,
	&render_model_no_geometry_definition,
	&debug_damage_definition,
	&debug_damage_verbose_definition,
	&debug_damage_disable_damage_info_definition,
	&debug_scripting_definition,
	&debug_trigger_volumes_definition,
	&debug_point_physics_definition,
	&debug_physics_disable_penetration_freeze_definition,
	&debug_motion_sensor_draw_all_units_definition,
	&collision_debug_definition,
	&collision_debug_spray_definition,
	&collision_debug_features_definition,
	&collision_debug_repeat_definition,
	&collision_debug_flag_front_facing_surfaces_definition,
	&collision_debug_flag_back_facing_surfaces_definition,
	&collision_debug_flag_ignore_two_sided_surfaces_definition,
	&collision_debug_flag_ignore_invisible_surfaces_definition,
	&collision_debug_flag_ignore_breakable_surfaces_definition,
	&collision_debug_flag_structure_definition,
	&collision_debug_flag_media_definition,
	&collision_debug_flag_objects_definition,
	&collision_debug_flag_objects_bipeds_definition,
	&collision_debug_flag_objects_vehicles_definition,
	&collision_debug_flag_objects_weapons_definition,
	&collision_debug_flag_objects_equipment_definition,
	&collision_debug_flag_objects_projectiles_definition,
	&collision_debug_flag_objects_scenery_definition,
	&collision_debug_flag_objects_machines_definition,
	&collision_debug_flag_objects_controls_definition,
	&collision_debug_flag_objects_light_fixtures_definition,
	&collision_debug_flag_try_to_keep_location_valid_definition,
	&collision_debug_flag_skip_passthrough_bipeds_definition,
	&collision_debug_flag_use_vehicle_physics_definition,
	&collision_debug_flag_ignore_cinematic_objects_definition,
	&collision_debug_point_x_definition,
	&collision_debug_point_y_definition,
	&collision_debug_point_z_definition,
	&collision_debug_vector_i_definition,
	&collision_debug_vector_j_definition,
	&collision_debug_vector_k_definition,
	&collision_debug_length_definition,
	&collision_debug_width_definition,
	&collision_debug_height_definition,
	&collision_debug_phantom_bsp_definition,
	&collision_log_render_definition,
	&collision_log_detailed_definition,
	&collision_log_extended_definition,
	&collision_log_totals_only_definition,
	&collision_log_time_definition,
	&havok_collision_tolerance_definition,
	&havok_debug_mode_definition,
	&havok_environment_type_definition,
	&havok_shape_radius_definition,
	&havok_memory_statistics_definition,
	&havok_jumping_beans_definition,
	&debug_obstacle_path_definition,
	&debug_obstacle_path_on_failure_definition,
	&debug_obstacle_path_start_point_x_definition,
	&debug_obstacle_path_start_point_y_definition,
	&debug_obstacle_path_start_sector_index_definition,
	&debug_obstacle_path_goal_point_x_definition,
	&debug_obstacle_path_goal_point_y_definition,
	&debug_obstacle_path_goal_sector_index_definition,
	&debug_camera_definition,
	&debug_tangent_space_definition,
	&debug_player_definition,
	&debug_structure_definition,
	&debug_structure_automatic_definition,
	&debug_structure_surface_references_definition,
	&debug_subclusters_definition,
	&debug_bsp_definition,
	&debug_input_definition,
	&debug_permanent_decals_definition,
	&debug_vector_palette_definition,
	&debug_leaf0_index_definition,
	&debug_leaf1_index_definition,
	&debug_leaf_connection_index_definition,
	&debug_cluster_index_definition,
	&debug_fog_planes_definition,
	&decals_definition,
	&debug_decals_definition,
	&debug_object_lights_definition,
	&debug_lights_definition,
	&debug_lightmap_sampling_definition,
	&debug_biped_physics_definition,
	&debug_biped_skip_update_definition,
	&debug_biped_skip_collision_definition,
	&debug_biped_limp_body_disable_definition,
	&debug_collision_skip_objects_definition,
	&debug_collision_skip_vectors_definition,
	&debug_material_effects_definition,
	&breakable_surfaces_definition,
	&decals_definition,
	&profile_enable_definition,
	&profile_graph_definition,
	&profile_graph_zoom_definition,
	&profile_graph_speed_definition,
	&profile_list_definition,
	&profile_list_count_definition,
	&profile_summary_definition,
	&profile_rasterizer_definition,
	&game_paused_definition,
	&debug_game_save_definition,
	&recover_saved_games_hack_definition,
	&debug_texture_cache_definition,
	&debug_geometry_cache_definition,
	&display_precache_progress_definition,
	&debug_detail_objects_definition,
	&debug_structure_sampling_definition,
	&ai_render_definition,
	&ai_render_all_actors_definition,
	&ai_render_inactive_actors_definition,
	&ai_render_lineoffire_crouching_definition,
	&ai_render_lineoffire_definition,
	&ai_render_lineofsight_definition,
	&ai_render_ballistic_lineoffire_definition,
	&ai_render_encounter_activeregion_definition,
	&ai_render_vision_cones_definition,
	&ai_render_current_state_definition,
	&ai_render_detailed_state_definition,
	&ai_render_props_definition,
	&ai_render_props_web_definition,
	&ai_render_props_no_friends_definition,
	&ai_render_props_target_weight_definition,
	&ai_render_props_unreachable_definition,
	&ai_render_props_unopposable_definition,
	&ai_render_idle_look_definition,
	&ai_render_support_surfaces_definition,
	&ai_render_recent_damage_definition,
	&ai_render_threats_definition,
	&ai_render_emotions_definition,
	&ai_render_audibility_definition,
	&ai_render_aiming_vectors_definition,
	&ai_render_secondary_looking_definition,
	&ai_render_targets_definition,
	&ai_render_targets_last_visible_definition,
	&ai_render_states_definition,
	&ai_render_vitality_definition,
	&ai_render_active_cover_seeking_definition,
	&ai_render_evaluations_definition,
	&ai_render_pursuit_definition,
	&ai_render_shooting_definition,
	&ai_render_trigger_definition,
	&ai_render_projectile_aiming_definition,
	&ai_render_aiming_validity_definition,
	&ai_render_speech_definition,
	&ai_render_teams_definition,
	&ai_render_player_ratings_definition,
	&ai_render_spatial_effects_definition,
	&ai_render_firing_positions_definition,
	&ai_render_gun_positions_definition,
	&ai_render_burst_geometry_definition,
	&ai_render_vehicle_avoidance_definition,
	&ai_render_vehicles_enterable_definition,
	&ai_render_melee_check_definition,
	&ai_render_dialogue_variants_definition,
	&ai_render_grenades_definition,
	&ai_render_danger_zones_definition,
	&ai_render_charge_decisions_definition,
	&ai_render_control_definition,
	&ai_render_activation_definition,
	&ai_render_paths_definition,
	&ai_render_paths_selected_only_definition,
	&ai_render_paths_destination_definition,
	&ai_render_paths_current_definition,
	&ai_render_paths_failed_definition,
	&ai_render_paths_raw_definition,
	&ai_render_paths_smoothed_definition,
	&ai_render_paths_avoided_definition,
	&ai_render_paths_avoidance_segment_definition,
	&ai_render_paths_avoidance_obstacles_definition,
	&ai_render_paths_avoidance_search_definition,
	&ai_render_paths_nodes_definition,
	&ai_render_paths_nodes_all_definition,
	&ai_render_paths_nodes_polygons_definition,
	&ai_render_paths_nodes_costs_definition,
	&ai_render_paths_nodes_closest_definition,
	&ai_render_player_aiming_blocked_definition,
	&ai_render_vector_avoidance_definition,
	&ai_render_vector_avoidance_rays_definition,
	&ai_render_vector_avoidance_sense_t_definition,
	&ai_render_vector_avoidance_avoid_t_definition,
	&ai_render_vector_avoidance_clear_time_definition,
	&ai_render_vector_avoidance_weights_definition,
	&ai_render_vector_avoidance_objects_definition,
	&ai_render_vector_avoidance_intermediate_definition,
	&ai_render_postcombat_definition,
	&ai_render_clumps_definition,
	&ai_render_clump_props_definition,
	&ai_render_sectors_definition,
	&ai_render_sector_bsps_definition,
	&ai_render_sector_link_errors_definition,
	&ai_render_intersection_links_definition,
	&ai_render_non_walkable_sectors_definition,
	&ai_render_sector_geometry_errors_definition,
	&ai_pathfinding_generation_verbose_definition,
	&ai_render_sectors_range_max_definition,
	&ai_render_sectors_range_min_definition,
	&ai_render_link_specific_definition,
	&ai_render_links_definition,
	&ai_orders_print_entries_definition,
	&ai_orders_print_entries_verbose_definition,
	&ai_render_orders_definition,
	&ai_render_behavior_stack_definition,
	&ai_render_combat_status_definition,
	&ai_render_decisions_definition,
	&ai_render_command_scripts_definition,
	&ai_hide_actor_errors_definition,
	&ai_debug_tracking_data_definition,
	&ai_debug_perception_data_definition,
	&ai_debug_combat_status_definition,
	&ai_render_tracked_props_definition,
	&ai_render_joint_behaviors_definition,
	&ai_debug_prop_refresh_definition,
	&ai_current_squad_definition,
	&ai_current_actor_definition,
	&ai_render_vehicle_turns_definition,
	&ai_render_discarded_firing_positions_definition,
	&ai_inspect_avoidance_failure_definition,
	&ai_render_action_selection_failure_definition,
	&ai_print_pursuit_checks_definition,
	&ai_print_rules_definition,
	&ai_print_rule_values_definition,
	&ai_print_major_upgrade_definition,
	&ai_print_respawn_definition,
	&ai_print_evaluation_statistics_definition,
	&ai_print_communication_definition,
	&ai_print_communication_player_definition,
	&ai_print_vocalizations_definition,
	&ai_print_placement_definition,
	&ai_print_speech_definition,
	&ai_print_speech_timers_definition,
	&ai_print_allegiance_definition,
	&ai_print_lost_speech_definition,
	&ai_print_migration_definition,
	&ai_print_automatic_migration_definition,
	&ai_print_scripting_definition,
	&ai_print_surprise_definition,
	&ai_print_command_lists_definition,
	&ai_print_damage_modifiers_definition,
	&ai_print_secondary_looking_definition,
	&ai_print_oversteer_definition,
	&ai_print_conversations_definition,
	&ai_print_killing_sprees_definition,
	&ai_print_acknowledgement_definition,
	&ai_print_unfinished_paths_definition,
	&ai_print_bsp_transition_definition,
	&ai_print_uncovering_definition,
	&ai_profile_disable_definition,
	&ai_profile_random_definition,
	&ai_show_definition,
	&ai_show_stats_definition,
	&ai_show_actors_definition,
	&ai_show_swarms_definition,
	&ai_show_paths_definition,
	&ai_show_line_of_sight_definition,
	&ai_show_prop_types_definition,
	&ai_show_sound_distance_definition,
	&ai_debug_fast_los_definition,
	&ai_debug_oversteer_disable_definition,
	&ai_debug_evaluate_all_positions_definition,
	&ai_debug_path_definition,
	&ai_debug_path_start_freeze_definition,
	&ai_debug_path_end_freeze_definition,
	&ai_debug_path_flood_definition,
	&ai_debug_path_maximum_radius_definition,
	&ai_debug_path_attractor_definition,
	&ai_debug_path_attractor_radius_definition,
	&ai_debug_path_attractor_weight_definition,
	&ai_debug_path_accept_radius_definition,
	&ai_debug_ballistic_lineoffire_freeze_definition,
	&ai_debug_communication_random_disabled_definition,
	&ai_debug_communication_timeout_disabled_definition,
	&ai_debug_communication_unit_repeat_disabled_definition,
	&ai_debug_communication_focus_enable_definition,
	&ai_debug_blind_definition,
	&ai_debug_deaf_definition,
	&ai_debug_invisible_player_definition,
	&ai_debug_ignore_player_definition,
	&ai_debug_flee_always_definition,
	&ai_debug_force_all_active_definition,
	&ai_debug_disable_wounded_sounds_definition,
	&ai_debug_force_vocalizations_definition,
	&ai_debug_force_crouch_definition,
	&ai_debug_path_disable_smoothing_definition,
	&ai_debug_path_disable_obstacle_avoidance_definition,
	&ai_fix_defending_guard_firing_positions_definition,
	&ai_fix_actor_variants_definition,
	&net_bitstream_debug_definition,
	&net_never_timeout_definition,
	&net_traffic_warnings_definition,
	&net_traffic_print_definition,
	&net_experimental_definition,
	&net_status_link_definition,
	&net_status_sim_definition,
	&net_status_channels_definition,
	&net_status_connections_definition,
	&net_status_message_queues_definition,
	&net_sim_definition,
	&net_sim_latency_definition,
	&net_sim_latency_wander_definition,
	&net_sim_latency_period_definition,
	&net_sim_latency_random_definition,
	&net_sim_spike_chance_definition,
	&net_sim_spike_amount_definition,
	&net_sim_spike_duration_definition,
	&net_sim_drop_definition,
	&net_sim_dropspike_chance_definition,
	&net_sim_dropspike_amount_definition,
	&net_sim_dropspike_duration_definition,
	&net_test_definition,
	&net_test_rate_definition,
	&net_test_update_server_definition,
	&net_test_update_client_definition,
	&net_test_channel_from_ping_definition,
	&net_test_channel_ignore_definition,
	&net_test_channel_accept_definition,
	&player_autoaim_definition,
	&player_magnetism_definition,
	&debug_player_teleport_definition,
	&display_rumble_status_lines_definition,
	&texture_cache_graph_definition,
	&texture_cache_list_definition,
	&texture_cache_force_low_detail_definition,
	&texture_cache_force_medium_detail_definition,
	&geometry_cache_graph_definition,
	&geometry_cache_list_definition,
	&geometry_cache_hog_memory_definition,
	&director_camera_switch_fast_definition,
	&debug_recording_definition,
	&debug_recording_newlines_definition,
	&debug_player_color_definition,
	&console_pauses_game_definition,
	&display_framerate_definition,
	&display_frame_deltas_definition,
	&framerate_infinite_definition,
	&framerate_lock_definition,
	&framerate_debug_definition,
	&framerate_use_system_time_definition,
	&framerate_stabilization_definition,
	&allow_out_of_sync_definition,
	&global_connection_dont_timeout_definition,
	&run_game_scripts_definition,
	&vehicle_status_display_definition,
	&non_linear_turning_definition,
	&biped_meter_display_definition,
	&display_verbose_disk_usage_definition,
	&display_disk_usage_definition,
	&display_sound_cache_usage_definition,
	&debug_speaker_output_peak_definition,
	&debug_speaker_output_rms_definition,
	&use_player_spatialization_definition,
	&debug_sound_reference_counts_definition,
	&default_scenario_ai_type_definition,
	&bitmap_downsample_definition,
};

short const hs_external_global_count = NUMBEROF(hs_external_globals);
