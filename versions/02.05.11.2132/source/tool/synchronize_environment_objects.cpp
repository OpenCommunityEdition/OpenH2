/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/synchronize_environment_objects.h"
#include "toolbox/tag_helpers.h"

#include <algorithm>
#include <map>

/* ---------- classes */

/* A tag that is only loaded for as long as this exists, unless it was loaded already. */
class scoped_tag_reference
{
public:
	scoped_tag_reference(tag_reference const &reference)
	{
		unload = tag_loaded_exact(reference.group_tag, reference.name) == NONE;
		tag_index = tag_load(reference.group_tag, reference.name, for_editing ? FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) : 0);
	}

	~scoped_tag_reference()
	{
		if (unload && tag_index != NONE)
		{
			tag_unload(tag_index);
		}

		unload = false;
		tag_index = NONE;
	}

	long get_index() const
	{
		return tag_index;
	}

private:
	long tag_index;
	bool unload;
	bool for_editing;
};

class reference_palette_entry_compare
{
public:
	reference_palette_entry_compare(tag_reference const &reference) :
		reference(reference)
	{
	}

	bool operator()(tag_reference const &other) const;

	bool operator()(scenario_object_palette_entry const &entry) const
	{
		return (*this)(entry.reference);
	}

private:
	tag_reference const &reference;
};

/* Finds or makes the entry of the scenario's palettes for an entry of the structure's palette. */
struct environment_object_palette_updator
{
	environment_object_palette_updator(scenario *scenario, structure_environment_object_palette_entry const *entry) :
		scenario(scenario),
		definition(&entry->definition),
		model(&entry->model),
		object_type(NONE),
		palette_entry_index(NONE)
	{
	}

	bool validate_object_type();
	bool check_object_definition_matches_model();
	bool find_or_add_palette_entry();

	scenario *scenario;
	tag_reference const *definition;
	tag_reference const *model;
	short object_type;
	long palette_entry_index;
};

/* Places an object in the scenario for each environment object of a structure bsp. */
class c_environment_object_updater
{
public:
	c_environment_object_updater(char const *scenario_name, char const *structure_bsp_name);

private:
	bool load_scenario(char const *name);
	bool can_update_palettes();
	bool update_palettes();
	bool add_environment_objects();
	bool update_environment_objects();
	void determine_valid_objects();
	void find_potentially_erased_objects();
	bool add_single_environment_object(long structure_object_index);
	bool update_single_environment_object(long structure_object_index);
	long find_matching_scenario_palette_entry(long structure_palette_index, long *object_type);
	s_scenario_object *get_scenario_object_from_environment_object(scenario_environment_object const *environment_object);

	unsigned long object_type_flags;
	long scenario_index;
	long structure_bsp_reference_index;
	long structure_bsp_index;

	/* for each entry of the structure's palette: its entry in the scenario's palette, and the type */
	array_template<long> scenario_palette_entries;
	array_template<long> scenario_palette_types;

	array_template<long> erased_objects;

	/* from the unique id to the environment object of the scenario */
	std::map<long, long> environment_objects;
};

/* ---------- templates */

template<typename t_type>
inline bool in_range(t_type const &value, t_type const &minimum, t_type const &maximum)
{
	return value >= minimum && value <= maximum;
}

/* ---------- code */

void synchronize_environment_objects(char **arguments)
{
	c_environment_object_updater updater(arguments[0], arguments[1]);
}

bool reference_palette_entry_compare::operator()(tag_reference const &other) const
{
	return reference.index != NONE && other.index != NONE && other.index == reference.index ||
		other.group_tag == reference.group_tag && csstricmp(other.name, reference.name) == 0;
}

