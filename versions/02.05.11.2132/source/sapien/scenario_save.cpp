/* ---------- headers */

#include "stdafx.h"
#include "scenario_save.h"

#include "main/console.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- code */

bool editor_save_scenario_resources(long scenario_index, bool create_resources, bool check_read_only)
{
	scenario *scenario = scenario_get(scenario_index);
	bool scenario_exists = tag_exists(tag_get_group_tag(scenario_index), tag_get_name(scenario_index));
	tag_block *resources_block = &scenario->scenario_resources;
	bool success;

	if (scenario->scenario_resources.count == 0 && !create_resources)
	{
		success = false;
	}
	else if (scenario->scenario_resources.count != 0 &&
		TAG_BLOCK_GET_ELEMENT(resources_block, 0, scenario_resources_definition)->references.count != NUMBER_OF_SCENARIO_RESOURCE_TYPES &&
		tag_file_read_only(tag_get_group_tag(scenario_index), tag_get_name(scenario_index)))
	{
		success = false;
	}
	else
	{
		success = false;

		if (!scenario_has_split_resources(scenario_index) && create_resources)
		{
			scenario_resource_make_valid_for_scenario(scenario_index);
		}

		if (scenario_has_split_resources(scenario_index))
		{
			scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(resources_block, 0, scenario_resources_definition);

			if (scenario_has_split_scenario_resources(scenario_index) || create_resources)
			{
				scenario_resource_save_begin(resources);

				{
					CString resource_name(tag_get_name(scenario_index));
					long type;

					resource_name.Insert(resource_name.ReverseFind('\\'), "\\resources");

					for (type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
					{
						if (scenario_resource_save(scenario_index, resource_name, resources, (scenario_resource_type)type, check_read_only))
						{
							console_printf("Saving resource '%s' succeeded", scenario_get_scenario_resource_name((scenario_resource_type)type));
						}
					}
				}

				scenario_resource_save_end(resources, create_resources, check_read_only);
			}

			success = true;
		}
	}

	if (scenario_has_split_ai_resources(scenario_index) && scenario_active_ai_resource_editable(scenario_index))
	{
		bool ai_saved;

		if (scenario_exists)
		{
			ai_saved = scenario_save_ai_resource(scenario_index, scenario_get_active_ai_type());
			console_printf("Saving %s AI %s.", scenario_get_ai_type_name(scenario_get_active_ai_type()), ai_saved ? "succeeded" : "failed");
		}
		else
		{
			ai_saved = scenario_split_ai_resources(scenario_index, scenario_get_active_ai_type());
		}

		success = ai_saved && success;
	}

	if (scenario_has_split_hs_source(scenario_index) && !scenario_exists)
	{
		scenario_unsplit_hs_source(scenario_index);
		scenario_split_hs_source(scenario_index);
	}

	return success;
}
