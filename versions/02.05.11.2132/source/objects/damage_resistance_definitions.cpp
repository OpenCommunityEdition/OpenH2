/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "math/periodic_functions.h"
#include "models/model_definitions.h"
#include "objects/damage.h"
#include "objects/damage_resistances.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\damage_resistance_definitions.cpp"

enum
{
	MAXIMUM_NODE_NAMES_PER_DAMAGE_PART = 8
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool damage_resistance_postprocess(long tag_index, void *element, bool for_runtime);
static short damage_part_name_match(char const *name);
#endif

/* ---------- globals */

string_id damage_part_string_id_list[NUMBER_OF_DAMAGE_PARTS] =
{
	_string_id_gut,
	_string_id_chest,
	_string_id_head,
	_string_id_invalid,											/* _damage_part_left_shoulder */
	_string_id_l_arm,
	_string_id_l_leg,
	_string_id_l_foot,
	_string_id_invalid,											/* _damage_part_right_shoulder */
	_string_id_r_arm,
	_string_id_r_leg,
	_string_id_r_foot
};

#ifdef TAG_BUILD

GLOBAL_TAG_FLAGS(global_damage_resistance_flags_definition, NUMBER_OF_DAMAGE_RESISTANCE_FLAGS)
{
	"takes shield damage for children",
	"takes body damage for children",
	"always shields friendly damage",
	"passes area damage to children",
	"parent never takes body damage for us",
	"only damaged by explosives",
	"only damaged while occupied"
};

TAG_FLAGS(damage_material_old_flags, NUMBER_OF_DAMAGE_MATERIAL_FLAGS)
{
	"head"
};

GLOBAL_TAG_BLOCK(global_damage_materials_old_block, MAXIMUM_MATERIALS_PER_MODEL, sizeof(damage_material), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &damage_material_old_flags },
	FIELD_PAD(4),
	{ _field_real_fraction, "shield leak percentage#the percent [0,1] damage the shield always leaks through to the body" },
	{ _field_real, "shield damage multiplier" },
	FIELD_PAD(12),
	{ _field_real, "body damage multiplier#multiplier to body damage against this material (1.0 is normal)" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_damage_nodes_block, MAXIMUM_NODES_PER_MODEL, sizeof(damage_node), NULL, NULL, NULL)
{
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_FLAGS(damage_region_flags, NUMBER_OF_DAMAGE_REGION_FLAGS)
{
	"lives until object dies",
	"forces object to die",
	"dies when object dies",
	"dies when object is damaged",
	"disappears when shield is off",
	"inhibits melee attack",
	"inhibits weapon attack",
	"inhibits walking",
	"forces drop weapon",
	"causes head-maimed scream"
};

TAG_BLOCK(damage_permutations_block, MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(damage_permutation), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_damage_regions_block, MAXIMUM_REGIONS_PER_MODEL, sizeof(damage_region), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^" },
	{ _field_long_flags, "flags", &damage_region_flags },
	FIELD_PAD(4),
	{ _field_real, "damage threshold#if this region takes this amount of damage, it will be destroyed" },
	FIELD_PAD(12),
	{ _field_tag_reference, "destroyed effect", &global_effect_reference },
	{ _field_block, "permutations", &damage_permutations_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_damage_modifiers_block, 0, sizeof(damage_modifier), NULL, NULL, NULL)
{
	FIELD_PAD(52),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_damage_resistance_block, "damage resistance", 1, sizeof(damage_resistance), damage_resistance_postprocess, NULL, NULL)
{
	{ _field_long_flags, "flags", &global_damage_resistance_flags_definition },
	{ _field_short_block_index, "indirect damage material#the material we use when shielding child objects or getting hit by area of effect damage", &global_damage_materials_old_block },
	FIELD_PAD(2),
	FIELD_EXPLANATION("body", ""),
	{ _field_real, "maximum body vitality#the default initial and maximum body vitality of this object" },
	{ _field_real, "body system shock#anything that kills us (body depleted) doing more than this amount of damage also destroys us" },
	FIELD_PAD(24),
	FIELD_PAD(28),
	{ _field_real_fraction, "friendly damage resistance:[0,1]#the fraction of damage caused by friendly units ignored by this object (zero means full damage)" },
	FIELD_PAD(8),
	FIELD_PAD(32),
	{ _field_tag_reference, "localized damage effect", &global_effect_reference },
	{ _field_real, "area damage effect threshold:[0,1]" },
	{ _field_tag_reference, "area damage effect", &global_effect_reference },
	{ _field_real, "body damaged threshold#when passing this vitality the 'body damaged' effect, below, is created" },
	{ _field_tag_reference, "body damaged effect", &global_effect_reference },
	{ _field_tag_reference, "body depleted effect", &global_effect_reference },
	{ _field_real, "body destroyed threshold#when passing this vitality (usually negative) the object is deleted" },
	{ _field_tag_reference, "body destroyed effect", &global_effect_reference },
	FIELD_EXPLANATION("shield", ""),
	{ _field_real, "maximum shield vitality#the default initial and maximum shield vitality of this object" },
	FIELD_PAD(2),
	{ _field_enum, "old shield material type#the material type used when projectiles impact the shield (instead of the body)", &global_material_type_enum },
	{ _field_string_id, "shield global material type" },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_enum, "shield failure function#how fast the shield begins to leak", &global_transition_functions_enum },
	FIELD_PAD(2),
	{ _field_real_fraction, "shield failure threshold#when the shield begins to leak (0.5 would cause the shield to begin to fail after taking half damage)" },
	{ _field_real_fraction, "failing shield leak fraction#the maximum percent [0,1] damage a failing shield will leak to the body" },
	FIELD_PAD(16),
	{ _field_real, "minimum stun damage#the minimum damage required to stun this object's shields" },
	{ _field_real, "stun time:seconds#the length of time the shields stay stunned (do not recharge) after taking damage" },
	{ _field_real, "recharge time:seconds#the length of time it would take for the shields to fully recharge after being completely depleted" },
	FIELD_PAD(16),
	FIELD_PAD(96),
	{ _field_real, "shield damaged threshold" },
	{ _field_tag_reference, "shield damaged effect", &global_effect_reference },
	{ _field_tag_reference, "shield depleted effect", &global_effect_reference },
	{ _field_tag_reference, "shield recharging effect", &global_effect_reference },
	FIELD_PAD(8),
	FIELD_PAD(4),
	FIELD_PAD(100),
	{ _field_block, "nodes*", &global_damage_nodes_block },
	{ _field_block, "materials", &global_damage_materials_old_block },
	{ _field_block, "regions", &global_damage_regions_block },
	{ _field_block, "modifiers", &global_damage_modifiers_block },
	FIELD_TERMINATOR
};

/* The names of the nodes that belong to a part of the body. */
static char const *damage_part_node_names[NUMBER_OF_DAMAGE_PARTS][MAXIMUM_NODE_NAMES_PER_DAMAGE_PART] =
{
	{ "spine", "pelvis" },
	{ "spine1" },
	{ "head", "neck" },
	{ "l clavicle", "l upperarm" },
	{ "l forearm", "l hand" },
	{ "l thigh" },
	{ "l thigh", "l horselink", "l calf", "l foot" },
	{ "r clavicle", "r upperarm" },
	{ "r forearm", "r hand" },
	{ "r thigh" },
	{ "r thigh", "r horselink", "r calf", "r foot", "tail" }
};

#endif

/* ---------- code */

#ifdef TAG_BUILD

static short damage_part_name_match(char const *name)
{
	short damage_part;

	for (damage_part = NUMBER_OF_DAMAGE_PARTS - 1; damage_part >= 0; damage_part--)
	{
		short name_index;

		for (name_index = 0; name_index < MAXIMUM_NODE_NAMES_PER_DAMAGE_PART; name_index++)
		{
			char const *node_name = damage_part_node_names[damage_part][name_index];

			if (node_name != NULL && strstr(name, node_name) != NULL)
			{
				return damage_part;
			}
		}
	}

	return NONE;
}

bool damage_resistance_build_nodes(s_model_definition const *model, tag_block *nodes)
{
	bool success = false;

	if (tag_block_resize(nodes, model->runtime_nodes.count))
	{
		short node_index;

		for (node_index = 0; node_index < nodes->count; node_index++)
		{
			damage_node *node = TAG_BLOCK_GET_ELEMENT(nodes, node_index, damage_node);
			short parent_node_index = node_index;
			short damage_part;

			/* a node without a name of its own belongs to the part of its parent */
			do
			{
				s_model_node *model_node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, parent_node_index, s_model_node);

				damage_part = damage_part_name_match(string_id_get_string_const(model_node->name));
				if (damage_part != NONE)
				{
					break;
				}

				parent_node_index = model_node->parent_node_index;
			}
			while (parent_node_index != NONE);

			node->damage_part = damage_part;
		}

		success = true;
	}
	else
	{
		error(_error_silent, "### ERROR damage_resistance_build_nodes: can't resize nodes block");
	}

	return success;
}

static bool damage_resistance_postprocess(long tag_index, void *element, bool for_runtime)
{
	damage_resistance *damage_resistance = (struct damage_resistance *)element;

	if (!for_runtime)
	{
		real shield_recharge_ticks = damage_resistance->shield_recharge_time * TICKS_PER_SECOND;

		damage_resistance->runtime_shield_recharge_velocity = shield_recharge_ticks != 0.0f ? 1.0f / shield_recharge_ticks : 1.0f;
		damage_resistance->runtime_shield_global_material_index = global_material_name_resolve(damage_resistance->shield_global_material_type);
		if (global_get_material(damage_resistance->runtime_shield_global_material_index) == NULL)
		{
			damage_resistance->runtime_shield_global_material_index = global_old_material_get_material_index(damage_resistance->old_shield_material_type);
			match_assert(THIS_FILE, 348, global_get_material(damage_resistance->runtime_shield_global_material_index) != NULL);
		}
	}

	return true;
}

#endif
