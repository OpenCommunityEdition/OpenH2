/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "main/console.h"
#include "networking/tools/sql_client.h"
#include "scenario/scenario.h"
#include "source_control/source_control.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "memory/static_arrays.h"
#include "tool/lightmaps/lightmap_farm.h"
#include "tool/lightmaps/lightmaps.h"

#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmap_farm.cpp"

enum
{
	k_lightmap_farm_string_length = 256,
	k_lightmap_farm_query_length = 512,
	k_lightmap_farm_maximum_priority = 10,

	/* the values of the column "status" */
	_lightmap_farm_status_waiting = 0,
	_lightmap_farm_status_running
};

#define k_lightmap_farm_tag_load_flags (FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit))

/* ---------- prototypes */

/* source_control_source_depot.cpp */

/* ---------- globals */

static char const *lightmap_farm_web_page_command = "explorer http://bunbuildserver/lightmap.asp";
static char const *lightmap_farm_server = "bunbuildsql";
static char const *lightmap_farm_database = "lightmap";
static char const *lightmap_farm_user = "lightmap_user";

/* left out here: the original has the password of the server */
static char const *lightmap_farm_password = "";

static char const *scenario_directory_column = "col_scenario_directory";
static char const *bsp_name_column = "col_bsp_name";
static char const *quality_setting_column = "col_quality_setting";
static char const *status_column = "col_status";
static char const *priority_column = "col_priority";
static char const *user_name_column = "col_user_name";
static char const *branch_column = "col_branch";
static char const *bsp_path_column = "col_bsp_path";

/* ---------- code */

static void get_scenario_path_relative_to_root(char const *scenario_directory, char *path)
{
	match_assert(THIS_FILE, 471, scenario_directory);
	csnzprintf(path, k_lightmap_farm_string_length, "tags\\%s.scenario", scenario_directory);
}

static void get_job_query(char const *scenario_directory, char const *bsp_name, char *query)
{
	match_assert(THIS_FILE, 543, scenario_directory);
	match_assert(THIS_FILE, 544, bsp_name);
	match_assert(THIS_FILE, 545, query);
	csnzprintf(
		query,
		k_lightmap_farm_string_length,
		"SELECT * FROM lightmap_table_queue WHERE %s='%s' AND %s='%s' AND (%s='%i' OR %s='%i')",
		scenario_directory_column,
		scenario_directory,
		bsp_name_column,
		bsp_name,
		status_column,
		_lightmap_farm_status_waiting,
		status_column,
		_lightmap_farm_status_running);
}

static void get_bsp_path_relative_to_root(char const *bsp_path_relative_to_scenario, c_static_string<k_lightmap_farm_string_length> *bsp_path_relative_to_root)
{
	match_assert(THIS_FILE, 482, bsp_path_relative_to_scenario);
	match_assert(THIS_FILE, 483, bsp_path_relative_to_root);
	bsp_path_relative_to_root->append("tags\\");
	bsp_path_relative_to_root->append(bsp_path_relative_to_scenario);
	bsp_path_relative_to_root->append(".scenario_structure_bsp");
}

static bool scenario_is_valid(char const *scenario_directory)
{
	bool valid = false;
	char path[k_lightmap_farm_string_length];

	match_assert(THIS_FILE, 501, scenario_directory);
	get_scenario_path_relative_to_root(scenario_directory, path);
	if (!source_control_initialized())
	{
		source_control_initialize();
	}
	if (!source_control_logged_on())
	{
		console_printf("couldn't log into source control");
		console_printf("I can't log in to source control, so I'm going to assume your scenario directory is valid\n");
		valid = true;
	}
	else
	{
		unsigned long flags = source_control_get_file_flags(path);

		if (flags)
		{
			if (TEST_FLAG(flags, _source_control_file_controlled_bit))
			{
				valid = true;
			}
			else
			{
				console_printf("%s does not exist in source control\n", path);
			}
		}
		else
		{
			console_printf("the scenario file %s does not exist in source control (or on disk)\n", path);
		}
	}

	return valid;
}