bool environment_object_palette_updator::validate_object_type()
{
	bool valid;

	object_type = object_type_from_group_tag(definition->group_tag);

	if (object_type != NONE && object_type_definition_get(object_type)->palette_tag_block_offset != NONE)
	{
		valid = true;
	}
	else
	{
		char tag_string[8];

		valid = false;
		error(_error_silent, "%s is not a valid scenario object tag", tag_group_get(definition->group_tag) ? tag_group_get(definition->group_tag)->name : tag_to_string(definition->group_tag, tag_string));
	}

	return valid;
}

bool environment_object_palette_updator::check_object_definition_matches_model()
{
	bool matches = false;
	scoped_tag_reference object_tag(*definition);
	object_definition *object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_tag.get_index());
	scoped_tag_reference model_tag(object->object.model);

	if (model_tag.get_index() != NONE)
	{
		s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, model_tag.get_index());

		if (model_definition->render_model.name_length > 0)
		{
			matches = tag_group_get_base_class(model->group_tag) == RENDER_MODEL_DEFINITION_TAG && reference_palette_entry_compare(model_definition->render_model)(*model);

			if (!matches)
			{
				error(_error_silent, "### ERROR tag '%s.%s' does not match model '%s'", tag_name_strip_path(definition->name), tag_group_get(definition->group_tag)->name, tag_name_strip_path(model->name));
			}
		}
		else
		{
			error(_error_silent, "### ERROR tag '%s.%s' has no render model to match", tag_name_strip_path(definition->name), tag_group_get(definition->group_tag)->name);
		}
	}
	else
	{
		error(_error_silent, "### tag '%s.%s' has no model to match render model from", tag_name_strip_path(definition->name), tag_group_get(definition->group_tag)->name);
	}

	return matches;
}

bool environment_object_palette_updator::find_or_add_palette_entry()
{
	tag_block_wrapper<scenario_object_palette_entry> palette(scenario_get_object_type_scenario_palette(scenario, object_type));

	palette_entry_index = std::find_if(palette.begin(), palette.end(), reference_palette_entry_compare(*definition)) - palette.begin();

	if (palette_entry_index == palette.size())
	{
		long new_index = palette.append();

		if (new_index != NONE)
		{
			palette_entry_index = new_index;
			tag_reference_set(&palette[new_index].reference, definition->group_tag, definition->name);
		}
		else
		{
			error(_error_silent, "### ERROR couldn't add '%s' to the %s palette", tag_name_strip_path(definition->name), object_type_get_name(object_type));
			palette_entry_index = NONE;
		}
	}

	return palette_entry_index != NONE;
}

c_environment_object_updater::c_environment_object_updater(char const *scenario_name, char const *structure_bsp_name) :
	structure_bsp_reference_index(NONE)
{
	if (load_scenario(scenario_name))
	{
		object_type_flags = 0;
		structure_bsp_index = tag_load(STRUCTURE_BSP_TAG, structure_bsp_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

		if (structure_bsp_index != NONE)
		{
			scenario *scenario = scenario_get(scenario_index);
			long reference_count = scenario->structure_bsp_references.count;

			for (long index = 0; index < reference_count; index++)
			{
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, index, scenario_structure_bsp_reference);

				if (csstricmp(structure_bsp_name, reference->structure_bsp.name) == 0 && reference->structure_bsp.group_tag == STRUCTURE_BSP_TAG)
				{
					structure_bsp_reference_index = index;
					break;
				}
			}

			if (structure_bsp_reference_index != NONE &&
				can_update_palettes() &&
				update_palettes() &&
				add_environment_objects() &&
				update_environment_objects())
			{
				if (scenario_has_split_scenario_resources(scenario_index))
				{
					scenario_resources_definition *resources = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_resources, 0, scenario_resources_definition);

					scenario_resource_save_begin(resources);

					for (long type = 0; type < NUMBER_OF_SCENARIO_RESOURCE_TYPES; type++)
					{
						if (scenario_resource_save(scenario_index, NULL, resources, (scenario_resource_type)type, true))
						{
							console_printf("Saving resource '%s' succeeded", scenario_get_scenario_resource_name((scenario_resource_type)type));
						}
					}

					scenario_resource_save_end(resources, false, true);
				}
				else
				{
					tag_save(scenario_index);
				}
			}
		}
	}
}

