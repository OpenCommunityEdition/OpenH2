/* ---------- headers */

#include "architect/h2alang/h2alang.h"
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
	char const *default_name;

	*tag_index = NONE;
	default_name = DEFAULT_BITMAP_NAME;

	if (csstricmp(name, default_name) == 0)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x1036).c_str()); // "invalid texture is missing"
	}
	else
	{
		*tag_index = tag_load(group_tag, default_name, load_flags);
	}
}

void handle_missing_scenery(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	char const *default_name;

	*tag_index = NONE;
	default_name = DEFAULT_SCENERY_NAME;

	if (csstricmp(name, default_name) == 0)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x1037).c_str()); // "invalid scenery object is missing"
	}
	else
	{
		*tag_index = tag_load(group_tag, default_name, load_flags);
	}
}

void handle_missing_old_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	*tag_index = NONE;

	switch (group_tag)
	{
		default:
			error(_error_category_tags, _error_silent, c_string_resource(0x1038).c_str()); // "Unknown shader group is missing"
			break;
	}

	error(_error_category_tags, _error_silent, c_string_resource(0x103a).c_str()); // "what is going on? handle_missing_old_shader()"
}

void handle_missing_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	char const *default_name;

	*tag_index = NONE;
	default_name = DEFAULT_SHADER_NAME;

	if (csstricmp(name, default_name) == 0)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x103b).c_str()); // "invalid shader tag is missing"
	}
	else
	{
		*tag_index = tag_load(group_tag, default_name, load_flags);
	}
}

void handle_missing_point_physics(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	char const *default_name;

	*tag_index = NONE;
	default_name = DEFAULT_POINT_PHYSICS_NAME;

	if (csstricmp(name, default_name) == 0)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x103c).c_str()); // "invalid point physics is missing"
	}
	else
	{
		*tag_index = tag_load(group_tag, default_name, load_flags);
	}
}

void handle_missing_damage_effect(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index)
{
	char const *default_name;

	*tag_index = NONE;
	default_name = DEFAULT_DAMAGE_EFFECT_NAME;

	if (csstricmp(name, default_name) == 0)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x103d).c_str()); // "invalid damage_effect is missing"
	}
	else
	{
		*tag_index = tag_load(group_tag, default_name, load_flags);
	}
}
