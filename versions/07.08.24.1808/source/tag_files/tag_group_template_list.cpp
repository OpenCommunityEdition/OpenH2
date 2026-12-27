/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_template_list.h"
#include "shaders/shader_template_interface.h"

/* ---------- globals */

extern s_tag_template_definition g_sound_effect_tag_template_definition;
extern s_tag_template_definition g_particle_movement_tag_template_definition;

static s_tag_template_definition const *g_tag_template_definitions[] =
{
	&g_shader_tag_template_definition,
	&g_particle_tag_template_definition,
	&g_sound_effect_tag_template_definition,
	&g_particle_movement_tag_template_definition
};

/* ---------- code */

s_tag_template_definition const *tag_template_definition_get(unsigned long group_tag)
{
	unsigned long index;

	for (index = 0; index < NUMBEROF(g_tag_template_definitions); index++)
	{
		if (group_tag == g_tag_template_definitions[index]->group_tag)
		{
			break;
		}
	}

	return _tmpl_IN_RANGE<unsigned long>(index, 0, NUMBEROF(g_tag_template_definitions) - 1) ? g_tag_template_definitions[index] : NULL;
}
