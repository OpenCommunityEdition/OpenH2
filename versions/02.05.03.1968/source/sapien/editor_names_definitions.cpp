/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_names_definitions.h"

#include "sapien/tag_block_interface.h"

#include "cutscene/recorded_animation_definitions.h"
#include "objects/object_types.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>
#include <stdio.h>

/* ---------- prototypes */

static void print_scenario_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name);
static void print_trigger_volume_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name);
static void print_recorded_animation_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name);
static void print_cutscene_flag_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name);
static void print_camera_point_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name);

/* ---------- globals */

editor_name_checker name_checkers[] =
{
	{ 0, offsetof(scenario, object_names), offsetof(scenario_object_name, name), print_scenario_name_error, 0, NULL },
	{ 0, offsetof(scenario, trigger_volumes), offsetof(scenario_trigger_volume, name), print_trigger_volume_name_error, 0, "bsp" },
	{ 0, offsetof(scenario, recorded_animations), offsetof(recorded_animation_definition, name), print_recorded_animation_name_error, 0, NULL },
	{ 0, offsetof(scenario, cutscene_flags), offsetof(scenario_cutscene_flag, name), print_cutscene_flag_name_error, 0, "safe" },
	{ 0, offsetof(scenario, cutscene_camera_points), offsetof(scenario_cutscene_camera_point, name), print_camera_point_name_error, 0, NULL },
	{ 0, NONE, NONE, NULL, 0, NULL }
};

/* ---------- code */

static void print_scenario_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_object_name> name_block(global_scenario_index, block);
	long first = first_index;
	long second = second_index;
	tag_group *second_group = tag_group_get(object_type_definition_get(name_block[second].runtime_object_type)->group_tag);
	tag_group *first_group = tag_group_get(object_type_definition_get(name_block[first].runtime_object_type)->group_tag);

	sprintf(temporary, "%s %d and %s %d have the same name \"%s\"|n",
		first_group->name, name_block[first].runtime_scenario_datum_index,
		second_group->name, name_block[second].runtime_scenario_datum_index,
		name_block[first].name);
	errors += temporary;
}

static void print_trigger_volume_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_trigger_volume> trigger_volume_block(global_scenario_index, block);

	sprintf(temporary, "%s %d and %s %d have the same name \"%s\"|n",
		"trigger_volume", first_index,
		"trigger_volume", second_index,
		trigger_volume_block[first_index].name);
	errors += temporary;
}

static void print_recorded_animation_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name)
{
	block_interface_wrapper<recorded_animation_definition> local_block(global_scenario_index, block);

	sprintf(temporary, "%s %d and %s %d have the same name \"%s\"|n",
		"recorded_animation", first_index,
		"recorded_animation", second_index,
		local_block[first_index].name);
	errors += temporary;
}

static void print_cutscene_flag_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_cutscene_flag> local_block(global_scenario_index, block);

	sprintf(temporary, "%s %d and %s %d have the same name \"%s\"|n",
		"cutscene_flag", first_index,
		"cutscene_flag", second_index,
		local_block[first_index].name);
	errors += temporary;
}

static void print_camera_point_name_error(editor_name_checker *checker, tag_block *block, WTL::CString &errors, short first_index, short second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_cutscene_camera_point> local_block(global_scenario_index, block);

	sprintf(temporary, "%s %d and %s %d have the same name \"%s\"|n",
		"camera_point", first_index,
		"camera_point", second_index,
		local_block[first_index].name);
	errors += temporary;
}
