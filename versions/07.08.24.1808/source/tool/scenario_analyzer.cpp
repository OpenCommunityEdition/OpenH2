/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "tool/scenario_analyze.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "effects/effect_definitions.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/materials.h"
#include "guerilla/tag_utilities.h"
#include "main/console.h"
#include "main/main_game.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/sounds/import_sound_commands.h"
#include "toolbox/tag_helpers.h"

#include <set>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE ".\\scenario_analyzer.cpp"

enum
{
	_scenario_inspection_count_tags = 0,
	_scenario_inspection_dump_tags,
	_scenario_inspection_find_material_references,
	_scenario_inspection_count_edges,
	_scenario_inspection_check_effects,
	k_scenario_inspection_count
};

enum
{
	k_maximum_counted_materials = 256
};

/* ---------- classes */

/* The effects an object can start, with the render models that may have the markers for them. */
class c_object_effect_checker
{
public:
	c_object_effect_checker(long object_definition_index);

	void find_effects(void);
	void check_effects(void);

private:
	void add_object(long object_definition_index);

	long m_object_definition_index;
	std::set<long> m_objects;
	std::set<long> m_effects;
	std::set<long> m_render_models;
};

/* ---------- prototypes */

static void scenario_count_tags(void);
static void scenario_dump_tags(void);
static void scenario_find_material_references(void);
static void scenario_count_edges(void);
static void scenario_check_effects(void);

/* ---------- globals */

static char const *scenario_inspection_names[k_scenario_inspection_count] =
{
	"count tags",
	"dump tags",
	"find material references",
	"count edges",
	"check effects"
};

/* ---------- code */

void scenario_analyze(wchar_t **arguments)
{
	game_options options;
	wchar_t const *scenario_name = arguments[0];
	wchar_t const *inspection_string = arguments[1];
	char inspection_string_char[MAX_PATH];

	if (!WideCharToMultiByte(CP_UTF8, 0, inspection_string, -1, inspection_string_char, sizeof(inspection_string_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 60, false);
	}

	long inspection = string_list_find(inspection_string_char, k_scenario_inspection_count, scenario_inspection_names);

	if (inspection != NONE)
	{
		game_options_new(&options);
		options.game_mode = _game_mode_editor;
		csstrnzcpy(options.scenario_path, scenario_name, NUMBEROF(options.scenario_path));
		tag_set_progress_callback(NULL);

		if (main_game_load_map(&options))
		{
			game_initialize_for_new_map(&options);
			game_create_objects();

			for (long structure_bsp_index = 0; structure_bsp_index < global_scenario_get()->structure_bsp_references.count; structure_bsp_index++)
			{
				scenario_prepare_structure_bsp((short)structure_bsp_index);
			}

			switch (inspection)
			{
				case _scenario_inspection_count_tags:
					scenario_count_tags();
					break;

				case _scenario_inspection_dump_tags:
					scenario_dump_tags();
					break;

				case _scenario_inspection_find_material_references:
					scenario_find_material_references();
					break;

				case _scenario_inspection_count_edges:
					scenario_count_edges();
					break;

				case _scenario_inspection_check_effects:
					scenario_check_effects();
					break;
			}

			if (global_scenario_get()->structure_bsp_references.count > 0)
			{
				game_dispose_from_old_structure_bsp();
			}
			game_dispose_from_old_map();
			scenario_unload();
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3208).c_str());
		for (long index = 0; index < NUMBEROF(scenario_inspection_names); index++)
		{
			error(_error_silent, c_string_resource(3209).c_str(), c_string_converter(scenario_inspection_names[index]).get_wide());
		}
	}
}

static void scenario_count_tags(void)
{
	long tag_count = 0;
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, NONE);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		tag_count++;
	}

	console_printf("%d tags", tag_count);
}

static void scenario_dump_tags(void)
{
	long tag_count = 0;
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, NONE);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		console_printf("%s.%s", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
	}
}

static void scenario_find_material_references(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_global_material_definition *materials = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, 0, s_global_material_definition);
	c_static_array<long, k_maximum_counted_materials> used_material_counts;

	csmemset(used_material_counts.get_elements(), 0, used_material_counts.get_total_element_size());

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, STRUCTURE_BSP_TAG);
		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

			for (long index = 0; index < structure->collision_materials.count; index++)
			{
				structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 181, structure)->collision_materials, index, structure_collision_material);

				if (material->runtime_global_material_type.valid())
				{
					used_material_counts[material->runtime_global_material_type.get_index()]++;
				}
			}
		}
	}

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, MODEL_DEFINITION_TAG);
		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			s_model_definition *model = model_definition_get(tag_index);

			for (long index = 0; index < model->materials.count; index++)
			{
				s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model->materials, index, s_model_material);

				if (material->runtime_material_type.valid())
				{
					used_material_counts[material->runtime_material_type.get_index()]++;
				}
			}
		}
	}

	long material_count = 0;

	for (long index = 0; index < game_globals->materials.count; index++)
	{
		if (used_material_counts[index])
		{
			s_global_material_definition *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, index, s_global_material_definition);

			console_printf("using material '%s'", string_id_get_string_const(material->material_name));
			material_count++;
		}
	}

	console_printf("using %d materials (out of %d available)", material_count, game_globals->materials.count);
}

