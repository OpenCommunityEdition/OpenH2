/* The name of this file is that of May 2003, in the linker map: it has no assertions. */

/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_facade_interface.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "source_control/source_control.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "memory/static_arrays.h"

/* ---------- prototypes */

bool editor_save_tag_scenario(bool save_as);
bool editor_save_as_scenario(void);
bool scenario_save_temporary(long scenario_index);
bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as);
bool scenario_update_from_source_control(long scenario_index);
bool scenario_checkin(long scenario_index);

static void add_tag_path(array_template<s_source_control_path> *paths, tag_reference const *reference);
static void add_resource_paths(array_template<s_source_control_path> *paths, long scenario_index);
void scenario_add_to_source_control(long scenario_index);

/* ---------- code */

bool scenario_save_temporary(long scenario_index)
{
	c_static_string<256> new_scenario_name;
	bool saved;

	new_scenario_name.print("temp_scenario\\%s", tag_get_name(scenario_index));
	saved = tag_rename(scenario_index, new_scenario_name.get_string());

	if (saved)
	{
		saved = tag_save(scenario_index);
	}

	return saved;
}

bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as)
{
	struct scenario *scenario = (struct scenario *)tag_get('scnr', scenario_index);
	bool editable = true;
	bool exists = tag_exists(tag_get_group_tag(scenario_index), tag_get_name(scenario_index));
	bool save_all = !exists || save_as;
	bool success = true;

	if (!scenario->scenario_resources.count && !split)
	{
		success = false;
	}
	else if (scenario->scenario_resources.count)
	{
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

		if (resources->references.count != NUMBER_OF_SCENARIO_RESOURCE_TYPES && tag_file_read_only(tag_get_group_tag(scenario_index), tag_get_name(scenario_index)))
		{
			editable = false;
			success = !split;
		}
	}

	if (success)
	{
		success = false;

		if (!scenario_has_split_resources(scenario_index) && split)
		{
			scenario_resource_make_valid_for_scenario(scenario_index);
		}

		if (scenario_has_split_resources(scenario_index))
		{
			scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

			if (scenario_has_split_scenario_resources(scenario_index) || split)
			{
				scenario_resource_save_begin(resources, editable);

				{
					CString resource_path(tag_get_name(scenario_index));
					long count;

					resource_path.Insert(resource_path.ReverseFind('\\'), "\\resources");
					count = resources->references.count;

					for (long type = 0; type < count; type++)
					{
						if (scenario_resource_save(scenario_index, resource_path, resources, (scenario_resource_type)type, save) && save)
						{
							console_printf("Saving resource '%s' succeeded", scenario_get_scenario_resource_name((scenario_resource_type)type));
						}
					}
				}

				scenario_resource_save_end(resources, split, save);
			}

			success = true;
		}
	}

	if (scenario_has_split_ai_resources(scenario_index) && (scenario_active_ai_resource_editable(scenario_index) || save_all))
	{
		bool saved;

		if (exists)
		{
			if (save_all)
			{
				scenario_rename_ai_resources(scenario_index);
			}

			saved = scenario_save_ai_resource(scenario_index, scenario_get_active_ai_type());
			console_printf("Saving %s AI %s.", scenario_get_ai_type_name(scenario_get_active_ai_type()), saved ? "succeeded" : "failed");
		}
		else
		{
			saved = scenario_split_ai_resources(scenario_index, scenario_get_active_ai_type());
		}

		success = (saved || save_all) && success;
	}

	if (scenario_has_split_hs_source(scenario_index) && !exists)
	{
		scenario_unsplit_hs_source(scenario_index);
		scenario_split_hs_source(scenario_index);
	}

	if (success)
	{
		scenario_add_to_source_control(scenario_index);
	}

	return success;
}

static void add_tag_path(array_template<s_source_control_path> *paths, tag_reference const *reference)
{
	s_file_reference file;
	s_source_control_path *path = paths->get_new_element();

	tag_file_get_file_reference(&file, reference->group_tag, reference->name);
	file_reference_get_path(&file, path->path);
}