static bool bsp_path_is_valid(c_static_string<k_lightmap_farm_string_length> const *bsp_path)
{
	bool valid = false;
	c_static_string<k_lightmap_farm_string_length> path;

	match_assert(THIS_FILE, 687, bsp_path);
	if (!source_control_initialized())
	{
		source_control_initialize();
	}
	if (!source_control_logged_on())
	{
		console_printf("couldn't log into source control");
		console_printf("I can't log in to source control, so I'm going to assume your bsp name is valid\n");
		valid = true;
	}
	else
	{
		unsigned long flags;

		get_bsp_path_relative_to_root(bsp_path->get_string(), &path);
		flags = source_control_get_file_flags(path);
		if (flags)
		{
			if (TEST_FLAG(flags, _source_control_file_controlled_bit))
			{
				valid = true;
			}
			else
			{
				console_printf("%s does not exist in source control\n", path);
			}
		}
		else
		{
			console_printf("the bsp %s does not exist in source control (or on disk)\n", path);
		}
	}

	return valid;
}

static void get_bsp_name_from_path(c_static_string<k_lightmap_farm_string_length> const *bsp_path, c_static_string<k_lightmap_farm_string_length> *out_bsp_name)
{
	match_assert(THIS_FILE, 766, bsp_path);
	match_assert(THIS_FILE, 767, out_bsp_name);
	out_bsp_name->set(strrchr(bsp_path->get_string(), '\\') + 1);
}

static bool priority_is_valid(long priority)
{
	bool valid = true;

	if (priority <= 0 || priority > k_lightmap_farm_maximum_priority)
	{
		console_printf("priority must be from 1-10 (1 is highest)\n");
		valid = false;
	}

	return valid;
}

static bool insert_job(char const *scenario_directory, char const *bsp_name, char const *quality_setting, long priority, char const *user, char const *branch, char const *bsp_path)
{
	s_sql_client sql_client;
	bool success;

	match_assert(THIS_FILE, 420, scenario_directory);
	match_assert(THIS_FILE, 421, bsp_name);
	match_assert(THIS_FILE, 422, quality_setting);
	match_assert(THIS_FILE, 423, user);
	match_assert(THIS_FILE, 424, branch);
	match_assert(THIS_FILE, 425, bsp_path);

	success = sql_client_initialize(&sql_client, lightmap_farm_server, lightmap_farm_database, lightmap_farm_user, lightmap_farm_password);
	if (!success)
	{
		error(_error_silent, "failed to initialize sql client");
	}
	else
	{
		c_static_string<k_lightmap_farm_query_length> query;

		query.print(
			"INSERT INTO lightmap_table_queue (%s, %s, %s, %s, %s, %s, %s, %s) VALUES ('%s', '%s', '%s', '%i', '%i', '%s', '%s', '%s')",
			scenario_directory_column,
			bsp_name_column,
			quality_setting_column,
			status_column,
			priority_column,
			user_name_column,
			branch_column,
			bsp_path_column,
			scenario_directory,
			bsp_name,
			quality_setting,
			_lightmap_farm_status_waiting,
			priority,
			user,
			branch,
			bsp_path);
		success = sql_client_insert(&sql_client, query.get_string());
		if (!success)
		{
			error(_error_silent, "failed to insert job in lightmap farm");
		}
		sql_client_dispose(&sql_client);
	}

	return success;
}

static bool job_is_new(char const *scenario_directory, char const *bsp_name)
{
	bool result = true;
	s_sql_client sql_client;

	match_assert(THIS_FILE, 572, scenario_directory);
	match_assert(THIS_FILE, 573, bsp_name);

	if (!sql_client_initialize(&sql_client, lightmap_farm_server, lightmap_farm_database, lightmap_farm_user, lightmap_farm_password))
	{
		error(_error_silent, "failed to initialize sql client");
	}
	else
	{
		char query[k_lightmap_farm_string_length];
		long record_count = 0;

		get_job_query(scenario_directory, bsp_name, query);
		if (sql_client_select(&sql_client, query, &record_count) && record_count > 0)
		{
			result = false;
		}
	}

	return result;
}