static void scenario_count_edges(void)
{
	long collision_model_count = 0;
	long edge_count = 0;

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, COLLISION_MODEL_DEFINITION_TAG);
		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

			for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
			{
				collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

				for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
				{
					collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

					for (long bsp_index = 0; bsp_index < permutation->bsps.count; bsp_index++)
					{
						collision_bsp *bsp = &TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp)->bsp;

						edge_count += bsp->edges.count;
					}
				}
			}

			collision_model_count++;
		}
	}

	console_printf("%d collision models: %d edges", collision_model_count, edge_count);

	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, STRUCTURE_BSP_TAG);
		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&_assert_return((structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index), "((struct structure_bsp *)tag_get((STRUCTURE_BSP_TAG), ((tag_index))))", THIS_FILE, 275)->collision_bsp, 0, collision_bsp);

			console_printf("bsp '%s': %d edges", tag_name_strip_path(tag_get_name(tag_index)), bsp->edges.count);
		}
	}
}

static void scenario_check_effects(void)
{
	{
		tag_iterator iterator;
		long object_index;

		tag_iterator_new(&iterator, OBJECT_DEFINITION_TAG);
		while ((object_index = tag_iterator_next(&iterator)) != NONE)
		{
			object_definition *definition = object_definition_get(object_index);

			if (!definition->object.flags.test(_object_is_extension_of_parent_bit))
			{
				c_object_effect_checker object_verifier(object_index);

				object_verifier.find_effects();
				object_verifier.check_effects();
			}
		}
	}

	{
		tag_iterator iterator;
		long model_index;

		tag_iterator_new(&iterator, MODEL_DEFINITION_TAG);
		while ((model_index = tag_iterator_next(&iterator)) != NONE)
		{
			s_model_definition *model = model_definition_get(model_index);

			if (model->render_model.index != NONE)
			{
				std::set<long> attached_effect_indices;

				{
					recursive_field_iterator effect_finder(model_index);

					effect_finder.add_scan_type(_field_tag_reference);
					while (effect_finder.next())
					{
						tag_reference *reference = (tag_reference *)effect_finder.get().address;

						if (reference->index != NONE && tag_is_of_tag(reference->group_tag, EFFECT_DEFINITION_TAG))
						{
							attached_effect_indices.insert(reference->index);
						}
					}
				}

				for (std::set<long>::const_iterator iter = attached_effect_indices.begin(), end = attached_effect_indices.end(); iter != end; ++iter)
				{
					effect_definition *effect = effect_definition_get(*iter);
					string_id root_name = string_id_new("root");

					for (long location_index = 0; location_index < effect->locations.count; location_index++)
					{
						effect_location_definition *location = TAG_BLOCK_GET_ELEMENT(&effect->locations, location_index, effect_location_definition);

						switch (location->marker_name)
						{
							case _string_id_up:
							case _string_id_normal:
							case _string_id_gravity:
							case _string_id_forward:
							case _string_id_replace:
							case _string_id_backward:
							case _string_id_reflection:
								break;

							default:
								if (location->marker_name != root_name &&
									render_model_find_marker_group_by_name(model->render_model.index, location->marker_name) == NONE)
								{
									error(_error_category_effects, _error_silent, c_string_resource(3211).c_str(),
										c_string_converter(tag_get_name(model_index)).get_wide(),
										c_string_converter(string_id_get_string_const(location->marker_name)).get_wide(),
										c_string_converter(tag_get_name(*iter)).get_wide());
								}
								break;
						}
					}
				}
			}
		}
	}
}

c_object_effect_checker::c_object_effect_checker(long object_definition_index) :
	m_object_definition_index(object_definition_index)
{
	if (m_object_definition_index != NONE)
	{
		long model_definition_index = object_definition_get(m_object_definition_index)->object.model.index;

		if (model_definition_index != NONE)
		{
			long render_model_definition_index = model_definition_get(model_definition_index)->render_model.index;

			if (render_model_definition_index != NONE)
			{
				m_render_models.insert(render_model_definition_index);
			}
		}

		recursive_field_iterator render_model_finder(m_object_definition_index);

		render_model_finder.add_scan_type(_field_tag_reference);
		while (render_model_finder.next())
		{
			tag_reference *reference = (tag_reference *)render_model_finder.get().address;

			if (reference->index != NONE && tag_is_of_tag(reference->group_tag, RENDER_MODEL_DEFINITION_TAG))
			{
				m_render_models.insert(reference->index);
			}
		}
	}

	if (!m_render_models.empty())
	{
		add_object(object_definition_index);
	}
}

