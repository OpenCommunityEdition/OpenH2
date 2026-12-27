/* ---------- headers */

#include "stdafx.h"

#include "ai/cl_engine.h"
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

/* ---------- types */

/* the point sets of the command scripts */
class c_script_point_sets_name_checker : public c_editor_name_checker
{
public:
	c_script_point_sets_name_checker(long scenario_index);

	virtual long get_count() const;
	virtual void get_name(long index, char *name, long maximum_length) const;
	virtual bool names_conflict(long first_index, long second_index) const;
	virtual CString get_error(long first_index, long second_index) const
	{
		char name[32];

		get_name(first_index, name, sizeof(name));

		CString error;

		error.Format("point sets %d and %d have the same name '%s'", first_index, second_index, name);

		return error;
	}

private:
	cs_script_data const *m_script_data;
};

/* ---------- prototypes */

static bool scenario_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index);
static bool trigger_volume_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index);

static void print_scenario_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_trigger_volume_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_recorded_animation_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_cutscene_flag_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);
static void print_camera_point_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name);

static c_editor_name_checker *script_point_sets_name_checker_new(long scenario_index);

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

editor_name_collection_new_proc name_collections[] =
{
	script_point_sets_name_checker_new,
	NULL
};

/* ---------- public code */

c_script_point_sets_name_checker::c_script_point_sets_name_checker(long scenario_index) :
	m_script_data(NULL)
{
	struct scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

	if (scenario->cs_script_data.count > 0)
	{
		m_script_data = cs_scenario_get_script_data(scenario);
	}
}

long c_script_point_sets_name_checker::get_count() const
{
	return m_script_data ? m_script_data->point_sets.count : 0;
}

void c_script_point_sets_name_checker::get_name(long index, char *name, long maximum_length) const
{
	cs_point_set const *point_set = TAG_BLOCK_GET_ELEMENT(&m_script_data->point_sets, index, cs_point_set);

	csstrnzcpy(name, point_set->name, maximum_length);
}

bool c_script_point_sets_name_checker::names_conflict(long first_index, long second_index) const
{
	char first_name[32];
	char second_name[32];

	get_name(first_index, first_name, sizeof(first_name));
	get_name(second_index, second_name, sizeof(second_name));
	csstrnlwr(first_name, sizeof(first_name));
	csstrnlwr(second_name, sizeof(second_name));

	return csstricmp(first_name, second_name) == 0;
}

/* ---------- private code */

static bool scenario_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index)
{
	block_interface_wrapper<scenario_object_name> names(global_scenario_index, block);

	return names[first_index].runtime_object_type != NONE && names[second_index].runtime_object_type != NONE;
}

/* the names of volumes that kill or that switch the bsp do not count */
static bool trigger_volume_names_conflict(editor_name_checker *checker, tag_block *block, long first_index, long second_index)
{
	block_interface_wrapper<scenario_trigger_volume> trigger_volume_block(global_scenario_index, block);
	scenario_trigger_volume &first = trigger_volume_block[first_index];
	scenario_trigger_volume &second = trigger_volume_block[second_index];
	char const *first_name = string_id_get_string_const(first.name);
	char const *second_name = string_id_get_string_const(second.name);

	if (!csstristr(first_name, "kill") && !csstristr(second_name, "kill") &&
		!csstristr(first_name, "bsp") && !csstristr(first_name, "trans") &&
		!csstristr(second_name, "bsp") && !csstristr(second_name, "trans") &&
		csstricmp(first_name, second_name) == 0)
	{
		return true;
	}

	return false;
}

static c_editor_name_checker *script_point_sets_name_checker_new(long scenario_index)
{
	return new c_script_point_sets_name_checker(scenario_index);
}

static void print_scenario_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_object_name> name_block(global_scenario_index, block);
	tag_group *second_group = tag_group_get(object_type_definition_get((e_object_type)name_block[second_index].runtime_object_type)->group_tag);
	tag_group *first_group = tag_group_get(object_type_definition_get((e_object_type)name_block[first_index].runtime_object_type)->group_tag);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		first_group->name, name_block[first_index].runtime_scenario_datum_index,
		second_group->name, name_block[second_index].runtime_scenario_datum_index,
		name_block[first_index].name);
	errors += temporary;
}

static void print_trigger_volume_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_trigger_volume> trigger_volume_block(global_scenario_index, block);

	csnzprintf(temporary, sizeof(temporary), "trigger volumes  %d and %d have the same name \"%s\"\r\n",
		first_index, second_index, string_id_get_string_const(trigger_volume_block[first_index].name));
	errors += temporary;
}

static void print_recorded_animation_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	block_interface_wrapper<recorded_animation_definition> local_block(global_scenario_index, block);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		"recorded_animation", first_index, "recorded_animation", second_index, local_block[first_index].name);
	errors += temporary;
}

static void print_cutscene_flag_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_cutscene_flag> local_block(global_scenario_index, block);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		"cutscene_flag", first_index, "cutscene_flag", second_index, local_block[first_index].name);
	errors += temporary;
}

static void print_camera_point_name_error(editor_name_checker *checker, tag_block *block, CString &errors, long first_index, long second_index, char const *parent_name)
{
	block_interface_wrapper<scenario_cutscene_camera_point> local_block(global_scenario_index, block);

	csnzprintf(temporary, sizeof(temporary), "%s %d and %s %d have the same name \"%s\"\r\n",
		"camera_point", first_index, "camera_point", second_index, local_block[first_index].name);
	errors += temporary;
}