bool c_environment_object_updater::load_scenario(char const *name)
{
	bool success = false;

	scenario_index = tag_load(SCENARIO_GROUP_TAG, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

	if (scenario_index != NONE)
	{
		success = scenario_load_scenario_resources_for_editing(scenario_index) && scenario_merge_scenario_resources(scenario_index);
	}

	return success;
}

bool c_environment_object_updater::can_update_palettes()
{
	bool success = true;
	structure_bsp *structure = structure_bsp_get(structure_bsp_index);
	long palette_count = structure->environment_object_palette.count;
	long index;

	progress_new("checking structure object palette");

	for (index = 0; index < palette_count; index++)
	{
		structure_environment_object_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure->environment_object_palette, index, structure_environment_object_palette_entry);
		long object_type = object_type_from_group_tag(entry->definition.group_tag);

		if (object_type != NONE)
		{
			object_type_flags |= FLAG(object_type);
		}

		progress_update(index + 1, palette_count);
	}

	progress_done();

	for (index = 0; index < NUMBER_OF_OBJECT_TYPES; index++)
	{
		if (TEST_FLAG(object_type_flags, index))
		{
			object_type_definition *type_definition = object_type_definition_get((short)index);
			bool is_resource;

			if (!scenario_resource_can_edit_block_definition(scenario_index, type_definition->palette_tag_block_definition, &is_resource))
			{
				error(_error_silent, "### ERROR cannot modify %s resource; you need to check it out", type_definition->name);
				success = false;
			}
		}
	}

	return success;
}

bool c_environment_object_updater::update_palettes()
{
	bool success = true;
	structure_bsp *structure = structure_bsp_get(structure_bsp_index);
	long palette_count = structure->environment_object_palette.count;

	scenario_palette_types.resize_fill(palette_count, NONE);
	scenario_palette_entries.resize_fill(palette_count, NONE);
	progress_new("updating scenario object palettes");

	for (long index = 0; index < palette_count; index++)
	{
		structure_environment_object_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure->environment_object_palette, index, structure_environment_object_palette_entry);
		environment_object_palette_updator updator(scenario_get(scenario_index), entry);

		bool exists = false;

		if (tag_file_exists(entry->definition.group_tag, entry->definition.name) && tag_group_get_base_class(entry->definition.group_tag) == OBJECT_DEFINITION_TAG)
		{
			exists = true;
		}
		else
		{
			error(_error_silent, "\"%s.%s\" does not exist; you should create it", tag_name_strip_path(entry->definition.name), tag_group_get(entry->definition.group_tag)->name);
		}

		if (exists && updator.check_object_definition_matches_model() && updator.validate_object_type())
		{
			updator.find_or_add_palette_entry();
		}

		success = success && updator.palette_entry_index != NONE;
		scenario_palette_entries.element(index) = updator.palette_entry_index;
		scenario_palette_types.element(index) = object_type_from_group_tag(entry->definition.group_tag);
		progress_update(index + 1, palette_count);
	}

	progress_done();

	if (!success)
	{
		error(_error_silent, "### ERROR could not update the scenario object palette from the structure object palette");
	}

	return true;
}

long c_environment_object_updater::find_matching_scenario_palette_entry(long structure_palette_index, long *object_type)
{
	long palette_entry_index = structure_palette_index != NONE ? scenario_palette_entries.element(structure_palette_index) : NONE;

	if (object_type)
	{
		*object_type = structure_palette_index != NONE ? scenario_palette_types.element(structure_palette_index) : NONE;
	}

	return palette_entry_index;
}