void c_object_effect_checker::find_effects(void)
{
	for (std::set<long>::const_iterator iter = m_objects.begin(), end = m_objects.end(); iter != end; ++iter)
	{
		recursive_field_iterator effect_finder(*iter);

		effect_finder.add_scan_type(_field_tag_reference);
		while (effect_finder.next())
		{
			tag_reference *reference = (tag_reference *)effect_finder.get().address;

			if (reference->index != NONE && tag_is_of_tag(reference->group_tag, EFFECT_DEFINITION_TAG))
			{
				m_effects.insert(reference->index);
			}
		}
	}
}

void c_object_effect_checker::check_effects(void)
{
	for (std::set<long>::const_iterator iter = m_effects.begin(), end = m_effects.end(); iter != end; ++iter)
	{
		effect_definition *effect = effect_definition_get(*iter);
		string_id root_name = string_id_new("root");

		for (long location_index = 0; location_index < effect->locations.count; location_index++)
		{
			effect_location_definition *location = TAG_BLOCK_GET_ELEMENT(&effect->locations, location_index, effect_location_definition);

			switch (location->marker_name)
			{
				case _string_id_up:
				case _string_id_normal:
				case _string_id_gravity:
				case _string_id_forward:
				case _string_id_replace:
				case _string_id_backward:
				case _string_id_reflection:
					break;

				default:
					if (location->marker_name != root_name)
					{
						bool found = false;

						for (std::set<long>::const_iterator model_iter = m_render_models.begin(), local_end = m_render_models.end(); model_iter != local_end; ++model_iter)
						{
							if (render_model_find_marker_group_by_name(*model_iter, location->marker_name) != NONE)
							{
								found = true;
								break;
							}
						}

						if (!found)
						{
							error(_error_category_effects, _error_silent, c_string_resource(3210).c_str(),
								c_string_converter(tag_get_name(m_object_definition_index)).get_wide(),
								c_string_converter(tag_group_get(tag_get_group_tag(m_object_definition_index))->name).get_wide(),
								c_string_converter(string_id_get_string_const(location->marker_name)).get_wide(),
								c_string_converter(tag_get_name(*iter)).get_wide());
						}
					}
					break;
			}
		}
	}
}

void c_object_effect_checker::add_object(long object_definition_index)
{
	if (m_objects.find(object_definition_index) == m_objects.end())
	{
		m_objects.insert(object_definition_index);

		recursive_field_iterator extension_object_finder(object_definition_index);

		extension_object_finder.add_scan_type(_field_tag_reference);
		while (extension_object_finder.next())
		{
			tag_reference *reference = (tag_reference *)extension_object_finder.get().address;

			if (reference->index != NONE && tag_is_of_tag(reference->group_tag, OBJECT_DEFINITION_TAG))
			{
				object_definition *definition = object_definition_get(reference->index);

				if (definition->object.flags.test(_object_is_extension_of_parent_bit))
				{
					add_object(reference->index);
				}
			}
		}
	}
}

/* This one lies behind the templates of this file: in 2007 it is in a file of its own, whose name the program does not show. */
void create_scenario_patch_file(char **arguments)
{
	char const *scenario_path = arguments[0];
	long scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

	if (scenario_index != NONE)
	{
		s_file_reference map_file_reference;
		s_cache_file_header cache_file_header;
		c_static_string<260> map_file_path;
		char const *map_name = scenario_path;
		unsigned long error_code;

		for (;;)
		{
			char const *separator = strchr(map_name, '\\');

			if (!separator)
			{
				separator = strchr(map_name, '/');
			}

			if (separator)
			{
				map_name = separator + 1;
			}
			else
			{
				break;
			}
		}

		map_file_path.print("%s%s.map", cache_files_map_directory(), map_name);
		file_reference_create_from_path(&map_file_reference, map_file_path, false);

		if (file_open(&map_file_reference, FLAG(_permission_read_bit), &error_code))
		{
			if (file_read(&map_file_reference, sizeof(cache_file_header), false, &cache_file_header))
			{
				if (cache_file_header_verify(&cache_file_header, map_name, false))
				{
					if (scenario_write_patch_file(scenario_index, cache_file_header.patch_checksum))
					{
						console_printf("scenario patch file created successfully!");
					}
					else
					{
						error(_error_silent, c_string_resource(3212).c_str());
					}
				}
				else
				{
					error(_error_silent, c_string_resource(3213).c_str());
				}
			}
			else
			{
				error(_error_silent, c_string_resource(3214).c_str());
			}

			file_close(&map_file_reference);
		}
		else
		{
			error(_error_silent, c_string_resource(3215).c_str());
		}

		tag_unload(scenario_index);
	}
	else
	{
		error(_error_silent, c_string_resource(3216).c_str());
	}

	tag_groups_unload_all();
}
