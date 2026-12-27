/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "effects/effect_definitions.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/damage_resistances.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

#include <string.h>

/* ---------- constants */

enum
{
	k_model_state_count = 5,
	MAXIMUM_RESPONSES_PER_DAMAGE_SECTION = 16,
	MAXIMUM_DAMAGE_SECTIONS_PER_MODEL = 16,
	MAXIMUM_DAMAGE_SEAT_INFOS_PER_MODEL = 16,
	MAXIMUM_DAMAGE_CONSTRAINT_INFOS_PER_MODEL = 16,
	MAXIMUM_NODE_NAMES_PER_DAMAGE_PART = 8
};

/* ---------- structures */

struct s_model_damage_info_v1
{
	unsigned long flags;
	string_id global_indirect_material_name;
	real maximum_body_vitality;
	real body_system_shock;
	real friendly_damage_resistance;
	tag_reference localized_damage_effect;
	real area_damage_effect_threshold;
	tag_reference area_damage_effect;
	real body_damaged_threshold;
	tag_reference body_damaged_effect;
	tag_reference body_depleted_effect;
	real body_destroyed_threshold;
	tag_reference body_destroyed_effect;
	real maximum_shield_vitality;
	string_id global_shield_material_name;
	real minimum_shield_stun_damage;
	real shield_stun_time;
	real shield_recharge_time;
	real shield_damaged_effect_threshold;
	tag_reference shield_damaged_effect;
	tag_reference shield_depleted_effect;
	tag_reference shield_recharging_effect;
	tag_block damage_sections;                    /* s_model_damage_section */
	tag_block runtime_nodes;                      /* s_damage_node */
	c_global_material_type runtime_global_shield_material_type;
	c_global_material_type runtime_global_indirect_material_type;
	real runtime_shield_recharge_velocity;
};

struct s_continuous_damage_response
{
	word damage_response_type;
	word effect_flags;
	unsigned long response_flags;
	long unused[3];
	tag_reference effect;
};

/* ---------- prototypes */

static bool damage_info_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static char *instantaneous_damage_response_format(long tag_index, tag_block *block, long response_index, char *buffer, unsigned int buffer_size);
static int instantaneous_damage_response_compare(void const *a, void const *b);
static short damage_part_name_match(char const *name);

/* ---------- globals */

/* the names of all materials, for the editor of the string ids */
class c_material_string_editor;
extern c_material_string_editor g_material_string_editor;

extern s_block_index_custom_search_definition model_material_damage_section_search;
extern tag_block_definition g_null_block;
extern tag_reference_definition global_damage_reference;
extern tag_reference_definition global_effect_reference;
extern char const *global_model_state_enum_strings[];
extern enum_definition global_model_state_enum;
extern tag_reference_definition global_shader_reference;

TAG_FLAGS(global_damage_info_flags, 9)
{
	"takes shield damage for children",
	"takes body damage for children",
	"always shields friendly damage",
	"passes area damage to children",
	"parent never takes body damage for us",
	"only damaged by explosives",
	"parent never takes shield damage for us",
	"cannot die from damage",
	"passes attached damage to riders"
};

TAG_FLAGS(global_damage_section_flags, k_number_of_damage_section_flags)
{
	"absorbs body damage",
	"takes full dmg when object dies",
	"cannot die with riders",
	"takes full dmg when obj dstryd",
	"restored on ressurection",
	"unused",
	"unused",
	"heatshottable",
	"ignores shields"
};

TAG_ENUM(instantaneous_damage_repsonse_response_type_enum, 3)
{
	"receives all damage",
	"receives area effect damage",
	"receives local damage"
};

TAG_ENUM(instantaneous_damage_repsonse_constraint_damage_type_enum, k_damage_response_constraint_damage_type_count)
{
	"none",
	"destroy one of group",
	"destroy entire group",
	"loosen one of group",
	"loosen entire group"
};

