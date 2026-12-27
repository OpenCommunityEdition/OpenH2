/* ---------- headers */

#include "stdafx.h"
#include "main/console.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "memory/static_arrays.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\scenario_save.cpp"

/* ---------- prototypes */

bool scenario_save_temporary(long scenario_index);
bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as);

/* ---------- code */

bool scenario_save_temporary(long scenario_index)
{
	bool saved = false;
	c_static_string<256> new_scenario_name;

	new_scenario_name.print("temp_scenario\\%s", tag_get_name(scenario_index));
	saved = tag_rename(scenario_index, new_scenario_name);

	if (saved)
	{
		saved = tag_save(scenario_index);
	}

	return saved;
}

bool editor_save_scenario_resources(long scenario_index, bool split, bool save, bool save_as)
{
	match_line_base(50);
	struct scenario *scenario = (struct scenario *)tag_get('scnr', scenario_index);
	bool editable = true;
	bool success = true;
	bool exists = tag_exists(tag_get_group_tag(scenario_index), tag_get_name(scenario_index));
	bool save_all = !exists || save_as;

	if (!scenario->scenario_resources.count && !split)
	{
		editable = false;
		success = false;
	}
	else if (scenario->scenario_resources.count &&
		TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 15, scenario)->scenario_resources, 0, scenario_resources_definition)->references.count != NUMBER_OF_SCENARIO_RESOURCE_TYPES &&
		tag_file_read_only(tag_get_group_tag(scenario_index), tag_get_name(scenario_index)))
	{
		editable = false;
		success = !split;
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
			scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 35, scenario)->scenario_resources, 0, scenario_resources_definition);

			if (scenario_has_split_scenario_resources(scenario_index) || split)
			{
				scenario_resource_save_begin(resources, editable);

				{
					CString resource_path(tag_get_name(scenario_index));

					resource_path.Insert(resource_path.ReverseFind('\\'), _T("\\resources"));

					long count = resources->references.count;

					for (long type = 0; type < count; type++)
					{
						bool saved = scenario_resource_save(scenario_index, c_string_converter(resource_path).get_utf8(), resources, (scenario_resource_type)type, save);

						if (saved && save)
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
		bool saved = false;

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

	return success;
}
