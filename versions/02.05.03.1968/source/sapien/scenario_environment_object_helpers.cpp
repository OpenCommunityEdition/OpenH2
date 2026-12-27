/* ---------- headers */

#include "stdafx.h"
#include "editor/editor_stubs.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "sapien/bit_vector.h"
#include "sapien/editor.h"
#include "sapien/editor_can_edit.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/editor_scenario_palette.h"
#include "sapien/game_object_orientation.h"
#include "sapien/game_view_interface.h"
#include "sapien/property_view_interface.h"
#include "sapien/scenario_environment_object_helpers.h"
#include "sapien/scenario_object_collection_helper.h"
#include "sapien/tag_block_interface.h"
#include "sapien/tag_helpers.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/full_iterator.h"
#include "toolbox/tag_helpers.h"

#include <algorithm>
#include <map>
#include <set>
#include <vector>

/* ---------- prototypes */

long tag_reload(unsigned long group_tag, char const *name, bool *is_part_of_scenario);

/* ---------- constants */

#define THIS_FILE "scenario_environment_object_helpers.cpp"

/* ---------- templates */

template<typename t_type>
inline bool in_range(t_type const &value, t_type const &minimum, t_type const &maximum)
{
	return value >= minimum && value <= maximum;
}

/* ---------- classes */

/* A tag that is only loaded for as long as this exists, unless it was loaded already. */
class scoped_tag_reference
{
public:
	scoped_tag_reference() :
		tag_index(NONE),
		unload(false),
		for_editing(false)
	{
	}

	scoped_tag_reference(tag_reference const &reference)
	{
		load(reference);
	}

	~scoped_tag_reference()
	{
		release();
	}

	scoped_tag_reference &operator=(tag_reference const &reference)
	{
		release();
		load(reference);

		return *this;
	}

	/* Takes the tag from another one, which does not unload it any more. */
	scoped_tag_reference &operator=(scoped_tag_reference &other)
	{
		release();
		unload = other.unload;
		tag_index = other.tag_index;
		other.unload = false;

		return *this;
	}

	void keep_loaded()
	{
		unload = false;
	}

	long get_index() const
	{
		return tag_index;
	}

private:
	void load(tag_reference const &reference)
	{
		unload = tag_loaded_exact(reference.group_tag, reference.name) == NONE;
		tag_index = tag_load(reference.group_tag, reference.name, for_editing ? FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) : 0);
	}

	void release()
	{
		if (unload && tag_index != NONE)
		{
			tag_unload(tag_index);
		}

		unload = false;
		tag_index = NONE;
	}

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

	bool operator()(tag_reference const &other) const
	{
		return reference.index != NONE && other.index != NONE && other.index == reference.index ||
			other.group_tag == reference.group_tag && csstricmp(other.name, reference.name) == 0;
	}

	bool operator()(scenario_object_palette_entry const &entry) const
	{
		return (*this)(entry.reference);
	}

private:
	tag_reference const &reference;
};

class structure_environment_object_compare
{
public:
	structure_environment_object_compare(long unique_id) :
		unique_id(unique_id)
	{
	}

	bool operator()(structure_environment_object const &object) const
	{
		return object.unique_id == unique_id;
	}

private:
	long unique_id;
};

/* Finds or makes the entry of the scenario's palettes for an object definition. */
class environment_object_palette_updator
{
public:
	environment_object_palette_updator(scenario *scenario, tag_reference const &definition, tag_reference const *model, CString *errors) :
		scenario(scenario),
		definition(definition),
		model(model),
		object_type(NONE),
		palette_entry_index(NONE),
		errors(errors)
	{
		if (verify_object_definition() && (!this->model || check_object_definition_matches_model()) && validate_object_type())
		{
			find_or_add_palette_entry();
		}
	}

	environment_object_palette_updator(scenario *scenario, tag_reference const &definition) :
		scenario(scenario),
		definition(definition),
		model(NULL),
		object_type(NONE),
		palette_entry_index(NONE),
		errors(NULL)
	{
	}

	bool verify_object_definition()
	{
		bool valid;

		if (tag_file_exists(definition.group_tag, definition.name) && tag_group_get_base_class(definition.group_tag) == OBJECT_DEFINITION_TAG)
		{
			valid = true;
		}
		else
		{
			valid = false;

			if (errors)
			{
				CString message;

				message.Format("\t\"%s.%s\" does not exist; you should create it\n", tag_name_strip_path(definition.name), tag_group_get(definition.group_tag)->name);
				*errors += message;
			}
		}

		return valid;
	}