TAG_FLAGS(instantaneous_damage_repsonse_flags, k_damage_response_flag_count)
{
	"kills object",
	"inhibits melee attack",
	"inhibits weapon attack",
	"inhibits walking",
	"forces drop weapon",
	"kills weapon primary trigger",
	"kills weapon secondary trigger",
	"destroys object",
	"damages weapon primary trigger",
	"damages weapon secondary trigger",
	"light damage left turn",
	"major damage left turn",
	"light damage right turn",
	"major damage right turn",
	"light damage engine",
	"major damage engine",
	"kills object (no player solo)",
	"causes detonation",
	"destroy all group constraints",
	"kills variant objects",
	"force unattached effects",
	"fires under threshold",
	"triggers special death",
	"only on special death",
	"only NOT on special death"
};

static tag_field instantaneous_response_damage_effect_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field instantaneous_response_damage_effect_fields_v2[] =
{
	{ _field_tag_reference, "transition damage effect", &global_damage_reference },
	FIELD_TERMINATOR
};

static tag_field_set instantaneous_response_damage_effect_struct_block_field_sets[] =
{
	TAG_FIELD_SET(instantaneous_response_damage_effect_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(instantaneous_response_damage_effect_fields_v2, 0, NULL, sizeof(struct tag_reference))
};

static TAG_BLOCK_WITH_FIELD_SETS(instantaneous_response_damage_effect_struct_block, "instantaneous_response_damage_effect_struct", 1, instantaneous_response_damage_effect_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition instantaneous_response_damage_effect_struct = { "instantaneous_response_damage_effect_struct", 'ires', "", &instantaneous_response_damage_effect_struct_block };

static tag_field instantaneous_response_damage_effect_marker_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field instantaneous_response_damage_effect_marker_fields_v2[] =
{
	{ _field_string_id, "damage effect marker name" },
	FIELD_TERMINATOR
};

static tag_field_set instantaneous_response_damage_effect_marker_struct_block_field_sets[] =
{
	TAG_FIELD_SET(instantaneous_response_damage_effect_marker_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(instantaneous_response_damage_effect_marker_fields_v2, 0, NULL, sizeof(string_id))
};

static TAG_BLOCK_WITH_FIELD_SETS(instantaneous_response_damage_effect_marker_struct_block, "instantaneous_response_damage_effect_marker_struct", 1, instantaneous_response_damage_effect_marker_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition instantaneous_response_damage_effect_marker_struct = { "instantaneous_response_damage_effect_marker_struct", 'irem', "", &instantaneous_response_damage_effect_marker_struct_block };

TAG_BLOCK(instantaneous_damage_repsonse_block, MAXIMUM_RESPONSES_PER_DAMAGE_SECTION, sizeof(s_instantaneous_damage_response), NULL, instantaneous_damage_response_format, NULL)
{
	{ _field_enum, "response type", &instantaneous_damage_repsonse_response_type_enum },
	FIELD_EXPLANATION("Constraint damage type", 
		"* if you specify a constraint group name (see lower section of this block)\n"
		"  you can specify a constraint damage\n"
		"* loosening a constraint takes it out of the rigid state - activates it\n"
		"* destroying a constraint sets the attached body free"),
	{ _field_enum, "constraint damage type", &instantaneous_damage_repsonse_constraint_damage_type_enum },
	FIELD_EXPLANATION("Damage response flags", 
		"* kills object: when the response fires the object dies regardless of its current health\n"
		"* inhibits <x>: from halo 1 - disallows basic behaviors for a unit\n"
		"* forces drop weapon: from halo 1 - makes the unit drop its current weapon\n"
		"* kills weapon <x> trigger: destroys the <x> trigger on the unit's current weapon\n"
		"* destroys object: when the response fires the object is destroyed"),
	{ _field_long_flags, "flags", &instantaneous_damage_repsonse_flags },
	{ _field_real, "damage threshold#repsonse fires after crossing this threshold.  1=full health" },
	{ _field_tag_reference, "transition effect", &global_effect_reference },
	{ _field_struct, "damage effect", &instantaneous_response_damage_effect_struct },
	{ _field_string_id, "region" },
	{ _field_enum, "new state", &global_model_state_enum },
	{ _field_short_integer, "runtime region index*" },
	{ _field_string_id, "effect marker name" },
	{ _field_struct, "damage effect marker", &instantaneous_response_damage_effect_marker_struct },
	FIELD_EXPLANATION("Response delay", "If desired, you can specify a delay until the response fires.This delay is pre-empted if another timed response for the same section fires.The delay effect plays while the timer is counting down"),
	{ _field_real, "response delay#in seconds" },
	{ _field_tag_reference, "delay effect", &global_effect_reference },
	{ _field_string_id, "delay effect marker name" },
	FIELD_EXPLANATION("Constraint destruction", 
		"- a response can destroy a single constraint by naming it explicitly.\n"
		"- alternatively it can randomly destroy a single constraint from a specified group if the \"destroy one group constraint\" flag is set\n"
		"- also it can destroy all constraints in a specified group if the \"destroy all group constraints\" flag is set\n"),
	{ _field_string_id, "constraint/group name" },
	FIELD_EXPLANATION("seat ejaculation", ""),
	{ _field_string_id, "ejecting seat label" },
	FIELD_EXPLANATION("skip fraction", "0.0 always fires, 1.0 never fires"),
	{ _field_real_fraction, "skip fraction" },
	FIELD_EXPLANATION("destroyed child object marker name", "when this response fires, any children objects created at the supplied marker name will be destroyed"),
	{ _field_string_id, "destroyed child object marker name" },
	FIELD_EXPLANATION("total damage threshold", "scale on total damage section vitality"),
	{ _field_real_fraction, "total damage threshold" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_damage_section_block, MAXIMUM_DAMAGE_SECTIONS_PER_MODEL, sizeof(s_model_damage_section), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	FIELD_EXPLANATION("damage section flags", 
		"* absorbs body damage: damage to this section does not count against body vitality\n"
		"* headshottable: takes extra headshot damage when shot\n"
		"* ignores shields: damage to this section bypasses shields"),
	{ _field_long_flags, "flags", &global_damage_section_flags },
	{ _field_real_fraction, "vitality percentage:[0.1]#percentage of total object vitality" },
	{ _field_block, "instant responses", &instantaneous_damage_repsonse_block },
	{ _field_block, "", &g_null_block },
	{ _field_block, "", &g_null_block },
	{ _field_real, "stun time:seconds" },
	{ _field_real, "recharge time:seconds" },
	FIELD_PAD(4),
	{ _field_string_id, "resurrection restored region name" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(global_damage_nodes_block, MAXIMUM_NODES_PER_MODEL, sizeof(s_damage_node), NULL, NULL, NULL)
{
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(damage_seat_info_block, MAXIMUM_DAMAGE_SEAT_INFOS_PER_MODEL, sizeof(s_damage_seat_info), NULL, NULL, NULL)
{
	{ _field_string_id, "seat label^" },
	{ _field_real_fraction, "direct damage scale#0==no damage, 1==full damage" },
	{ _field_real, "damage transfer fall-off radius" },
	{ _field_real, "maximum transfer damage scale" },
	{ _field_real, "minimum transfer damage scale" },
	FIELD_TERMINATOR
};

TAG_BLOCK(damage_constraint_info_block, MAXIMUM_DAMAGE_CONSTRAINT_INFOS_PER_MODEL, sizeof(s_damage_constraint_info), NULL, NULL, NULL)
{
	{ _field_string_id, "physics model constraint name" },
	{ _field_string_id, "damage constraint name" },
	{ _field_string_id, "damage constraint group name" },
	{ _field_real, "group probability scale" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field global_damage_info_block_fields_v1[] =
{
	{ _field_long_flags, "flags", &global_damage_info_flags },
	{ _field_string_id, "global indirect material name#absorbes AOE or child damage" },
	{ _field_real, "maximum vitality" },
	{ _field_real, "body system shock#anything that kills us (body depleted) doing more than this amount of damage also destroys us" },
	{ _field_real_fraction, "friendly damage resistance:[0,1]#the fraction of damage caused by friendly units ignored by this object (zero means full damage)" },
	{ _field_tag_reference, "localized damage effect", &global_effect_reference },
	{ _field_real, "area damage effect threshold:[0,1]" },
	{ _field_tag_reference, "area damage effect", &global_effect_reference },
	{ _field_real, "body damaged threshold#when passing this vitality the 'body damaged' effect, below, is created" },
	{ _field_tag_reference, "body damaged effect", &global_effect_reference },
	{ _field_tag_reference, "body depleted effect", &global_effect_reference },
	{ _field_real, "body destroyed threshold#when passing this vitality (usually negative) the object is deleted" },
	{ _field_tag_reference, "body destroyed effect", &global_effect_reference },
	{ _field_real, "maximum shield vitality#the default initial and maximum shield vitality of this object" },
	{ _field_string_id, "global shield material name", &g_material_string_editor, 'sted' },
	{ _field_real, "minimum stun damage#the minimum damage required to stun this object's shields" },
	{ _field_real, "stun time:seconds#the length of time the shields stay stunned (do not recharge) after taking damage" },
	{ _field_real, "recharge time:seconds#the length of time it would take for the shields to fully recharge after being completely depleted" },
	{ _field_real, "shield damaged threshold" },
	{ _field_tag_reference, "shield damaged effect", &global_effect_reference },
	{ _field_tag_reference, "shield depleted effect", &global_effect_reference },
	{ _field_tag_reference, "shield recharging effect", &global_effect_reference },
	{ _field_block, "damage sections", &global_damage_section_block },
	{ _field_block, "nodes*", &global_damage_nodes_block },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field global_damage_info_block_fields_v2[] =
{
	{ _field_long_flags, "flags", &global_damage_info_flags },
	{ _field_string_id, "global indirect material name#absorbes AOE or child damage" },
	{ _field_short_block_index_custom_search, "indirect damage section#absorbes AOE or child damage", &model_material_damage_section_search },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_char_enum, "collision damage reporting type", &damage_reporting_type_enum },
	{ _field_char_enum, "response damage reporting type", &damage_reporting_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(20),
	FIELD_EXPLANATION("body", ""),
	{ _field_real, "maximum vitality" },
	{ _field_real, "minimum stun damage#the minimum damage required to stun this object's health" },
	{ _field_real, "stun time:seconds#the length of time the health stay stunned (do not recharge) after taking damage" },
	{ _field_real, "recharge time:seconds#the length of time it would take for the shields to fully recharge after being completely depleted" },
	{ _field_real_fraction, "recharge fraction#0 defaults to 1 - to what maximum level the body health will be allowed to recharge" },
	FIELD_PAD(64),
	FIELD_EXPLANATION("shield", ""),
	{ _field_tag_reference, "shield damaged first person shader", &global_shader_reference },
	{ _field_tag_reference, "shield damaged shader", &global_shader_reference },
	{ _field_real, "maximum shield vitality#the default initial and maximum shield vitality of this object" },
	{ _field_string_id, "global shield material name", &g_material_string_editor, 'sted' },
	{ _field_real, "minimum stun damage#the minimum damage required to stun this object's shields" },
	{ _field_real, "stun time:seconds#the length of time the shields stay stunned (do not recharge) after taking damage" },
	{ _field_real, "recharge time:seconds#the length of time it would take for the shields to fully recharge after being completely depleted" },
	{ _field_real, "shield damaged threshold" },
	{ _field_tag_reference, "shield damaged effect", &global_effect_reference },
	{ _field_tag_reference, "shield depleted effect", &global_effect_reference },
	{ _field_tag_reference, "shield recharging effect", &global_effect_reference },
	{ _field_block, "damage sections", &global_damage_section_block },
	{ _field_block, "nodes*", &global_damage_nodes_block },
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_PAD(4),
	{ _field_block, "damage seats", &damage_seat_info_block },
	{ _field_block, "damage constraints", &damage_constraint_info_block },
	FIELD_EXPLANATION("overshield", ""),
	{ _field_tag_reference, "overshield first person shader", &global_shader_reference },
	{ _field_tag_reference, "overshield shader", &global_shader_reference },
	FIELD_TERMINATOR
};

static tag_field_set global_damage_info_block_field_sets[] =
{
	TAG_FIELD_SET(global_damage_info_block_fields_v1, 0, damage_info_convert_v1, sizeof(s_model_damage_info_v1)),
	TAG_FIELD_SET(global_damage_info_block_fields_v2, 0, NULL, sizeof(s_model_damage_info))
};

TAG_BLOCK_WITH_FIELD_SETS(global_damage_info_block, "global_damage_info_block", 1, global_damage_info_block_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(continuous_damage_repsonse_effect_flags, 3)
{
	"effect stops upon object death",
	"effect stops upon section death",
	"effect stops upon section transition"
};

TAG_BLOCK(continuous_damage_repsonse_block, MAXIMUM_RESPONSES_PER_DAMAGE_SECTION, sizeof(s_continuous_damage_response), NULL, NULL, NULL)
{
	{ _field_enum, "response type^", &instantaneous_damage_repsonse_response_type_enum },
	{ _field_word_flags, "effect flags", &continuous_damage_repsonse_effect_flags },
	{ _field_long_flags, "response flags", &instantaneous_damage_repsonse_flags },
	FIELD_PAD(12),
	{ _field_tag_reference, "effect", &global_effect_reference },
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

/* ---------- code */

static bool damage_info_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_model_damage_info_v1 *old_damage_info = (s_model_damage_info_v1 *)old_elements;
	s_model_damage_info *new_damage_info = (s_model_damage_info *)new_elements;

	new_damage_info->flags = old_damage_info->flags;
	new_damage_info->global_indirect_material_name = old_damage_info->global_indirect_material_name;
	new_damage_info->maximum_body_vitality = old_damage_info->maximum_body_vitality;
	new_damage_info->maximum_shield_vitality = old_damage_info->maximum_shield_vitality;
	new_damage_info->global_shield_material_name = old_damage_info->global_shield_material_name;
	new_damage_info->minimum_shield_stun_damage = old_damage_info->minimum_shield_stun_damage;
	new_damage_info->shield_stun_time = old_damage_info->shield_stun_time;
	new_damage_info->shield_recharge_time = old_damage_info->shield_recharge_time;
	new_damage_info->shield_damaged_effect_threshold = old_damage_info->shield_damaged_effect_threshold;
	new_damage_info->shield_damaged_effect = old_damage_info->shield_damaged_effect;
	new_damage_info->shield_depleted_effect = old_damage_info->shield_depleted_effect;
	new_damage_info->shield_recharging_effect = old_damage_info->shield_recharging_effect;
	new_damage_info->runtime_global_shield_material_type = old_damage_info->runtime_global_shield_material_type;
	new_damage_info->runtime_global_indirect_material_type = old_damage_info->runtime_global_indirect_material_type;
	new_damage_info->runtime_shield_recharge_velocity = old_damage_info->runtime_shield_recharge_velocity;
	tag_block_move(&new_damage_info->damage_sections, &old_damage_info->damage_sections);
	tag_block_move(&new_damage_info->runtime_nodes, &old_damage_info->runtime_nodes);

	return true;
}

static char *instantaneous_damage_response_format(long tag_index, tag_block *block, long response_index, char *buffer, unsigned int buffer_size)
{
	s_instantaneous_damage_response *response = &((s_instantaneous_damage_response *)block->address)[response_index];

	csnzprintf(buffer, buffer_size, "%.3f : %s", response->damage_threshold, global_model_state_enum_strings[response->transition_region_swap.new_state]);

	return buffer;
}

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
			s_damage_node *node = TAG_BLOCK_GET_ELEMENT(nodes, node_index, s_damage_node);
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

static int instantaneous_damage_response_compare(void const *a, void const *b)
{
	return ((s_instantaneous_damage_response const *)a)->damage_threshold < ((s_instantaneous_damage_response const *)b)->damage_threshold;
}

bool damage_info_postprocess(long model_index, bool for_editing)
{
	s_model_definition *model = model_definition_get(model_index);

	if (model->damage_info.count > 0)
	{
		s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model->damage_info, 0, s_model_damage_info);

		damage_info->runtime_global_indirect_material_type = global_material_name_resolve(damage_info->global_indirect_material_name);

		if (!damage_resistance_build_nodes(model, &damage_info->runtime_nodes))
		{
			error(_error_category_objects, _error_silent, "### ERROR model '%s' damage info is invalid, model will not be damageable", tag_get_name(model_index));
			tag_block_resize(&model->damage_info, 0);
		}

		if (!for_editing)
		{
			long damage_section_index;
			long damage_constraint_index;
			long damage_constraint_count;

			if (damage_info->body_recharge_fraction == 0.0f)
			{
				damage_info->body_recharge_fraction = 1.0f;
			}

			if (damage_info->shield_recharge_time > _real_epsilon)
			{
				damage_info->runtime_shield_recharge_velocity = 1.0f / damage_info->shield_recharge_time;
			}
			else
			{
				damage_info->runtime_shield_recharge_velocity = 1000.0f;
			}
			if (damage_info->body_recharge_time > _real_epsilon)
			{
				damage_info->runtime_body_recharge_velocity = 1.0f / damage_info->body_recharge_time;
			}
			else
			{
				damage_info->runtime_body_recharge_velocity = 0.0f;
			}
			damage_info->runtime_global_shield_material_type = global_material_name_resolve(damage_info->global_shield_material_name);

			for (damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
			{
				s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
				long response_index;

				for (response_index = 0; response_index < damage_section->instantaneous_health_responses.count; response_index++)
				{
					s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);

					response->transition_region_swap.runtime_region_index = (short)model_find_region_by_name(model_index, response->transition_region_swap.region_name);
				}

				damage_section->runtime_resurrection_restored_region_index = (short)model_find_region_by_name(model_index, damage_section->resurrection_restored_region_name);
			}

			for (damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
			{
				s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

				if (damage_section->instantaneous_health_responses.count > 0)
				{
					qsort_elements(damage_section->instantaneous_health_responses.address, damage_section->instantaneous_health_responses.count, sizeof(s_instantaneous_damage_response), (sort_elements_compare_function)instantaneous_damage_response_compare, NULL);
				}

				if (damage_section->recharge_time > _real_epsilon)
				{
					damage_section->runtime_recharge_velocity = 1.0f / damage_section->recharge_time;
				}
				else
				{
					damage_section->runtime_recharge_velocity = 0.0f;
				}
			}

			damage_constraint_count = damage_info->damage_constraint_infos.count;

			for (damage_constraint_index = 0; damage_constraint_index < damage_constraint_count; damage_constraint_index++)
			{
				s_damage_constraint_info *damage_constraint = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, damage_constraint_index, s_damage_constraint_info);
				bool found = false;

				if (damage_constraint->group_probability_scale == 0.0f)
				{
					damage_constraint->group_probability_scale = 1.0f;
				}

				damage_constraint->runtime_constraint_index = NONE;
				damage_constraint->runtime_constraint_type = NONE;

				if (model->physics_model.index != NONE)
				{
					for (c_physics_model_constraint_bodies_iterator iterator(model->physics_model.index); iterator.get(); iterator.next())
					{
						if (iterator.get()->name == damage_constraint->physics_model_constraint_name)
						{
							damage_constraint->runtime_constraint_index = (short)iterator.get_constraint_type_index();
							damage_constraint->runtime_constraint_type = iterator.get_constraint_type();
							found = true;
							break;
						}
					}
				}

				if (!found && damage_constraint->physics_model_constraint_name != _string_id_empty_string && damage_constraint->physics_model_constraint_name != NONE)
				{
					error(_error_silent, "damage info postprocess: couldn't find a physics model constraint with name: %s", string_id_get_string_const(damage_constraint->physics_model_constraint_name));
				}
			}
		}
	}

	return true;
}