static bool get_bsp_path(char const *scenario_directory, char const *bsp_name, c_static_string<k_lightmap_farm_string_length> *out_bsp_path)
{
	bool found = false;
	long scenario_index;

	match_assert(THIS_FILE, 607, scenario_directory);
	match_assert(THIS_FILE, 608, bsp_name);
	match_assert(THIS_FILE, 609, out_bsp_path);

	scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_directory, k_lightmap_farm_tag_load_flags);
	if (scenario_index != NONE)
	{
		struct scenario const *scenario = (struct scenario const *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		for (short structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count && !found; structure_bsp_index++)
		{
			c_static_string<k_lightmap_farm_string_length> path;
			c_static_string<k_lightmap_farm_string_length> name;

			path.set(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference const)->structure_bsp.name);
			get_bsp_name_from_path(&path, &name);
			if (strcmp(name, bsp_name) == 0)
			{
				out_bsp_path->set(path);
				found = true;
			}
		}
		tag_unload(scenario_index);
	}

	return found;
}

static bool bsp_is_in_scenario(char const *scenario_directory, char const *bsp_name)
{
	bool found = false;
	long scenario_index;

	match_assert(THIS_FILE, 648, scenario_directory);
	match_assert(THIS_FILE, 649, bsp_name);

	scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_directory, k_lightmap_farm_tag_load_flags);
	if (scenario_index != NONE)
	{
		struct scenario const *scenario = (struct scenario const *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		for (short structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count && !found; structure_bsp_index++)
		{
			c_static_string<k_lightmap_farm_string_length> path;
			c_static_string<k_lightmap_farm_string_length> name;

			path.set(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference const)->structure_bsp.name);
			get_bsp_name_from_path(&path, &name);
			if (strcmp(name, bsp_name) == 0)
			{
				found = true;
			}
		}
		tag_unload(scenario_index);
	}

	return found;
}

static bool update_job(long sql_record_id, structure_lightmap const *lightmap)
{
	char query[k_lightmap_farm_query_length] = { 0 };
	s_sql_client sql_client;
	bool success = sql_client_initialize(&sql_client, lightmap_farm_server, lightmap_farm_database, lightmap_farm_user, lightmap_farm_password);

	if (!success)
	{
		console_printf("failed to initialize sql client");
	}
	else
	{
		csnzprintf(query, sizeof(query), "UPDATE lightmap_table_queue set col_luminels = '%f' where id = '%i'", lightmap->luminels_per_world_unit, sql_record_id);
		success = sql_client_update(&sql_client, query);
		if (!success)
		{
			console_printf("failed to update sql");
		}
		else
		{
			console_printf("sql record %i updated", sql_record_id);
		}
		sql_client_dispose(&sql_client);
	}

	return success;
}

static void lightmap_farm_update_sql(char const *scenario_directory, char const *bsp_name, long sql_record_id)
{
	if (!bsp_name)
	{
		console_printf("bsp name invalid");
	}
	else if (sql_record_id <= 0)
	{
		console_printf("sql record id invalid");
	}
	else
	{
		char lightmap_path[1024] = { 0 };
		long lightmap_index;

		csnzprintf(lightmap_path, sizeof(lightmap_path), "%s_%s_lightmap", scenario_directory, bsp_name);
		lightmap_index = tag_load(STRUCTURE_LIGHTMAP_TAG, lightmap_path, FLAG(_tag_load_without_children_bit));
		if (lightmap_index == NONE)
		{
			console_printf("scenario structure lightmap does not exist for %s, exiting..", bsp_name);
		}
		else
		{
			structure_lightmap const *lightmap = (structure_lightmap const *)tag_get(STRUCTURE_LIGHTMAP_TAG, lightmap_index);

			if (!lightmap)
			{
				console_printf("failed to load lightmap, exiting..");
			}
			else
			{
				update_job(sql_record_id, lightmap);
			}
		}
	}
}

