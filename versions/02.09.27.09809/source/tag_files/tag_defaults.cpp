/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DEFAULT_BITMAP_NAME "rasterizer\\invalid"
#define DEFAULT_SCENERY_NAME "incompetent\\default_object"
#define DEFAULT_SHADER_NAME "shaders\\invalid"
#define DEFAULT_POINT_PHYSICS_NAME "globals\\global_missing_point_physics"
#define DEFAULT_DAMAGE_EFFECT_NAME "globals\\global_missing_damage_effect"

/* ---------- public code */

void handle_missing_bitmap(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	if (csstricmp(name, DEFAULT_BITMAP_NAME) == 0)
	{
		error(_error_category_tags, _error_silent, "invalid texture is missing");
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
		error(_error_category_tags, _error_silent, "invalid scenery object is missing");
	}
	else
	{
		*tag_index = tag_load(group_tag, DEFAULT_SCENERY_NAME, load_flags);
	}
}

void handle_missing_old_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	error(_error_category_tags, _error_silent, "Unknown shader group is missing");
	error(_error_category_tags, _error_silent, "what is going on? handle_missing_old_shader()");
}

void handle_missing_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	if (csstricmp(name, DEFAULT_SHADER_NAME) == 0)
	{
		error(_error_category_tags, _error_silent, "invalid shader tag is missing");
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
		error(_error_category_tags, _error_silent, "invalid point physics is missing");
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
		error(_error_category_tags, _error_silent, "invalid damage_effect is missing");
	}
	else
	{
		*tag_index = tag_load(group_tag, DEFAULT_DAMAGE_EFFECT_NAME, load_flags);
	}
}