	bool validate_object_type()
	{
		bool valid;

		object_type = object_type_from_group_tag(definition.group_tag);

		if (object_type != NONE && object_type_definition_get(object_type)->palette_tag_block_offset != NONE)
		{
			valid = true;
		}
		else
		{
			valid = false;

			if (errors)
			{
				*errors += CString("\t") + object_type_get_name(object_type) + " is not a valid scenario object type\n";
			}
		}

		return valid;
	}

	bool check_object_definition_matches_model()
	{
		bool matches = false;
		scoped_tag_reference object_tag(definition);
		object_definition *object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_tag.get_index());
		scoped_tag_reference model_tag(object->object.model);

		if (model_tag.get_index() != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, model_tag.get_index());

			if (model_definition->render_model.name_length > 0)
			{
				matches = tag_group_get_base_class(model->group_tag) == RENDER_MODEL_DEFINITION_TAG && reference_palette_entry_compare(model_definition->render_model)(*model);

				if (!matches && errors)
				{
					CString message;

					message.Format("\ttag '%s.%s' does not match model '%s'\n", tag_name_strip_path(definition.name), tag_group_get(definition.group_tag)->name, tag_name_strip_path(model->name));
					*errors += message;
				}
			}
			else if (errors)
			{
				CString message;

				message.Format("\ttag '%s.%s' has no render model to match\n", tag_name_strip_path(definition.name), tag_group_get(definition.group_tag)->name);
				*errors += message;
			}
		}
		else if (errors)
		{
			CString message;

			message.Format("\ttag '%s.%s' has no model to match render model from\n", tag_name_strip_path(definition.name), tag_group_get(definition.group_tag)->name);
			*errors += message;
		}

		return matches;
	}

	bool find_or_add_palette_entry()
	{
		scenario_block_interface<scenario_object_palette_entry> palette(*scenario_get_object_type_scenario_palette(scenario, object_type));

		if (palette.can_edit())
		{
			palette_entry_index = std::find_if(palette.begin(), palette.end(), reference_palette_entry_compare(definition)) - palette.begin();

			if (palette_entry_index == palette.size())
			{
				long new_index = palette.append();

				if (new_index != NONE)
				{
					palette_entry_index = new_index;
					tag_reference_set(&palette[new_index].reference, definition.group_tag, definition.name);
					resolve_tag_reference(&palette[new_index].reference);
					tag_reload(palette[new_index].reference.group_tag, palette[new_index].reference.name, NULL);
				}
				else
				{
					if (errors)
					{
						CString message;

						message.Format("\tcouldn't add '%s' to the %s palette\n", tag_name_strip_path(definition.name), object_type_get_name(object_type));
						*errors += message;
					}

					palette_entry_index = NONE;
				}
			}
		}
		else if (errors)
		{
			CString message;

			message.Format("\tneed to check out %s resource to update its palette\n", object_type_get_name(object_type));
			*errors += message;
		}

		return palette_entry_index != NONE;
	}

	scenario *scenario;
	tag_reference const &definition;
	tag_reference const *model;
	short object_type;
	long palette_entry_index;
	CString *errors;
};

inline long find_or_add_environment_object_palette_entry(scenario *scenario, tag_reference const &definition, tag_reference const *model, CString *errors)
{
	return environment_object_palette_updator(scenario, definition, model, errors).palette_entry_index;
}

/* Places the objects of the scenario for the environment objects of the structure bsp. */
class environment_object_creator
{
public:
	environment_object_creator(scenario *scenario, CString *errors) :
		scenario(scenario),
		errors(errors)
	{
		report_environment_object_limit = true;
	}