s_scenario_object *c_environment_object_updater::get_scenario_object_from_environment_object(scenario_environment_object const *environment_object)
{
	s_scenario_object *scenario_object = NULL;

	if (environment_object->structure_bsp_index == structure_bsp_reference_index && environment_object->object_index != NONE)
	{
		tag_block *block = scenario_environment_object_find_object_block(scenario_index, environment_object);

		if (block && in_range(environment_object->object_index, 0L, block->count - 1))
		{
			scenario_object = (s_scenario_object *)tag_block_get_element(block, environment_object->object_index);
		}
	}

	return scenario_object;
}

bool c_environment_object_updater::add_environment_objects()
{
	bool success = true;

	determine_valid_objects();
	find_potentially_erased_objects();

	structure_bsp *structure = structure_bsp_get(structure_bsp_index);
	tag_block_wrapper<structure_environment_object> structure_objects(&structure->environment_objects);

	progress_new("adding new environment objects");

	for (long index = 0; index < structure_objects.size(); index++)
	{
		structure_environment_object &structure_object = structure_objects[index];

		if (environment_objects.find(structure_object.unique_id) != environment_objects.end() && environment_objects[structure_object.unique_id] == NONE)
		{
			success = add_single_environment_object(index) && success;
		}

		progress_update(index + 1, structure_objects.size());
	}

	progress_done();

	return success;
}

bool c_environment_object_updater::update_environment_objects()
{
	bool success = true;
	structure_bsp *structure = structure_bsp_get(structure_bsp_index);

	progress_new("updating environment objects");

	for (long index = 0; index < structure->environment_objects.count; index++)
	{
		success = update_single_environment_object(index) && success;
		progress_update(index + 1, structure->environment_objects.count);
	}

	progress_done();

	return success;
}

void c_environment_object_updater::determine_valid_objects()
{
	structure_bsp *structure = structure_bsp_get(structure_bsp_index);
	tag_block_wrapper<structure_environment_object> structure_objects(&structure->environment_objects);

	progress_new("checking for valid environment objects");

	for (long index = 0; index < structure_objects.size(); index++)
	{
		structure_environment_object &structure_object = structure_objects[index];

		if (structure_object.unique_id != NONE)
		{
			if (environment_objects.find(structure_object.unique_id) == environment_objects.end())
			{
				environment_objects[structure_object.unique_id] = NONE;
			}
			else
			{
				error(_error_silent, "### WARNING: structure environment object %d has the same id as object %d", index, environment_objects[structure_object.unique_id]);
			}
		}

		progress_update(index + 1, structure_objects.size());
	}

	progress_done();
}

void c_environment_object_updater::find_potentially_erased_objects()
{
	scenario *scenario = scenario_get(scenario_index);
	tag_block_wrapper<scenario_environment_object> scenario_objects(&scenario->environment_objects);

	erased_objects.bit_vector_clear();
	progress_new("searching for erased objects");

	for (long index = 0; index < scenario_objects.size(); index++)
	{
		scenario_environment_object &environment_object = scenario_objects[index];

		if (environment_object.structure_bsp_index == structure_bsp_reference_index)
		{
			std::map<long, long>::iterator iterator = environment_objects.find(environment_object.unique_id);

			if (iterator == environment_objects.end())
			{
				erased_objects.bit_vector_set_flag(index, true);
			}
			else if (environment_object.object_index == NONE)
			{
				environment_objects.erase(environment_object.unique_id);
			}
			else if (iterator->second == NONE)
			{
				environment_objects[environment_object.unique_id] = index;
			}
		}

		progress_update(index + 1, scenario_objects.size());
	}

	progress_done();
}

