/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "items/projectile_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- globals */

s_projectile_material_response_definition default_projectile_material_response =
{
	0,
	_projectile_response_detonate,
	{ EFFECT_DEFINITION_TAG, NONE },
	_string_id_empty_string,
	k_global_material_type_default,
	0,
	_projectile_response_detonate,
	0,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	{ EFFECT_DEFINITION_TAG, NONE },
	_projectile_material_response_scale_effects_by_damage,
	0,
	0.0f,
	0.0f,
	{ EFFECT_DEFINITION_TAG, NONE },
	0.0f,
	0.0f,
	0.0f,
	0.0f
};
