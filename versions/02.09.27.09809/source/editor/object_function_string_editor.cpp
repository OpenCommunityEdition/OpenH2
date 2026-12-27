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

#ifdef TAG_BUILD

/* ---------- globals */

c_object_function_string_editor g_object_function_string_editor(true);
c_object_function_string_editor g_object_type_function_string_editor(false);

/* ---------- code */

void c_object_function_string_editor::add_strings(long parent_index, enum_definition const *definition)
{
	for (long i = 0; i < definition->count; i++)
	{
		add_string(parent_index, i, definition->strings[i]);
	}
}

void c_object_function_string_editor::dispose(void)
{
	clear();
}

void c_object_function_string_editor::initialize(long tag_index)
{
	unsigned long group_tag;
	e_object_type object_type;
	bool has_tag_functions;
	long menu_count;
	long menu_index;
	long root_index;
	/* Not used. The variable is inferred from the Vista build of August 2007, which has its name and size; the type of the flags is a guess. */
	c_flags<e_object_type, unsigned long, NUMBER_OF_OBJECT_TYPES> valid_object_flags;

	clear();

	group_tag = tag_get_group_tag(tag_index);
	menu_count = 0;
	object_type = object_type_from_group_tag(group_tag);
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

	has_tag_functions = include_tag_functions && tag_is_of_tag(group_tag, OBJECT_DEFINITION_TAG);
	if (has_tag_functions)
	{
		if (((object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index))->object.functions.count > 0)
		{
			menu_count++;
		}
	}

	root_index = add_root(menu_count);
	menu_index = 0;

	if (has_tag_functions && ((object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index))->object.functions.count > 0)
	{
		object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, tag_index);
		long parent_index = add_child(root_index, menu_index, definition->object.functions.count, tag_name_strip_path(tag_get_name(tag_index)), false);

		for (long i = 0; i < definition->object.functions.count; i++)
		{
			add_string(parent_index, i, string_id_get_string_const(TAG_BLOCK_GET_ELEMENT(&definition->object.functions, i, s_object_function_definition)->export_name));
		}
		menu_index++;
	}

	if (object_type != NONE)
	{
		object_type_definition **part_definitions = object_type_definition_get(object_type)->part_definitions;

		for (long i = 0; part_definitions[i]; i++)
		{
			enum_definition const *export_functions = part_definitions[i]->export_functions;

			if (export_functions)
			{
				long parent_index = add_child(root_index, menu_index, export_functions->count, part_definitions[i]->name, false);

				add_strings(parent_index, export_functions);
				menu_index++;
			}
		}
	}

	sort();
}

#endif // TAG_BUILD