bool c_environment_object_updater::add_single_environment_object(long structure_object_index)
{
	bool success = false;
	scenario *scenario = scenario_get(scenario_index);
	structure_bsp *structure = structure_bsp_get(structure_bsp_index);
	tag_block_wrapper<scenario_environment_object> scenario_environment_objects(&scenario->environment_objects);
	structure_environment_object *structure_object = TAG_BLOCK_GET_ELEMENT(&structure->environment_objects, structure_object_index, structure_environment_object);
	long object_type;
	long palette_entry_index = find_matching_scenario_palette_entry(structure_object->palette_index, &object_type);

	if (palette_entry_index != NONE)
	{
		tag_block_wrapper<s_scenario_object> scenario_objects(scenario_get_object_type_scenario_datums(scenario, (short)object_type, NULL));

		if (!scenario_environment_objects.full())
		{
			if (!scenario_objects.full())
			{
				long environment_object_index = scenario_environment_objects.append();

				if (environment_object_index != NONE)
				{
					scenario_environment_object &environment_object = scenario_environment_objects[environment_object_index];
					s_scenario_object *scenario_object;

					environment_object.structure_bsp_index = (short)structure_bsp_reference_index;
					environment_object.object_definition_tag = object_type_definition_get((short)object_type)->group_tag;
					environment_object.object_type = (short)object_type;
					environment_object.object_index = scenario_objects.append();
					environment_object.unique_id = structure_object->unique_id;

					scenario_object = get_scenario_object_from_environment_object(&environment_object);
					scenario_object->header.palette_entry_index = (short)palette_entry_index;
					scenario_object->object.placement_flags |= FLAG(_scenario_object_placement_editor_lock_type_bit) | FLAG(_scenario_object_placement_editor_lock_position_and_rotation_bit);
					scenario_object->object.environment_object_index = environment_object_index;
					environment_objects[structure_object->unique_id] = environment_object_index;
					success = true;
				}
			}
			else
			{
				error(_error_silent, "### ERROR too many scenario %s objects", object_type_definition_get((short)object_type)->name);
			}
		}
		else
		{
			error(_error_silent, "### ERROR too many environment objects... ask a programmer to make the size bigger");
		}
	}

	return success;
}

bool c_environment_object_updater::update_single_environment_object(long structure_object_index)
{
	bool success = true;
	structure_bsp *structure = structure_bsp_get(structure_bsp_index);
	tag_block_wrapper<structure_environment_object> structure_objects(&structure->environment_objects);
	structure_environment_object &structure_object = structure_objects[structure_object_index];

	if (environment_objects.find(structure_object.unique_id) != environment_objects.end())
	{
		long environment_object_index = environment_objects[structure_object.unique_id];

		if (environment_object_index != NONE)
		{
			scenario *scenario = scenario_get(scenario_index);
			tag_block_wrapper<scenario_environment_object> scenario_environment_objects(&scenario->environment_objects);
			s_scenario_object *scenario_object = get_scenario_object_from_environment_object(&scenario_environment_objects[environment_object_index]);

			if (scenario_object)
			{
				if (TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_position_and_rotation_bit))
				{
					real_matrix4x3 matrix;

					scenario_object->object.position = structure_object.position;
					matrix4x3_rotation_from_quaternion(&matrix, &structure_object.rotation);
					matrix4x3_rotation_to_angles(&matrix, &scenario_object->object.rotation);
				}

				if (TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_type_bit))
				{
					long palette_entry_index = find_matching_scenario_palette_entry(structure_object.palette_index, NULL);

					if (palette_entry_index != NONE)
					{
						scenario_object->header.palette_entry_index = (short)palette_entry_index;
						scenario_object->object.environment_object_index = environment_object_index;
					}
					else
					{
						if (structure_object.palette_index != NONE)
						{
							structure_environment_object_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure->environment_object_palette, structure_object.palette_index, structure_environment_object_palette_entry);

							error(_error_silent, "### ERROR structure environment object %d: could not find a palette entry for structure palette entry '%s'", structure_object_index, tag_name_strip_path(entry->definition.name));
						}
						else
						{
							error(_error_silent, "### ERROR structure environment object %d has no type", structure_object_index);
						}

						success = false;
					}
				}
			}
		}
		else
		{
			success = false;
		}
	}

	return success;
}
