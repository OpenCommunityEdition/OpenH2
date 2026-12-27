/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tag_defaults.cpp"

#define DEFAULT_BITMAP_NAME "rasterizer\\invalid"
#define DEFAULT_SCENERY_NAME "scenarios\\objects\\test\\default_object\\default_object"
#define DEFAULT_SHADER_NAME "shaders\\invalid"
#define DEFAULT_POINT_PHYSICS_NAME "scenarios\\test\\defaults\\invalid"
#define DEFAULT_DAMAGE_EFFECT_NAME "globals\\global_missing_damage_effect"

/* ---------- public code */

void handle_missing_bitmap(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	if (csstricmp(name, DEFAULT_BITMAP_NAME) == 0)
	{
		match_vwarn(THIS_FILE, 113, false, "invalid texture is missing");
	}
	else
	{
		*tag_index = tag_load(group_tag, DEFAULT_BITMAP_NAME, load_flags);
	}
}

void handle_missing_scenery(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	if (csstricmp(name, DEFAULT_SCENERY_NAME) == 0)
	{
		match_vwarn(THIS_FILE, 132, false, "invalid scenery object is missing");
	}
	else
	{
		*tag_index = tag_load(group_tag, DEFAULT_SCENERY_NAME, load_flags);
	}
}

void handle_missing_old_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	char const *default_name = NULL;

	*tag_index = NONE;

	switch (group_tag)
	{
	case 'senv':
		default_name = "scenarios\\shaders\\defaults\\default_environment";
		break;
	case 'soso':
		default_name = "scenarios\\shaders\\defaults\\default_model";
		break;
	case 'schi':
		default_name = "scenarios\\shaders\\defaults\\default_chicago";
		break;
	case 'sotr':
		default_name = "scenarios\\shaders\\defaults\\default_generic";
		break;
	case 'ssha':
		default_name = "scenarios\\shaders\\defaults\\default_stencilshadow";
		break;
	default:
		match_vwarn(THIS_FILE, 174, false, "Unknown shader group is missing");
		break;
	}

	if (default_name)
	{
		if (csstricmp(name, default_name) == 0)
		{
			match_vwarn(THIS_FILE, 181, false, csprintf(temporary, "invalid old-shader tag '%s' is missing", name));
		}
		else
		{
			*tag_index = tag_load(group_tag, default_name, load_flags);
		}
	}
}

void handle_missing_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	if (csstricmp(name, DEFAULT_SHADER_NAME) == 0)
	{
		match_vwarn(THIS_FILE, 198, false, "invalid shader tag is missing");
	}
	else
	{
		*tag_index = tag_load(group_tag, DEFAULT_SHADER_NAME, load_flags);
	}
}

void handle_missing_point_physics(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	if (csstricmp(name, DEFAULT_POINT_PHYSICS_NAME) == 0)
	{
		match_vwarn(THIS_FILE, 217, false, "invalid scenery object is missing");
	}
	else
	{
		*tag_index = tag_load(group_tag, DEFAULT_POINT_PHYSICS_NAME, load_flags);
	}
}

void handle_missing_damage_effect(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	if (csstricmp(name, DEFAULT_DAMAGE_EFFECT_NAME) == 0)
	{
		match_vwarn(THIS_FILE, 240, false, "invalid damage_effect is missing");
	}
	else
	{
		*tag_index = tag_load(group_tag, DEFAULT_DAMAGE_EFFECT_NAME, load_flags);
	}
}