static void lightmap_farm_insert_jobs(char const *scenario_directory, char const *bsp_name, char const *quality_setting, long priority, char const *branch)
{
	bool success = false;
	long scenario_index = NONE;
	char user[128];

	match_assert(THIS_FILE, 211, scenario_directory);
	match_assert(THIS_FILE, 212, bsp_name);
	match_assert(THIS_FILE, 213, quality_setting);
	match_assert(THIS_FILE, 214, branch);

	if (!lightmap_quality_setting_is_valid(quality_setting, false))
	{
		console_printf("quality setting is not valid, valid settings are:\n");
		lightmap_print_quality_settings(false);
		return;
	}
	if (!priority_is_valid(priority))
	{
		console_printf("priority setting not valid\n");
		return;
	}
	if (!scenario_is_valid(scenario_directory))
	{
		console_printf("you gave me a bad scenario (or it's not checked in)\n");
		return;
	}

	system_get_user_name(user, sizeof(user));
	if (strncmp(bsp_name, "all", strlen(bsp_name)) != 0)
	{
		if (!bsp_is_in_scenario(scenario_directory, bsp_name))
		{
			console_printf("you gave me a bad bsp (or it's not checked in)\n");
		}
		else if (!job_is_new(scenario_directory, bsp_name))
		{
			console_printf("looks like this scenario/bsp pair is already in the farm, so I'm not inserting a new job");
		}
		else
		{
			c_static_string<k_lightmap_farm_string_length> path;

			get_bsp_path(scenario_directory, bsp_name, &path);
			if (!bsp_path_is_valid(&path))
			{
				console_printf("you gave me a bad bsp (or it's not checked in)\n");
			}
			else
			{
				success = insert_job(scenario_directory, bsp_name, quality_setting, priority, user, branch, path);
				if (!success)
				{
					console_printf("ERROR: failed to insert lightmap job, check web page!\n");
				}
			}
		}
	}
	else
	{
		scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_directory, k_lightmap_farm_tag_load_flags);
		if (scenario_index == NONE)
		{
			console_printf("I couldn't load the scenario you specified, so I'm not inserting any jobs\n");
		}
		else
		{
			struct scenario const *scenario = (struct scenario const *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
			bool valid = false;
			short structure_bsp_index;

			/* all of them or none */
			for (structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
			{
				c_static_string<k_lightmap_farm_string_length> path;
				c_static_string<k_lightmap_farm_string_length> name;

				path.set(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference const)->structure_bsp.name);
				get_bsp_name_from_path(&path, &name);
				valid = bsp_path_is_valid(&path);
				if (!valid)
				{
					console_printf("Looks like %s is either checked out or does not exist\n", name);
					break;
				}
				valid = job_is_new(scenario_directory, name);
				if (!valid)
				{
					console_printf("looks like this scenario/bsp pair is already in the farm, so I'm not inserting a new job");
					break;
				}
			}

			if (!valid)
			{
				console_printf("problems with the bsps in this scenario, not inserting lightmap jobs\n");
			}
			else
			{
				for (structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
				{
					c_static_string<k_lightmap_farm_string_length> path;
					c_static_string<k_lightmap_farm_string_length> name;

					path.set(TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference const)->structure_bsp.name);
					get_bsp_name_from_path(&path, &name);
					success = insert_job(scenario_directory, name, quality_setting, priority, user, branch, path);
					if (!success)
					{
						console_printf("ERROR: failed to insert lightmap job, check web page!\n");
						break;
					}
				}
			}
		}
		if (scenario_index != NONE)
		{
		}
	}

	if (scenario_index != NONE)
	{
		tag_unload(scenario_index);
	}

	if (success)
	{
		system(lightmap_farm_web_page_command);
	}
}

void lightmap_farm_command(char const **argv)
{
	match_assert(THIS_FILE, 80, argv[0]);
	match_assert(THIS_FILE, 81, argv[1]);
	match_assert(THIS_FILE, 82, argv[2]);
	match_assert(THIS_FILE, 83, argv[3]);
	match_assert(THIS_FILE, 84, argv[4]);

	char const *scenario_directory = argv[0];
	char const *bsp_name = argv[1];
	char const *quality_setting = argv[2];
	long priority = atoi(argv[3]);
	char const *branch = argv[4];

	lightmap_farm_insert_jobs(scenario_directory, bsp_name, quality_setting, priority, branch);
}

void lightmap_farm_update_sql_command(char const **argv)
{
	char const *scenario_directory = argv[0];
	char const *bsp_name = argv[1];
	long sql_record_id = atoi(argv[2]);

	lightmap_farm_update_sql(scenario_directory, bsp_name, sql_record_id);
}
