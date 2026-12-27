/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/editor_can_edit.h"
#include "guerilla/tag_information.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

extern tag_block_definition scenario_child_scenario_block;
extern tag_block_definition predicted_resource_block;
extern tag_block_definition scenario_function_block;
extern tag_block_definition editor_comment_block;
extern tag_block_definition dont_use_me_scenario_environment_object_block;
extern tag_block_definition scenario_object_names_block;
extern tag_block_definition scenario_biped_block;
extern tag_block_definition scenario_biped_palette_block;
extern tag_block_definition scenario_vehicle_block;
extern tag_block_definition scenario_vehicle_palette_block;
extern tag_block_definition scenario_equipment_block;
extern tag_block_definition scenario_equipment_palette_block;
extern tag_block_definition scenario_weapon_block;
extern tag_block_definition scenario_weapon_palette_block;
extern tag_block_definition device_group_block;
extern tag_block_definition recorded_animation_block;
extern tag_block_definition scenario_bsp_switch_trigger_volume_block;
extern tag_block_definition style_palette_block;
extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;
extern tag_block_definition zone_block;
extern tag_block_definition ai_scene_block;
extern tag_block_definition character_palette_block;
extern tag_block_definition pathfinding_data_block;
extern tag_block_definition ai_animation_reference_block;
extern tag_block_definition ai_script_reference_block;
extern tag_block_definition ai_recording_reference_block;
extern tag_block_definition ai_conversation_block;
extern tag_block_definition hs_scripts_block;
extern tag_block_definition hs_globals_block;
extern tag_block_definition hs_references_block;
extern tag_block_definition hs_source_files_block;
extern tag_block_definition cs_script_data_block;
extern tag_block_definition scenario_cutscene_flag_block;
extern tag_block_definition scenario_cutscene_camera_point_block;
extern tag_block_definition scenario_cutscene_title_block;
extern tag_block_definition hs_unit_seat_block;
extern tag_block_definition syntax_datum_block;
extern tag_block_definition orders_block;
extern tag_block_definition triggers_block;
extern tag_block_definition flock_definition_block;
extern tag_block_definition scenario_creature_block;
extern tag_block_definition scenario_creature_palette_block;
extern tag_block_definition ai_scenario_mission_dialogue_block;
extern tag_block_definition scenario_screen_effect_reference_block;
extern tag_block_definition global_tag_import_info_block;
extern tag_block_definition structure_collision_materials_block;
extern tag_block_definition global_collision_bsp_block;
extern tag_block_definition UNUSED_structure_bsp_node_block;
extern tag_block_definition structure_bsp_leaf_block;
extern tag_block_definition structure_bsp_cluster_block;
extern tag_block_definition structure_bsp_pathfinding_edges_block;
extern tag_block_definition global_map_leaf_block;
extern tag_block_definition global_leaf_connection_block;
extern tag_block_definition structure_bsp_debug_info_block;
extern tag_data_definition editor_scenario_data_definition;
extern tag_data_definition hs_syntax_data_definition;
extern tag_data_definition hs_string_data_definition;
extern tag_reference_definition scenario_structure_bsp_reference_structure_bsp_reference;
extern tag_reference_definition scenario_hud_messages_reference;
extern enum_definition scenario_type_enum;
extern flags_definition scenario_flags;

/* ---------- code */

bool editor_can_open_tag_group(unsigned long group_tag)
{
	switch (group_tag)
	{
	case 'scnr':
	case 'sbsp':
	case 'ltmp':
	case 'unic':
	case 'scen':
	case 'bloc':
	case 'sky ':
	case 'shad':
	case 'stem':
	case 'bitm':
	case 'fog ':
	case 'fpch':
		return true;
	}

	return false;
}

bool editor_can_open_tag_extension(char const* extension)
{
	if (extension &&
		(strcmp_debug(extension, ".scenario") == 0 ||
		strcmp_debug(extension, ".scenario_structure_bsp") == 0 ||
		strcmp_debug(extension, ".scenario_structure_lightmap") == 0 ||
		strcmp_debug(extension, ".multilingual_unicode_string_list") == 0 ||
		strcmp_debug(extension, ".scenery") == 0 ||
		strcmp_debug(extension, ".crate") == 0 ||
		strcmp_debug(extension, ".sky") == 0 ||
		strcmp_debug(extension, ".shader") == 0 ||
		strcmp_debug(extension, ".bitmap") == 0 ||
		strcmp_debug(extension, ".planar_fog") == 0 ||
		strcmp_debug(extension, ".patchy_fog") == 0))
	{
		return true;
	}

	return false;
}

