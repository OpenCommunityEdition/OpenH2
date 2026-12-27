#ifndef __TAG_GROUPS_LIST_H__
#define __TAG_GROUPS_LIST_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- globals */

extern tag_group actor_group;
extern tag_group actor_variant_group;
extern tag_group animation2_graph_group;
extern tag_group antenna_group;
extern tag_group biped_group;
extern tag_group bitmap_group;
extern tag_group breakable_surface_group;
extern tag_group camera_track_group;
extern tag_group character_group;
extern tag_group collision_model_group;
extern tag_group color_table_group;
extern tag_group continuous_damage_effect_group;
extern tag_group contrail_group;
extern tag_group damage_effect_group;
extern tag_group decal_group;
extern tag_group detail_object_collection_group;
extern tag_group device_control_group;
extern tag_group device_group;
extern tag_group device_light_fixture_group;
extern tag_group device_machine_group;
extern tag_group dialogue_group;
extern tag_group effect_group;
extern tag_group emitter_tag_group;
extern tag_group equipment_group;
extern tag_group flag_group;
extern tag_group fog_group;
extern tag_group garbage_group;
extern tag_group globals_group;
extern tag_group glow_group;
extern tag_group grenade_hud_interface_group;
extern tag_group hud_globals_group;
extern tag_group hud_message_text_group;
extern tag_group hud_number_group;
extern tag_group item_collection_group;
extern tag_group item_group;
extern tag_group lens_flare_group;
extern tag_group light_group;
extern tag_group light_volume_group;
extern tag_group lightning_group;
extern tag_group material_effects_group;
extern tag_group material_physics_group;
extern tag_group meter_group;
extern tag_group model_animations_group;
extern tag_group model_group;
extern tag_group multiplayer_scenario_description_group;
extern tag_group object_group;
extern tag_group old_shader_group;
extern tag_group particle_group;
extern tag_group particle_old_group;
extern tag_group particle_system_old_group;
extern tag_group physics_group;
extern tag_group physics_model_group;
extern tag_group point_physics_group;
extern tag_group projectile_group;
extern tag_group render_model_group;
extern tag_group scenario_ai_resource_group;
extern tag_group scenario_bipeds_resource_group;
extern tag_group scenario_cinematics_resource_group;
extern tag_group scenario_cluster_data_resource_group;
extern tag_group scenario_decals_resource_group;
extern tag_group scenario_devices_resource_group;
extern tag_group scenario_equipment_resource_group;
extern tag_group scenario_group;
extern tag_group scenario_hs_source_file_group;
extern tag_group scenario_lights_resource_group;
extern tag_group scenario_scenery_resource_group;
extern tag_group scenario_sound_scenery_resource_group;
extern tag_group scenario_structure_bsp_group;
extern tag_group scenario_structure_lightmap_group;
extern tag_group scenario_trigger_volumes_resource_group;
extern tag_group scenario_vehicles_resource_group;
extern tag_group scenario_weapons_resource_group;
extern tag_group scenery_group;
extern tag_group shader_environment_group;
extern tag_group shader_group;
extern tag_group shader_light_response_group;
extern tag_group shader_model_group;
extern tag_group shader_pass_group;
extern tag_group shader_stencilshadow_group;
extern tag_group shader_template_group;
extern tag_group shader_transparent_chicago_group;
extern tag_group shader_transparent_generic_group;
extern tag_group shader_transparent_plasma_group;
extern tag_group sky_group;
extern tag_group sound_environment_group;
extern tag_group sound_group;
extern tag_group sound_looping_group;
extern tag_group sound_scenery_group;
extern tag_group string_list_group;
extern tag_group style_group;
extern tag_group unicode_string_list_group;
extern tag_group unit_group;
extern tag_group unit_hud_interface_group;
extern tag_group user_interface_globals_definition_group;
extern tag_group user_interface_list_skin_definition_group;
extern tag_group user_interface_screen_widget_definition_group;
extern tag_group vehicle_group;
extern tag_group weapon_group;
extern tag_group weapon_hud_interface_group;
extern tag_group weather_particle_system_group;
extern tag_group wind_group;

/* every group of tags */
static tag_group *tag_groups_list[] =
{
	&model_group,
	&render_model_group,
	&collision_model_group,
	&physics_model_group,
	&model_animations_group,
	&animation2_graph_group,
	&bitmap_group,
	&color_table_group,
	&string_list_group,
	&unicode_string_list_group,
	&unit_group,
	&biped_group,
	&vehicle_group,
	&scenery_group,
	&physics_group,
	&object_group,
	&contrail_group,
	&weapon_group,
	&light_group,
	&effect_group,
	&particle_group,
	&particle_old_group,
	&globals_group,
	&sound_group,
	&sound_looping_group,
	&item_group,
	&equipment_group,
	&flag_group,
	&antenna_group,
	&weather_particle_system_group,
	&glow_group,
	&light_volume_group,
	&lightning_group,
	&camera_track_group,
	&particle_system_old_group,
	&emitter_tag_group,
	&projectile_group,
	&device_group,
	&device_machine_group,
	&device_control_group,
	&device_light_fixture_group,
	&point_physics_group,
	&scenario_structure_lightmap_group,
	&scenario_structure_bsp_group,
	&scenario_group,
	&shader_group,
	&shader_template_group,
	&shader_light_response_group,
	&shader_pass_group,
	&old_shader_group,
	&shader_environment_group,
	&shader_model_group,
	&shader_transparent_generic_group,
	&shader_transparent_chicago_group,
	&shader_transparent_plasma_group,
	&shader_stencilshadow_group,
	&actor_group,
	&actor_variant_group,
	&sky_group,
	&wind_group,
	&sound_environment_group,
	&lens_flare_group,
	&fog_group,
	&meter_group,
	&decal_group,
	&damage_effect_group,
	&dialogue_group,
	&item_collection_group,
	&weapon_hud_interface_group,
	&grenade_hud_interface_group,
	&unit_hud_interface_group,
	&hud_number_group,
	&hud_globals_group,
	&multiplayer_scenario_description_group,
	&detail_object_collection_group,
	&sound_scenery_group,
	&hud_message_text_group,
	&user_interface_screen_widget_definition_group,
	&user_interface_list_skin_definition_group,
	&user_interface_globals_definition_group,
	&continuous_damage_effect_group,
	&material_effects_group,
	&garbage_group,
	&style_group,
	&character_group,
	&scenario_scenery_resource_group,
	&scenario_bipeds_resource_group,
	&scenario_vehicles_resource_group,
	&scenario_equipment_resource_group,
	&scenario_weapons_resource_group,
	&scenario_sound_scenery_resource_group,
	&scenario_lights_resource_group,
	&scenario_devices_resource_group,
	&scenario_decals_resource_group,
	&scenario_cinematics_resource_group,
	&scenario_trigger_volumes_resource_group,
	&scenario_cluster_data_resource_group,
	&scenario_hs_source_file_group,
	&scenario_ai_resource_group,
	&breakable_surface_group,
	&material_physics_group
};

#endif // __TAG_GROUPS_LIST_H__