	long create_object(structure_environment_object_palette_entry const &palette_entry, structure_environment_object const &structure_object, scenario_block_interface<scenario_environment_object> &environment_objects)
	{
		long environment_object_index = NONE;
		long palette_entry_index = find_or_add_environment_object_palette_entry(scenario, palette_entry.definition, &palette_entry.model, errors);

		if (palette_entry_index != NONE)
		{
			unsigned long group_tag = palette_entry.definition.group_tag;
			short object_type = object_type_from_group_tag(group_tag);
			scenario_block_interface<s_scenario_object> scenario_objects(*scenario_get_object_type_scenario_datums(scenario, object_type, NULL));

			if (!environment_objects.full())
			{
				if (scenario_objects.can_edit())
				{
					if (!scenario_objects.full())
					{
						environment_object_index = environment_objects.append();

						if (environment_object_index != NONE)
						{
							scenario_environment_object &environment_object = environment_objects[environment_object_index];
							s_scenario_object *scenario_object;

							environment_object.structure_bsp_index = global_structure_bsp_index;
							environment_object.object_definition_tag = group_tag;
							environment_object.object_type = object_type;
							environment_object.object_index = scenario_objects.append();
							environment_object.unique_id = structure_object.unique_id;

							scenario_object = get_scenario_object_from_environment_object(&environment_object);
							scenario_object->header.palette_entry_index = (short)palette_entry_index;
							scenario_object->object.environment_object_index = environment_object_index;
							scenario_object->object.placement_flags |= FLAG(_scenario_object_placement_editor_lock_type_bit) | FLAG(_scenario_object_placement_editor_lock_position_and_rotation_bit);
						}
					}
					else if (full_object_types.find(object_type) == full_object_types.end())
					{
						full_object_types.insert(object_type);
						*errors += CString("\t") + object_type_get_name(object_type) + " limit reached\n";
					}
				}
				else
				{
					*errors += CString("\t") + object_type_get_name(object_type) + " resource is not checked out";
				}
			}
			else if (report_environment_object_limit)
			{
				report_environment_object_limit = false;
				*errors += "\tenvironment object limit reached\n";
			}
		}

		return environment_object_index;
	}

private:
	scenario *scenario;
	bool report_environment_object_limit;
	CString *errors;

	/* the types whose limit was reported already */
	std::set<short> full_object_types;
};

/* Brings the environment objects of the scenario in line with those of the structure bsp. */
class environment_object_updater
{
public:
	environment_object_updater(scenario *scenario, long structure_bsp_index, structure_bsp *structure) :
		structure_palette(&structure->environment_object_palette),
		structure_objects(&structure->environment_objects),
		scenario_objects(scenario->environment_objects),
		scenario(scenario)
	{
	}

	bool update()
	{
		determine_valid_objects();
		find_potentially_erased_objects();

		return synchronize_objects();
	}

private:
	void determine_valid_objects()
	{
		for (long index = 0; index < structure_objects.size(); index++)
		{
			long const &unique_id = structure_objects[index].unique_id;

			if (unique_id != NONE && environment_objects.find(unique_id) == environment_objects.end())
			{
				environment_objects[unique_id] = NONE;
			}
		}
	}

