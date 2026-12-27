/* ---------- headers */

#include "stdafx.h"

#include "cutscene/recorded_animation_definitions.h"
#include "math/real_math.h"
#include "objects/object_types.h"
#include "sapien/editor_names_definitions.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>

/* ---------- prototypes */

static bool scenario_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index);
static bool trigger_volume_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index);

static void print_scenario_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_trigger_volume_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_recorded_animation_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_cutscene_flag_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_camera_point_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);

/* ---------- globals */

editor_name_checker name_checkers[] =
{
	{ 0, offsetof(scenario, object_names), offsetof(scenario_object_name, name), scenario_names_conflict, print_scenario_name_error, 0, NULL },
	{ 0, offsetof(scenario, trigger_volumes), offsetof(scenario_trigger_volume, name), trigger_volume_names_conflict, print_trigger_volume_name_error, 0, NULL },
	{ 0, offsetof(scenario, recorded_animations), offsetof(recorded_animation_definition, name), NULL, print_recorded_animation_name_error, 0, NULL },
	{ 0, offsetof(scenario, cutscene_flags), offsetof(scenario_cutscene_flag, name), NULL, print_cutscene_flag_name_error, 0, "safe" },
	{ 0, offsetof(scenario, cutscene_camera_points), offsetof(scenario_cutscene_camera_point, name), NULL, print_camera_point_name_error, 0, NULL },
	{ 0, NONE, 0, NULL, NULL, 0, NULL }
};

/* 2004 had the point sets of the command scripts here */
editor_name_collection_new_proc name_collections[] =
{
	NULL
};

/* ---------- private code */

static bool scenario_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index)
{
	scenario_block_interface<scenario_object_name> name_block(*block);

	return name_block[first_index].runtime_object_type != NONE && name_block[second_index].runtime_object_type != NONE;
}

/* the names of volumes that kill or that switch the bsp do not count */
static bool trigger_volume_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index)
{
	scenario_block_interface<scenario_trigger_volume> trigger_volume_block(*block);
	scenario_trigger_volume &first = trigger_volume_block[first_index];
	scenario_trigger_volume &second = trigger_volume_block[second_index];
	char const *first_name = string_id_get_string_const(first.name);
	char const *second_name = string_id_get_string_const(second.name);

	bool conflict = !csstristr(first_name, "kill") && !csstristr(second_name, "kill") &&
		!csstristr(first_name, "bsp") && !csstristr(first_name, "trans") &&
		!csstristr(second_name, "bsp") && !csstristr(second_name, "trans") &&
		csstricmp(first_name, second_name) == 0;

	return conflict;
}

static void print_scenario_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	scenario_block_interface<scenario_object_name> name_block(*block);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		tag_group_get(object_type_definition_get((e_object_type)name_block[first_index].runtime_object_type)->group_tag)->name, name_block[first_index].runtime_scenario_datum_index,
		tag_group_get(object_type_definition_get((e_object_type)name_block[second_index].runtime_object_type)->group_tag)->name, name_block[second_index].runtime_scenario_datum_index,
		name_block[first_index].name);
	errors += temporary;
}

static void print_trigger_volume_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	scenario_block_interface<scenario_trigger_volume> trigger_volume_block(*block);

	scenario_trigger_volume &volume = trigger_volume_block[first_index];
	char const *name = string_id_get_string_const(volume.name);

	csnzprintf(temporary, sizeof(temporary), "trigger volumes  %d and %d have the same name \"%s\"\r\n",
		first_index, second_index, name);
	errors += temporary;
}

static void print_recorded_animation_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	scenario_block_interface<recorded_animation_definition> local_block(*block);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		"recorded_animation", first_index, "recorded_animation", second_index, local_block[first_index].name);
	errors += temporary;
}

static void print_cutscene_flag_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	scenario_block_interface<scenario_cutscene_flag> local_block(*block);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		"cutscene_flag", first_index, "cutscene_flag", second_index, local_block[first_index].name);
	errors += temporary;
}

static void print_camera_point_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	scenario_block_interface<scenario_cutscene_camera_point> local_block(*block);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		"camera_point", first_index, "camera_point", second_index, local_block[first_index].name);
	errors += temporary;
}
