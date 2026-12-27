/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/particle_definitions.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_tag_interface.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- classes */

class c_shader_shader_template_information : public c_shader_template_information
{
public:
	virtual tag_reference *get_shader_template(long tag_index) const;
	virtual string_id *get_material_name(long tag_index) const;
	virtual tag_block *get_parameters(long tag_index) const;
	virtual word *get_flags(long tag_index) const;
	virtual word *get_specular_type(long tag_index) const;
	virtual word *get_lightmap_type(long tag_index) const;
	virtual real *get_lightmap_specular_brightness(long tag_index) const;
	virtual real *get_lightmap_ambient_bias(long tag_index) const;
	virtual word *get_level_of_detail_bias(long tag_index) const;
};

class c_particle_shader_template_information : public c_shader_template_information
{
public:
	virtual tag_reference *get_shader_template(long tag_index) const;
	virtual tag_block *get_parameters(long tag_index) const;
};

/* ---------- globals */

static c_shader_shader_template_information g_shader_definition_interface;
static c_particle_shader_template_information g_particle_definition_interface;

/* ---------- code */

tag_reference *c_particle_shader_template_information::get_shader_template(long tag_index) const
{
	return ((c_particle_definition *)tag_get(PARTICLE_DEFINITION_TAG, tag_index))->get_shader_template();
}

tag_block *c_particle_shader_template_information::get_parameters(long tag_index) const
{
	return ((c_particle_definition *)tag_get(PARTICLE_DEFINITION_TAG, tag_index))->get_shader_parameters();
}

c_shader_template_information *shader_tag_interface_get(unsigned long group_tag)
{
	c_shader_template_information *shader_interface = NULL;

	switch (group_tag)
	{
		case SHADER_DEFINITION_TAG:
			shader_interface = &g_shader_definition_interface;
			break;
		case PARTICLE_DEFINITION_TAG:
			shader_interface = &g_particle_definition_interface;
			break;
	}

	return shader_interface;
}

tag_reference *c_shader_shader_template_information::get_shader_template(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->shader_template;
}

string_id *c_shader_shader_template_information::get_material_name(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->material_name;
}

tag_block *c_shader_shader_template_information::get_parameters(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->parameters;
}

word *c_shader_shader_template_information::get_flags(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->flags;
}

word *c_shader_shader_template_information::get_specular_type(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->specular_type;
}

word *c_shader_shader_template_information::get_lightmap_type(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->lightmap_type;
}

real *c_shader_shader_template_information::get_lightmap_specular_brightness(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->lightmap_specular_brightness;
}

real *c_shader_shader_template_information::get_lightmap_ambient_bias(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->lightmap_ambient_bias;
}

word *c_shader_shader_template_information::get_level_of_detail_bias(long tag_index) const
{
	s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

	return &shader->level_of_detail_bias;
}