/* the fields that sapien edits, and those that only the tools of the game's makers need */
static bool field_definition_is_visible(field_information* field_info)
{
	bool visible = true;
	void const* definition = field_info->field->definition;

	visible = visible && definition != &scenario_structure_bsp_reference_structure_bsp_reference;
	visible = visible && definition != &scenario_type_enum;
	visible = visible && definition != &scenario_flags;
	visible = visible && definition != &scenario_child_scenario_block;
	visible = visible && definition != &predicted_resource_block;
	visible = visible && definition != &scenario_function_block;
	visible = visible && definition != &editor_scenario_data_definition;
	visible = visible && definition != &editor_comment_block;
	visible = visible && definition != &dont_use_me_scenario_environment_object_block;
	visible = visible && definition != &scenario_object_names_block;
	visible = visible && definition != &scenario_biped_block;
	visible = visible && definition != &scenario_biped_palette_block;
	visible = visible && definition != &scenario_vehicle_block;
	visible = visible && definition != &scenario_vehicle_palette_block;
	visible = visible && definition != &scenario_equipment_block;
	visible = visible && definition != &scenario_equipment_palette_block;
	visible = visible && definition != &scenario_weapon_block;
	visible = visible && definition != &scenario_weapon_palette_block;
	visible = visible && definition != &device_group_block;
	visible = visible && definition != &recorded_animation_block;
	visible = visible && definition != &scenario_bsp_switch_trigger_volume_block;
	visible = visible && definition != &style_palette_block;
	visible = visible && definition != &squad_groups_block;
	visible = visible && definition != &squads_block;
	visible = visible && definition != &zone_block;
	visible = visible && definition != &ai_scene_block;
	visible = visible && definition != &character_palette_block;
	visible = visible && definition != &pathfinding_data_block;
	visible = visible && definition != &ai_animation_reference_block;
	visible = visible && definition != &ai_script_reference_block;
	visible = visible && definition != &ai_recording_reference_block;
	visible = visible && definition != &ai_conversation_block;
	visible = visible && definition != &hs_syntax_data_definition;
	visible = visible && definition != &hs_string_data_definition;
	visible = visible && definition != &hs_scripts_block;
	visible = visible && definition != &hs_globals_block;
	visible = visible && definition != &hs_references_block;
	visible = visible && definition != &hs_source_files_block;
	visible = visible && definition != &cs_script_data_block;
	visible = visible && definition != &scenario_cutscene_flag_block;
	visible = visible && definition != &scenario_cutscene_camera_point_block;
	visible = visible && definition != &scenario_cutscene_title_block;
	visible = visible && definition != &scenario_hud_messages_reference;
	visible = visible && definition != &hs_unit_seat_block;
	visible = visible && definition != &syntax_datum_block;
	visible = visible && definition != &orders_block;
	visible = visible && definition != &triggers_block;
	visible = visible && definition != &flock_definition_block;
	visible = visible && definition != &scenario_creature_block;
	visible = visible && definition != &scenario_creature_palette_block;
	visible = visible && definition != &ai_scenario_mission_dialogue_block;
	visible = visible && definition != &scenario_screen_effect_reference_block;
	visible = visible && definition != &global_tag_import_info_block;
	visible = visible && definition != &structure_collision_materials_block;
	visible = visible && definition != &global_collision_bsp_block;
	visible = visible && definition != &UNUSED_structure_bsp_node_block;
	visible = visible && definition != &structure_bsp_leaf_block;
	visible = visible && definition != &structure_bsp_cluster_block;
	visible = visible && definition != &pathfinding_data_block;
	visible = visible && definition != &structure_bsp_pathfinding_edges_block;
	visible = visible && definition != &global_map_leaf_block;
	visible = visible && definition != &global_leaf_connection_block;
	visible = visible && definition != &structure_bsp_debug_info_block;

	return visible;
}

bool field_information_is_visible(field_information* field_info)
{
	bool visible = field_definition_is_visible(field_info);

	if (field_info->get_parent_field())
	{
		visible = visible || field_definition_is_visible(field_info->get_parent_field());
	}

	return visible;
}
