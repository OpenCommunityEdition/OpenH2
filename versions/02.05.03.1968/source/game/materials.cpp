/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\materials.cpp"

/* ---------- public code */

s_global_material_index global_material_name_resolve(string_id name)
{
	s_game_globals *game_globals = scenario_get_game_globals();

	return global_material_name_resolve_internal(game_globals, name);
}

s_global_material_index global_material_name_resolve_internal(s_game_globals *game_globals, string_id name)
{
	s_global_material_index result = { NONE };
	long index;

	for (index = 0; index < game_globals->materials.count; index++)
	{
		s_global_material_definition *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, index, s_global_material_definition);

		if (name == material->material_name)
		{
			result.index = index;
		}
	}

	return result;
}

s_global_material_definition *global_name_get_material(string_id name)
{
	s_global_material_index index = global_material_name_resolve(name);
	s_global_material_definition *result = global_get_material(index);

	return result;
}

s_global_material_definition *global_get_material(s_global_material_index index)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_global_material_definition *result = NULL;

	if (index.index != NONE)
	{
		match_vassert(THIS_FILE, 62, game_globals->materials.count > 0, "you need to get the globals tag (tags/globals/globals.globals)");

		if (index.index >= 0 && index.index < game_globals->materials.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, index.index, s_global_material_definition);
		}
	}

	return result;
}

s_global_material_index global_old_material_get_material_index(short old_material_type)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_global_material_index result = k_global_material_index_none;

	match_assert(THIS_FILE, 78, old_material_type==NONE || (old_material_type>=0 && old_material_type<NUMBER_OF_MATERIAL_TYPES));

	if (old_material_type >= 0 && old_material_type < game_globals->old_materials.count)
	{
		material_definition *old_material = TAG_BLOCK_GET_ELEMENT(&game_globals->old_materials, old_material_type, material_definition);

		result = global_material_name_resolve(old_material->material_name);

		if (!global_get_material(result))
		{
			error(_error_silent, "old material -> new material list: failed to find material %s", string_id_get_string_const(old_material->material_name));
		}
	}

	if (!global_get_material(result))
	{
		result.index = 0;
	}

	return result;
}

s_global_material_definition *global_old_material_get_material(short old_material_type)
{
	s_global_material_index index = global_old_material_get_material_index(old_material_type);
	s_global_material_definition *result = global_get_material(index);

	return result;
}

short global_material_index_get_old_material_type(s_global_material_index index)
{
	short result = NONE;

	if (index.index != NONE)
	{
		s_global_material_definition *material = global_get_material(index);

		result = material->old_material_type;
	}

	return result;
}