static void add_resource_paths(array_template<s_source_control_path> *paths, long scenario_index)
{
	s_scenario_split_resource_state state;

	scenario_initialize_resource_state(&state);
	scenario_save_resource_state(scenario_index, &state);

	if (state.resources.count)
	{
		scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&state.resources, 0, scenario_resources_definition);
		long index;

		for (index = 0; index < resources->references.count; index++)
		{
			add_tag_path(paths, TAG_BLOCK_GET_ELEMENT(&resources->references, index, tag_reference));
		}

		for (index = 0; index < resources->ai_resources.count; index++)
		{
			add_tag_path(paths, TAG_BLOCK_GET_ELEMENT(&resources->ai_resources, index, tag_reference));
		}

		for (index = 0; index < resources->script_sources.count; index++)
		{
			add_tag_path(paths, TAG_BLOCK_GET_ELEMENT(&resources->script_sources, index, tag_reference));
		}
	}

	scenario_destroy_resource_state(&state);
}

bool scenario_update_from_source_control(long scenario_index)
{
	long new_scenario_index = scenario_index;
	char const *name = tag_get_name(new_scenario_index);
	unsigned long group_tag = tag_get_group_tag(new_scenario_index);
	bool success = true;
	s_file_reference file;
	char path[256];

	tag_file_get_file_reference(&file, group_tag, name);
	file_reference_get_path(&file, path);

	if (TEST_FLAG(source_control_get_file_flags(path), _source_control_file_different_bit))
	{
		if (!source_control_get_latest_file(path))
		{
			terminal_printf(global_real_argb_red, source_control_get_error());
			success = false;
		}
		else
		{
			new_scenario_index = tag_load(group_tag, name, 13);

			if (new_scenario_index == NONE)
			{
				return true;
			}
		}
	}

	if (success)
	{
		if (scenario_has_split_resources(new_scenario_index))
		{
			array_template<s_source_control_path> paths;

			add_resource_paths(&paths, new_scenario_index);

			if (source_control_update_files(&paths))
			{
				terminal_printf(global_real_argb_red, source_control_get_error());
				global_editor_facade->reload_to_current_state(true);
				terminal_printf(global_real_argb_green, "updated '%s' successfully", tag_name_strip_path(tag_get_name(new_scenario_index)));
			}
			else
			{
				terminal_printf(global_real_argb_red, source_control_get_error());
			}
		}
		else
		{
			global_editor_facade->reload_to_current_state(false);
		}
	}

	if (new_scenario_index != NONE && new_scenario_index != scenario_index)
	{
		tag_unload(new_scenario_index);
	}

	return true;
}

bool scenario_checkin(long scenario_index)
{
	if (editor_save_tag_scenario(false) || editor_save_as_scenario())
	{
		array_template<s_source_control_path> paths;
		s_file_reference file;
		char const *name = tag_get_name(scenario_index);
		unsigned long group_tag = tag_get_group_tag(scenario_index);

		tag_file_get_file_reference(&file, group_tag, name);
		file_reference_get_path(&file, paths.get_new_element()->path);
		add_resource_paths(&paths, scenario_index);
		source_control_checkin_and_checkout_files(&paths);
	}

	return true;
}

void scenario_add_to_source_control(long scenario_index)
{
	if (source_control_logged_on())
	{
		s_file_reference file;
		char path[256];
		char const *name = tag_get_name(scenario_index);
		unsigned long group_tag = tag_get_group_tag(scenario_index);

		tag_file_get_file_reference(&file, group_tag, name);
		file_reference_get_path(&file, path);

		bool checked_out = TEST_FLAG(source_control_get_file_flags(path), _source_control_file_checked_out_bit);

		if (checked_out)
		{
			array_template<s_source_control_path> paths;

			add_resource_paths(&paths, scenario_index);
			source_control_add_files(&paths);
		}
	}
}
