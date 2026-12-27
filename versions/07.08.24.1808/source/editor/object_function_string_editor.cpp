/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/object_function_string_editor.h"
#include "guerilla/tag_utilities.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "architect/h2alang/h2alang.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "..\\editor\\object_function_string_editor.cpp"

/* ---------- globals */

c_object_function_string_editor g_object_function_string_editor(true);
c_object_function_string_editor g_object_type_function_string_editor(false);

/* ---------- code */

void c_object_function_string_editor::add_strings(long parent_index, enum_definition const *definition)
{
	for (long i = 0; i < definition->count; i++)
	{
		add_string(parent_index, i, c_string_resource(definition->strings[i]).c_str());
	}
}

void c_object_function_string_editor::dispose(void)
{
	clear();
}

void c_object_function_string_editor::initialize(long tag_index)
{
	clear();

	/* Not used. The type of the flags is a guess, the name and the size are known. */
	c_flags<e_object_type, unsigned long, NUMBER_OF_OBJECT_TYPES> valid_object_flags;
	unsigned long group_tag = tag_get_group_tag(tag_index);
	long menu_count = 0;
	e_object_type object_type = object_type_from_group_tag(group_tag);

	if (object_type != NONE)
	{
		object_type_definition *type_definition = object_type_definition_get(object_type);

		for (long i = 0; type_definition->part_definitions[i]; i++)
		{
			if (type_definition->part_definitions[i]->export_functions)
			{
				menu_count++;
			}
		}
	}

	bool has_tag_functions = include_tag_functions && tag_is_of_tag(group_tag, OBJECT_DEFINITION_TAG);

	if (has_tag_functions)
	{
		if (match_assert_return(THIS_FILE, 65, object_definition_get(tag_index))->object.functions.count > 0)
		{
			menu_count++;
		}
	}

	long root_index = add_root(menu_count);
	long menu_index = 0;

	if (has_tag_functions && object_definition_get(tag_index)->object.functions.count > 0)
	{
		object_definition *object_definition = object_definition_get(tag_index);
		long parent_index = add_child(root_index, menu_index, object_definition->object.functions.count, c_string_converter(tag_name_strip_path(tag_get_name(tag_index))).get_wide(), false);

		for (long i = 0; i < object_definition->object.functions.count; i++)
		{
			s_object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 85, object_definition)->object.functions, i, s_object_function_definition);

			add_string(parent_index, i, c_string_converter(string_id_get_string_const(function->export_name)).get_wide());
		}
		menu_index++;
	}

	if (object_type != NONE)
	{
		object_type_definition *type_definition = object_type_definition_get(object_type);

		for (long i = 0; type_definition->part_definitions[i]; i++)
		{
			enum_definition const *export_functions = type_definition->part_definitions[i]->export_functions;

			if (export_functions)
			{
				long parent_index = add_child(root_index, menu_index, export_functions ? export_functions->count : 0, c_string_converter(type_definition->part_definitions[i]->name).get_wide(), false);

				if (export_functions)
				{
					add_strings(parent_index, export_functions);
				}
				menu_index++;
			}
		}
	}

	sort();
}

#endif // TAG_BUILD