	void find_potentially_erased_objects()
	{
		for (long index = 0; index < scenario_objects.size(); index++)
		{
			scenario_environment_object &environment_object = scenario_objects[index];

			if (environment_object.structure_bsp_index == global_structure_bsp_index)
			{
				std::map<long, long>::iterator iterator = environment_objects.find(environment_object.unique_id);

				if (iterator == environment_objects.end())
				{
					erased_objects.push_back(index);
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
		}
	}

	bool synchronize_objects()
	{
		CString errors;
		environment_object_creator creator(scenario, &errors);
		full_iterator<tag_block_wrapper<structure_environment_object> const> iterator(structure_objects.begin(), structure_objects.end());
		bool success = true;

		for (; iterator; ++iterator)
		{
			if (environment_objects.find(iterator->unique_id) != environment_objects.end())
			{
				long environment_object_index = environment_objects[iterator->unique_id];

				if (environment_object_index == NONE)
				{
					environment_object_index = creator.create_object(structure_palette[iterator->palette_index], *iterator, scenario_objects);
				}

				if (environment_object_index != NONE)
				{
					s_scenario_object *scenario_object = get_scenario_object_from_environment_object(&scenario_objects[environment_object_index]);

					if (scenario_object)
					{
						if (TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_position_and_rotation_bit))
						{
							real_matrix4x3 matrix;

							scenario_object->object.position = iterator->position;
							matrix4x3_rotation_from_quaternion(&matrix, &iterator->rotation);
							matrix4x3_rotation_to_angles(&matrix, &scenario_object->object.rotation);
						}

						if (TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_type_bit) && scenario_object->header.palette_entry_index == NONE)
						{
							long palette_entry_index = find_or_add_environment_object_palette_entry(global_scenario_get(), structure_palette[iterator->palette_index].definition, &structure_palette[iterator->palette_index].model, &errors);

							if (palette_entry_index != NONE)
							{
								scenario_object->header.palette_entry_index = (short)palette_entry_index;
								scenario_object->object.environment_object_index = environment_object_index;
							}
							else
							{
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
		}

		if (!success)
		{
			CString message = "Some environment objects could not be added for the following reason(s):\n" + errors;

			MessageBox(NULL, message, "Oops", MB_ICONERROR);
		}

		return success;
	}

	tag_block_wrapper<structure_environment_object_palette_entry> const structure_palette;
	tag_block_wrapper<structure_environment_object> const structure_objects;
	scenario_block_interface<scenario_environment_object> scenario_objects;
	scenario *scenario;

	/* from the unique id to the environment object of the scenario */
	std::map<long, long> environment_objects;
	std::vector<long> erased_objects;
};

/* The environment objects are where their objects in the scenario are, or else where the structure bsp has them; they cannot be moved. */
class environment_object_helper : public scenario_object_collection_helper
{
public:
	virtual void get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		scenario_environment_object const *environment_object = (scenario_environment_object const *)element;
		s_scenario_object *scenario_object = get_scenario_object_from_environment_object(environment_object);

		if (scenario_object)
		{
			*position = scenario_object->object.position;
		}
		else
		{
			structure_environment_object *structure_object = get_structure_object_from_environment_object(environment_object);

			if (structure_object)
			{
				*position = structure_object->position;
			}
			else
			{
				structure_bsp *structure = global_structure_bsp_get();

				position->x = structure->world_bounds.x0;
				position->y = structure->world_bounds.y0;
				position->z = structure->world_bounds.z0;
			}
		}
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		scenario_environment_object const *environment_object = (scenario_environment_object const *)element;
		s_scenario_object *scenario_object = get_scenario_object_from_environment_object(environment_object);

		if (scenario_object)
		{
			converter<real_euler_angles3d, game_object_orientation>::get_u_from_t(scenario_object->object.rotation, orientation);
		}
		else
		{
			structure_environment_object *structure_object = get_structure_object_from_environment_object(environment_object);

			if (structure_object)
			{
				converter<real_quaternion, game_object_orientation>::get_u_from_t(structure_object->rotation, orientation);
			}
		}
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return FLAG(0);
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return false;
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		real_point3d position;

		get_position(block, element, &position);

		return game_view->cluster_index_from_point(position) != NONE;
	}
};

/* ---------- globals */

static char const *scenario_environment_object_editing_flag_names[] =
{
	"synchronize objects!",
	"change object type!"
};

flags_definition scenario_environment_object_editing_flags_definition =
{
	NUMBER_OF_SCENARIO_ENVIRONMENT_OBJECT_EDITING_FLAGS,
	scenario_environment_object_editing_flag_names
};

unsigned long global_scenario_environment_object_editing_flags;

boost::shared_ptr<scenario_object_collection_helper> scenario_environment_object_helper(new environment_object_helper);

/* ---------- code */

inline s_scenario_object *get_scenario_object_from_environment_object(scenario_environment_object const *environment_object)
{
	s_scenario_object *scenario_object = NULL;

	if (environment_object->structure_bsp_index == global_structure_bsp_index_get() && environment_object->object_index != NONE)
	{
		tag_block *block = scenario_environment_object_find_object_block(global_scenario_index, environment_object);

		if (block && in_range(environment_object->object_index, 0L, block->count - 1))
		{
			scenario_object = (s_scenario_object *)tag_block_get_element(block, environment_object->object_index);
		}
	}

	return scenario_object;
}

structure_environment_object *get_structure_object_from_environment_object(scenario_environment_object const *environment_object)
{
	structure_environment_object *structure_object = NULL;

	if (environment_object->structure_bsp_index == global_structure_bsp_index_get())
	{
		block_interface_wrapper<structure_environment_object> structure_objects(editor_get_structure_bsp_index(), &global_structure_bsp_get()->environment_objects);
		structure_environment_object *found = std::find_if(structure_objects.begin(), structure_objects.end(), structure_environment_object_compare(environment_object->unique_id));

		structure_object = found != structure_objects.end() ? found : NULL;
	}

	return structure_object;
}

void clean_orphaned_environment_objects(void)
{
	scenario *scenario = global_scenario_get();
	bit_vector locked_types;

	locked_types.resize(NUMBER_OF_OBJECT_TYPES);
	locked_types.clear();

	for (long object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		if (object_type_definition_get((short)object_type)->placement_tag_block_offset != NONE)
		{
			tag_block *block = scenario_get_object_type_scenario_datums(scenario, (short)object_type, NULL);
			bool can_edit = editor_can_edit_block(global_scenario_index, block->definition);
			bit_vector orphaned_objects;

			orphaned_objects.resize(block->count);
			orphaned_objects.clear();

			for (long index = 0; index < block->count; index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element(block, index);

				if ((scenario_object->object.placement_flags & (FLAG(_scenario_object_placement_editor_lock_type_bit) | FLAG(_scenario_object_placement_editor_lock_position_and_rotation_bit))) &&
					scenario_object->object.environment_object_index == NONE)
				{
					orphaned_objects.set_flag(index, true);
				}
			}

			if (orphaned_objects.first_set_flag() != NONE)
			{
				if (can_edit)
				{
					editor_delete_block_elements(global_scenario_index, block, orphaned_objects);
				}
				else
				{
					locked_types.set_flag(object_type, true);
				}
			}
		}
	}

	if (locked_types.first_set_flag() != NONE)
	{
		CString type_names;

		for (long object_type = locked_types.first_set_flag(); object_type != NONE; object_type = locked_types.next_set_flag(object_type))
		{
			type_names += "\t";
			type_names += object_type_get_name((short)object_type);
			type_names += "\n";
		}

		CString message = "The following object types have invalid environment objects that \ncould not be removed (because they were not checked out):\n\n" + type_names;

		MessageBox(NULL, message, "Oops", MB_ICONERROR);
	}
}

bool can_change_object_type(scenario_block_interface<scenario_environment_object> const &environment_objects, bit_vector const &selection, scoped_tag_reference *model, tag_reference *object_definition_reference)
{
	bool result = selection.set_flag_count() != 0;

	if (result)
	{
		scoped_tag_reference selected_model;

		for (long index = selection.first_set_flag(); result && index != NONE; index = selection.next_set_flag(index))
		{
			result = false;

			tag_reference const *definition = NULL;
			scenario_environment_object const *environment_object = environment_objects.get_element(index);
			s_scenario_object *scenario_object = get_scenario_object_from_environment_object(environment_object);

			if (scenario_object)
			{
				if (scenario_object->header.palette_entry_index != NONE)
				{
					tag_block *block = scenario_get_object_type_scenario_palette(global_scenario_get(), environment_object->object_type);

					if (block)
					{
						scenario_block_interface<scenario_object_palette_entry> const palette(*block);

						definition = &palette.get_element(scenario_object->header.palette_entry_index)->reference;
					}
				}
				else
				{
					structure_environment_object *structure_object = get_structure_object_from_environment_object(environment_object);

					if (structure_object)
					{
						definition = &TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->environment_object_palette, structure_object->palette_index, structure_environment_object_palette_entry)->definition;
					}
				}
			}

			scoped_tag_reference object_model;

			if (definition)
			{
				scoped_tag_reference object_tag(*definition);

				if (object_definition_reference)
				{
					tag_reference_set(object_definition_reference, definition->group_tag, definition->name);
				}

				if (object_tag.get_index() != NONE)
				{
					object_model = ((object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_tag.get_index()))->object.model;
				}
			}

			if (selected_model.get_index() != NONE)
			{
				result = selected_model.get_index() == object_model.get_index();
			}
			else if (object_model.get_index() != NONE)
			{
				selected_model = object_model;
				result = true;
			}
		}

		if (result && model)
		{
			*model = selected_model;
		}
	}

	return result;
}

unsigned long valid_enviroment_object_flags(property_view_interface *property_view)
{
	bit_vector const &selection = property_view->get_selected_items();
	scenario_block_interface<scenario_environment_object> environment_objects(global_scenario_get()->environment_objects);

	return can_change_object_type(environment_objects, selection, NULL, NULL) ?
		FLAG(_scenario_environment_object_editing_synchronize_objects_bit) | FLAG(_scenario_environment_object_editing_change_object_type_bit) :
		FLAG(_scenario_environment_object_editing_synchronize_objects_bit);
}

void create_environment_objects(void)
{
	if (environment_object_updater(global_scenario_get(), editor_get_structure_bsp_index(), global_structure_bsp_get()).update())
	{
		clean_orphaned_environment_objects();
	}
}

bool on_scenario_environment_object_flags_update(unsigned long flags, long bit_index, bool value, property_view_interface *property_view)
{
	switch (bit_index)
	{
		case _scenario_environment_object_editing_synchronize_objects_bit:
			create_environment_objects();
			editor_set_modified(global_scenario_index, true);
			global_editor_facade->reset_views(true);
			break;

		case _scenario_environment_object_editing_change_object_type_bit:
		{
			bit_vector const &selection = property_view->get_selected_items();
			scenario_block_interface<scenario_environment_object> environment_objects(global_scenario_get()->environment_objects);
			scoped_tag_reference model;
			tag_reference definition;

			definition.name = (char *)match_malloc(THIS_FILE, 866, 1);
			definition.name[0] = '\0';
			definition.name_length = 0;
			definition.index = NONE;
			definition.group_tag = (unsigned long)NONE;

			if (can_change_object_type(environment_objects, selection, &model, &definition))
			{
				std::vector<unsigned long> group_tags;
				tag_reference_definition reference_definition;

				for (short object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
				{
					object_type_definition *type_definition = object_type_definition_get(object_type);

					if (type_definition->palette_tag_block_offset != NONE)
					{
						group_tags.push_back(type_definition->group_tag);
					}
				}

				group_tags.push_back((unsigned long)NONE);
				reference_definition.flags = 0;
				reference_definition.group_tag = (unsigned long)NONE;
				reference_definition.group_tags = &group_tags[0];

				if (browse_for_tag_reference(reference_definition, &definition))
				{
					scoped_tag_reference object_tag(definition);
					object_definition *object = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_tag.get_index());
					long render_model_index = NONE;
					bool change;

					if (object->object.model.index != NONE)
					{
						s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object->object.model.index);

						render_model_index = tag_loaded_exact(model_definition->render_model.group_tag, model_definition->render_model.name);
					}

					change = render_model_index == model.get_index();

					if (!change)
					{
						CString message;

						message.Format("'%s.%s' does not match the model \n'%s'.\nAre you sure you want to change the types of the selected objects to this?", tag_name_strip_path(definition.name), tag_group_get(definition.group_tag)->name, tag_name_strip_path(tag_get_name(model.get_index())));
						change = MessageBox(NULL, message, "Do you know what you're doing?", MB_YESNO | MB_ICONQUESTION) == IDYES;
					}

					if (change)
					{
						short new_object_type = object_type_from_group_tag(definition.group_tag);
						scenario *scenario = global_scenario_get();
						environment_object_palette_updator updator(scenario, definition);

						if (updator.verify_object_definition() && updator.validate_object_type())
						{
							updator.find_or_add_palette_entry();
						}

						scenario_block_interface<s_scenario_object> new_objects(*scenario_get_object_type_scenario_datums(scenario, new_object_type, NULL));

						if (updator.palette_entry_index != NONE)
						{
							object_tag.keep_loaded();

							for (long index = selection.first_set_flag(); index != NONE; index = selection.next_set_flag(index))
							{
								scenario_environment_object *environment_object = environment_objects.get_element(index);

								if (environment_object->object_type != new_object_type)
								{
									s_scenario_object *scenario_object = get_scenario_object_from_environment_object(environment_object);

									if (scenario_object)
									{
										long new_object_index = new_objects.append();

										if (new_object_index != NONE)
										{
											long old_object_index = environment_object->object_index;
											short old_object_type = environment_object->object_type;

											*new_objects.get_element(new_object_index) = *scenario_object;
											environment_object->object_definition_tag = definition.group_tag;
											environment_object->object_type = new_object_type;
											environment_object->object_index = new_object_index;
											editor_delete_palette_entry(scenario_get_object_type_scenario_datums(scenario, old_object_type, NULL), old_object_index, global_scenario_index);
										}
									}
								}

								if (environment_object->object_type == new_object_type)
								{
									s_scenario_object *scenario_object = get_scenario_object_from_environment_object(environment_object);

									if (scenario_object)
									{
										scenario_object->header.palette_entry_index = (short)updator.palette_entry_index;
									}
								}
							}
						}
					}

					editor_set_modified(global_scenario_index, true);
					global_editor_facade->reset_views(true);
				}
			}

			break;
		}
	}

	return false;
}
