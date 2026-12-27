/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "objects/damage_resistances.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\models\\damage_info_definitions.cpp"

/* ---------- prototypes */

static bool instantaneous_damage_response_compare(void const *a, void const *b, void const *compare_data);

/* ---------- code */

bool damage_info_postprocess(long model_index, bool for_editing)
{
	s_model_definition *model = model_definition_get(model_index);

	match_assert(THIS_FILE, 706, model);

	if (model->damage_info.count > 0)
	{
		s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model->damage_info, 0, s_model_damage_info);
		bool valid = true;

		damage_info->runtime_global_indirect_material_type = global_material_name_resolve(damage_info->global_indirect_material_name);

		valid = valid && damage_resistance_build_nodes(model, &damage_info->runtime_nodes);

		if (!valid)
		{
			error(_error_category_objects, _error_silent, "### ERROR model '%s' damage info is invalid, model will not be damageable", tag_get_name(model_index));
			tag_block_resize(&model->damage_info, 0);
		}

		if (!for_editing)
		{
			long damage_section_index;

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
					qsort_elements(tag_block_get_address(&damage_section->instantaneous_health_responses), damage_section->instantaneous_health_responses.count, sizeof(s_instantaneous_damage_response), instantaneous_damage_response_compare, NULL);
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

			long damage_constraint_count = damage_info->damage_constraint_infos.count;

			for (long damage_constraint_index = 0; damage_constraint_index < damage_constraint_count; damage_constraint_index++)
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
						s_physics_model_constraint_bodies *constraint_bodies = iterator.get();

						if (constraint_bodies->name == damage_constraint->physics_model_constraint_name)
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

static bool instantaneous_damage_response_compare(void const *a, void const *b, void const *compare_data)
{
	s_instantaneous_damage_response const *response_a = (s_instantaneous_damage_response const *)a;
	s_instantaneous_damage_response const *response_b = (s_instantaneous_damage_response const *)b;

	return response_a->damage_threshold < response_b->damage_threshold;
}
