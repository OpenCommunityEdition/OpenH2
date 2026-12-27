#ifndef __SHADER_TAG_INTERFACE_H__
#define __SHADER_TAG_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- classes */

/* Where a group of tags with a shader template keeps the parameters of the shader. NULL: it does not have that one. */
class c_shader_template_information
{
public:
	virtual tag_reference *get_shader_template(long tag_index) const = 0;

	virtual string_id *get_material_name(long tag_index) const
	{
		return NULL;
	}

	virtual tag_block *get_parameters(long tag_index) const = 0;

	virtual word *get_flags(long tag_index) const
	{
		return NULL;
	}

	virtual real *get_added_depth_bias_offset(long tag_index) const
	{
		return NULL;
	}

	virtual real *get_added_depth_bias_slope_scale(long tag_index) const
	{
		return NULL;
	}

	virtual word *get_specular_type(long tag_index) const
	{
		return NULL;
	}

	virtual word *get_lightmap_type(long tag_index) const
	{
		return NULL;
	}

	virtual real *get_lightmap_specular_brightness(long tag_index) const
	{
		return NULL;
	}

	virtual real *get_lightmap_ambient_bias(long tag_index) const
	{
		return NULL;
	}

	virtual word *get_level_of_detail_bias(long tag_index) const
	{
		return NULL;
	}
};

/* ---------- prototypes/SHADER_TAG_INTERFACE.CPP */

c_shader_template_information *shader_tag_interface_get(unsigned long group_tag);

#endif // __SHADER_TAG_INTERFACE_H__
