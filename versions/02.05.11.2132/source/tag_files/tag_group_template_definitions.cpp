/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tag_group_template_definitions.cpp"

/* ---------- code */

bool tag_template_build_function_parameter(char const *name, c_function_editor_definition *definition, s_tag_template_parameter *out_template_parameter)
{
	match_assert(THIS_FILE, 19, out_template_parameter);

	out_template_parameter->name = string_id_new(name);
	out_template_parameter->type = _field_custom;
	out_template_parameter->definition = definition;
	out_template_parameter->id = 'fned';

	return true;
}
