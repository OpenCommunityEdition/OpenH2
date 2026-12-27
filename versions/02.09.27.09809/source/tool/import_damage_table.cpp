/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game_globals.h"
#include "main/console.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/import_damage_table.h"
#include "toolbox/file_parser.h"

/* ---------- constants */

#define THIS_FILE ".\\import_damage_table.cpp"

enum
{
	FIRST_DATA_ROW = 2,
	FIRST_DATA_COLUMN = 2
};

/* ---------- code */

void import_damage_table(char **arguments)
{
	if (tag_exists(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals") && !tag_file_read_only(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals"))
	{
		s_file_reference damage_table_reference;
		unsigned long file_error_code;

		file_reference_create_from_path(&damage_table_reference, "data\\globals\\armor_vs_damage.csv", false);

		if (file_open(&damage_table_reference, FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit), &file_error_code))
		{
			unsigned long text_size;
			char *data = (char *)file_read_into_memory(&damage_table_reference, &text_size);
			bool success = true;
			validating_file_parser damage_table_parser(data, text_size, "\r\n");
			long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
			s_game_globals *globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, globals_index);
			s_damage_globals_definition *damage_table;
			char damage_group_string[128];
			long row;

			tag_block_delete_all_elements(&globals->damage_table);
			tag_block_add_element(&globals->damage_table);
			damage_table = TAG_BLOCK_GET_ELEMENT(&globals->damage_table, 0, s_damage_globals_definition);

			// the first line has the names of the damage groups
			if (damage_table_parser.try_to_advance_line())
			{
				char damage_type_string[128];

				damage_table_parser.get_string(damage_type_string, sizeof(damage_type_string), ',');

				if (strlen(damage_type_string))
				{
					console_warning("ignoring first entry in damage table: '%s'", damage_type_string);
				}

				while (!damage_table_parser.at_end_of_line())
				{
					long group_index;

					damage_table_parser.get_string(damage_type_string, sizeof(damage_type_string), ',');
					group_index = tag_block_add_element(&damage_table->damage_groups);

					if (group_index != NONE)
					{
						s_damage_group_definition *group = TAG_BLOCK_GET_ELEMENT(&damage_table->damage_groups, group_index, s_damage_group_definition);

						group->name = string_id_new(damage_type_string);
					}
					else
					{
						error(_error_silent, "### ERROR could not add damage group '%s'", damage_type_string);
						success = false;
						break;
					}
				}
			}

			// every other line has the name of an armor, and its modifier for each group
			for (row = FIRST_DATA_ROW; damage_table_parser.try_to_advance_line(); row++)
			{
				char armor_type_string[128];
				string_id armor_name;

				damage_table_parser.get_string(armor_type_string, sizeof(armor_type_string), ',');
				armor_name = string_id_new(armor_type_string);

				if (armor_name != _string_id_empty_string)
				{
					for (long group_index = 0; !damage_table_parser.at_end_of_line(); group_index++)
					{
						s_damage_group_definition *group;
						long modifier_index;
						real damage_modifier;

						damage_table_parser.get_real(&damage_modifier, ',');

						if (!damage_table_parser.last_field_valid())
						{
							console_warning("cell (%d, %d) has an invalid modifier number", row, group_index + FIRST_DATA_COLUMN);
							damage_modifier = 1.0f;
						}

						group = TAG_BLOCK_GET_ELEMENT(&damage_table->damage_groups, group_index, s_damage_group_definition);
						modifier_index = tag_block_add_element(&group->armor_modifiers);

						if (modifier_index != NONE)
						{
							s_armor_modifier_definition *armor_modifier = TAG_BLOCK_GET_ELEMENT(&group->armor_modifiers, modifier_index, s_armor_modifier_definition);

							armor_modifier->adjustment = damage_modifier;
							armor_modifier->name = armor_name;
						}
						else
						{
							string_id_get_string(group->name, damage_group_string);
							error(_error_silent, "### ERROR could not add armor '%s' to damage group '%s'", armor_type_string, damage_group_string);
							success = false;
							break;
						}
					}
				}
				else
				{
					console_warning("ignoring row %d with empty armor name", row);
				}
			}

			if (success && tag_save(globals_index))
			{
				console_printf("updated global damage table");
			}
			else
			{
				error(_error_silent, "### ERROR couldn't update global damage table");
			}

			tag_unload(globals_index);
			debug_free(data, THIS_FILE, 149);
		}
		else
		{
			error(_error_silent, "### ERROR could not find 'data\\globals\\armor_vs_damage.csv' to update damage table");
		}
	}
	else
	{
		error(_error_silent, "### ERROR game globals not checked out");
	}
}
