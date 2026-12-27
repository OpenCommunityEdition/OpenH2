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
	virtual real *get_added_depth_bias_offset(long tag_index) const;
	virtual real *get_added_depth_bias_slope_scale(long tag_index) const;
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
	return c_particle_definition::get_writable(tag_index)->get_shader_template();
}

tag_block *c_particle_shader_template_information::get_parameters(long tag_index) const
{
	return c_particle_definition::get_writable(tag_index)->get_shader_parameters();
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
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->shader_template;
}

string_id *c_shader_shader_template_information::get_material_name(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->material_name;
}

tag_block *c_shader_shader_template_information::get_parameters(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->parameters;
}

word *c_shader_shader_template_information::get_flags(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->flags;
}

real *c_shader_shader_template_information::get_added_depth_bias_offset(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->added_depth_bias_offset;
}

real *c_shader_shader_template_information::get_added_depth_bias_slope_scale(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->added_depth_bias_slope_scale;
}

word *c_shader_shader_template_information::get_specular_type(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->specular_type;
}

word *c_shader_shader_template_information::get_lightmap_type(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->lightmap_type;
}

real *c_shader_shader_template_information::get_lightmap_specular_brightness(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->lightmap_specular_brightness;
}

real *c_shader_shader_template_information::get_lightmap_ambient_bias(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->lightmap_ambient_bias;
}

word *c_shader_shader_template_information::get_level_of_detail_bias(long tag_index) const
{
	return &((s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index))->level_of_detail_bias;
}
