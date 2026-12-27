/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/intermediate_scene/intermediate_scene.h"
#include "tool/geometry/intermediate_scene/intermediate_scene_geometry_munger.h"
#include "tool/geometry/structure_geometry/structure_scene.h"

#include <string.h>

#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\structure_scene.cpp"

/* how the names of the objects of a scene begin */
enum
{
	_object_name_prefix_marker = '#',
	_object_name_prefix_physics = '$',
	_object_name_prefix_poop = '%',
	_object_name_prefix_collision = '@'
};

/* ---------- types */

/* An object of the scene that is an instance of a poop, with the children that belong to it. */
struct structure_poop_object
{
	long group_index;
	long parent_node_index;
	long object_index;
	array_template<long> render_object_instance_indices;
	array_template<long> collision_object_instance_indices;
	array_template<long> physics_object_instance_indices;
};

/* The poop objects with the same definition. */
struct structure_poop_group
{
	array_template<long> poop_object_indices;
};

class structure_scene_builder
{
public:
	structure_scene_builder(intermediate_scene const *scene, structure_scene *structure, intermediate_geometry *geometry, error_report_state *error_state);

	bool process();

private:
	bool process_scene();
	bool build_poops();

	bool object_is_marker(long object_index) const;
	bool object_is_node(long object_index) const;
	bool object_is_collision(long object_index) const;
	bool object_is_physics(long object_index) const;
	bool object_is_poop(long object_index) const;
	bool object_is_environment_object(long object_index) const;
	wchar_t const *strip_node_prefix(wchar_t const *name) const;
	wchar_t const *strip_prefix(wchar_t const *name, wchar_t prefix) const;

	long add_root_node();
	bool process_object(long object_index, long node_index);
	bool process_object_children(long object_index, long node_index);
	bool process_unattached_object(long object_index);
	bool process_unattached_object_children(long object_index);

	long add_poop_object(long object_index, long parent_node_index);
	bool add_poop_child(long object_index, long poop_object_index);
	bool add_poop_children(long object_index, long poop_object_index);
	long get_poop_group_index(long definition_index);
	long get_poop_object_child_count(long poop_object_index);
	long find_defining_poop_object(long group_index);
	long create_poop_definition(long poop_object_index);
	bool create_poop_instances(long group_index, long poop_definition_index);

	intermediate_scene const *scene;
	structure_scene *structure;
	intermediate_scene_geometry_munger munger;
	error_report_state *error_state;
	array_template<long> definition_poop_group_indices;
	array_template<structure_poop_group> poop_groups;
	array_template<structure_poop_object> poop_objects;
};

/* ---------- globals */

static wchar_t const *node_name_prefixes[] =
{
	L"b",
	L"bone",
	L"frame"
};

static wchar_t const *xref_directory_name = L"\\xref\\";

/* ---------- code */

structure_poop_definition::structure_poop_definition()
{
	render_geometry = NULL;
	collision_geometry = NULL;
	physics_geometry = NULL;
}

structure_poop_definition::~structure_poop_definition()
{
	if (render_geometry)
	{
		delete render_geometry;
	}

	if (collision_geometry)
	{
		delete collision_geometry;
	}

	if (physics_geometry)
	{
		delete physics_geometry;
	}
}

bool structure_scene::build(intermediate_scene const *scene, intermediate_geometry *geometry, error_report_state *error_state)
{
	structure_scene_builder scene_munger(scene, this, geometry, error_state);

	return scene_munger.process();
}

structure_scene_builder::structure_scene_builder(intermediate_scene const *scene, structure_scene *structure, intermediate_geometry *geometry, error_report_state *error_state) :
	scene(scene),
	structure(structure),
	munger(scene, geometry),
	error_state(error_state)
{
	definition_poop_group_indices.resize_fill(this->scene->get_definition_count(), NONE);
}

bool structure_scene_builder::process()
{
	bool success = false;

	if (process_scene() && build_poops())
	{
		success = true;
	}

	return success;
}

bool structure_scene_builder::process_scene()
{
	bool success = false;
	long root_node_index = add_root_node();
	long object_index;

	for (object_index = 0; object_index < scene->get_instance_count(); object_index++)
	{
		intermediate_object_instance const *object = scene->get_instance(object_index);

		if (object->parent_instance_index == NONE)
		{
			if ((root_node_index == NONE && process_unattached_object(object_index)) || (root_node_index != NONE && process_object(object_index, root_node_index)))
			{
			}
			else
			{
				break;
			}
		}
	}

	if (object_index >= scene->get_instance_count())
	{
		success = true;
	}

	return success;
}

/* A scene without nodes gets one. */
long structure_scene_builder::add_root_node()
{
	long root_node_index = NONE;
	long object_index;

	for (object_index = 0; object_index < scene->get_instance_count(); object_index++)
	{
		if (object_is_node(object_index))
		{
			break;
		}
	}

	if (object_index >= scene->get_instance_count())
	{
		root_node_index = munger.add_node(global_identity_orientation, L"fake root", NONE);
	}

	return root_node_index;
}

bool structure_scene_builder::process_unattached_object(long object_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);

	if (object_is_node(object_index))
	{
		long node_index = munger.add_object_node(object_index, strip_node_prefix(object->name), NONE);

		if (process_object_children(object_index, node_index))
		{
			success = true;
		}
	}
	else if (object_is_poop(object_index))
	{
		long poop_object_index = add_poop_object(object_index, NONE);

		if (add_poop_children(object_index, poop_object_index))
		{
			success = true;
		}
	}
	else if (process_unattached_object_children(object_index))
	{
		success = true;
	}

	return success;
}

bool structure_scene_builder::process_unattached_object_children(long object_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);
	long index;

	for (index = 0; index < object->child_instance_indices.count; index++)
	{
		long child_object_index = object->child_instance_indices.element(index);

		if (process_unattached_object(child_object_index))
		{
		}
		else
		{
			break;
		}
	}

	if (index >= object->child_instance_indices.count)
	{
		success = true;
	}

	return success;
}

bool structure_scene_builder::process_object(long object_index, long node_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);

	if (object_is_poop(object_index))
	{
		long poop_object_index = add_poop_object(object_index, node_index);

		if (add_poop_children(object_index, poop_object_index))
		{
			success = true;
		}
	}
	else
	{
		if (object_is_node(object_index))
		{
			node_index = munger.add_object_node(object_index, strip_node_prefix(object->name), node_index);
		}
		else if (object_is_marker(object_index))
		{
			munger.add_marker(object_index, strip_prefix(object->name, _object_name_prefix_marker), node_index);
		}
		else if (object_is_collision(object_index) || object_is_physics(object_index))
		{
			error(_error_silent, c_string_resource(3777).c_str(), c_string_converter(object->name).get_wide());
		}
		else if (object_is_environment_object(object_index))
		{
			munger.add_instance(object_index, object->name);
		}
		else
		{
			munger.add_object(object_index, object->name, node_index, true);
		}

		if (process_object_children(object_index, node_index))
		{
			success = true;
		}
	}

	return success;
}

bool structure_scene_builder::process_object_children(long object_index, long node_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);
	long index;

	for (index = 0; index < object->child_instance_indices.count; index++)
	{
		long child_object_index = object->child_instance_indices.element(index);

		if (process_object(child_object_index, node_index))
		{
		}
		else
		{
			break;
		}
	}

	if (index >= object->child_instance_indices.count)
	{
		success = true;
	}

	return success;
}

bool structure_scene_builder::add_poop_child(long object_index, long poop_object_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);
	structure_poop_object *poop_object = poop_objects.get_element(poop_object_index);

	if (object_is_marker(object_index))
	{
		poop_object->render_object_instance_indices.new_element() = object_index;
		success = true;
	}
	else if (object_is_collision(object_index))
	{
		poop_object->collision_object_instance_indices.new_element() = object_index;
		success = true;
	}
	else if (object_is_physics(object_index))
	{
		poop_object->physics_object_instance_indices.new_element() = object_index;
		success = true;
	}
	else
	{
		error(_error_silent, c_string_resource(3778).c_str(), c_string_converter(object->name).get_wide());
	}

	return success;
}

bool structure_scene_builder::add_poop_children(long object_index, long poop_object_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);
	long index;

	for (index = 0; index < object->child_instance_indices.count; index++)
	{
		long child_object_index = object->child_instance_indices.element(index);

		if (add_poop_child(child_object_index, poop_object_index))
		{
		}
		else
		{
			break;
		}
	}

	if (index >= object->child_instance_indices.count)
	{
		success = true;
	}

	return success;
}

long structure_scene_builder::add_poop_object(long object_index, long parent_node_index)
{
	long poop_object_index = poop_objects.new_element_index();
	structure_poop_object *poop_object = poop_objects.get_element(poop_object_index);
	long group_index = get_poop_group_index(scene->get_instance(object_index)->definition_index);
	structure_poop_group *group = poop_groups.get_element(group_index);

	poop_object->group_index = group_index;
	poop_object->parent_node_index = parent_node_index;
	poop_object->object_index = object_index;
	poop_object->render_object_instance_indices.new_element() = object_index;
	group->poop_object_indices.new_element() = poop_object_index;

	return poop_object_index;
}

long structure_scene_builder::get_poop_group_index(long definition_index)
{
	long group_index = definition_poop_group_indices.element(definition_index);

	if (group_index == NONE)
	{
		group_index = poop_groups.new_element_index();
		definition_poop_group_indices.element(definition_index) = group_index;
	}

	return group_index;
}

bool structure_scene_builder::build_poops()
{
	bool success = false;
	long group_index;

	for (group_index = 0; group_index < poop_groups.count; group_index++)
	{
		long poop_object_index = find_defining_poop_object(group_index);

		if (poop_object_index != NONE)
		{
			long poop_definition_index = create_poop_definition(poop_object_index);

			if (poop_definition_index != NONE && create_poop_instances(group_index, poop_definition_index))
			{
			}
			else
			{
				break;
			}
		}
	}

	if (group_index >= poop_groups.count)
	{
		success = true;
	}

	return success;
}

/* The poop object with the most children defines the poop. */
long structure_scene_builder::find_defining_poop_object(long group_index)
{
	bool instance_found = false;
	long defining_poop_object_index = NONE;
	long maximum_child_count = 0;
	array_template<long> defining_poop_instance_indices;
	structure_poop_group const &group = poop_groups.element(group_index);
	long index;

	for (index = 0; index < group.poop_object_indices.count; index++)
	{
		long poop_object_index = group.poop_object_indices.element(index);
		long child_count = get_poop_object_child_count(poop_object_index);

		if (poop_objects.element(poop_object_index).parent_node_index != NONE)
		{
			instance_found = true;
		}

		if (child_count > 0)
		{
			if (maximum_child_count < child_count)
			{
				defining_poop_object_index = poop_object_index;
				maximum_child_count = child_count;
			}

			defining_poop_instance_indices.new_element() = poop_object_index;
		}
	}

	if (defining_poop_object_index == NONE)
	{
		defining_poop_object_index = group.poop_object_indices.element(0);
	}

	if (defining_poop_instance_indices.count > 1)
	{
		long defining_index;

		error(_error_silent, c_string_resource(3779).c_str());
		for (defining_index = 0; defining_index < defining_poop_instance_indices.count; defining_index++)
		{
			structure_poop_object const &poop_object = poop_objects.element(defining_poop_instance_indices.element(defining_index));
			intermediate_object_instance const *object = scene->get_instance(poop_object.object_index);

			error(_error_silent, c_string_resource(3780).c_str(), c_string_converter(object->name).get_wide());
		}
	}

	return instance_found ? defining_poop_object_index : NONE;
}

long structure_scene_builder::get_poop_object_child_count(long poop_object_index)
{
	structure_poop_object const &poop_object = poop_objects.element(poop_object_index);

	return poop_object.render_object_instance_indices.count - 1 + poop_object.collision_object_instance_indices.count + poop_object.physics_object_instance_indices.count;
}

long structure_scene_builder::create_poop_definition(long poop_object_index)
{
	long poop_definition_index = structure->poop_definitions.new_element_index();
	structure_poop_definition *poop_definition = structure->poop_definitions.get_element(poop_definition_index);
	structure_poop_object const *defining_poop_instance = poop_objects.get_element(poop_object_index);
	intermediate_object_instance const *object = scene->get_instance(defining_poop_instance->object_index);

	csstrnzcpy(poop_definition->name, strip_prefix(object->name, _object_name_prefix_poop), NUMBEROF(poop_definition->name));
	poop_definition->orientation = object->geometry_world_relative_orientation;

	match_assert(THIS_FILE, 592, defining_poop_instance->render_object_instance_indices.count>0);
	poop_definition->render_geometry = new intermediate_geometry(error_state, 0);
	if (poop_definition->render_geometry)
	{
		intermediate_scene_geometry_munger render_geometry_munger(scene, poop_definition->render_geometry);
		long node_index = render_geometry_munger.add_node(&object->object_world_relative_orientation, strip_prefix(object->name, _object_name_prefix_poop), NONE);
		long index;

		for (index = 0; index < defining_poop_instance->render_object_instance_indices.count; index++)
		{
			long object_index = defining_poop_instance->render_object_instance_indices.element(index);
			intermediate_object_instance const *child_object = scene->get_instance(object_index);

			if (object_is_marker(object_index))
			{
				render_geometry_munger.add_marker(object_index, strip_prefix(child_object->name, _object_name_prefix_marker), node_index);
			}
			else
			{
				render_geometry_munger.add_object(object_index, strip_prefix(child_object->name, _object_name_prefix_poop), node_index, true);
			}
		}
	}

	if (defining_poop_instance->collision_object_instance_indices.count > 0)
	{
		poop_definition->collision_geometry = new intermediate_geometry(error_state, 0);
		if (poop_definition->collision_geometry)
		{
			intermediate_scene_geometry_munger collision_geometry_munger(scene, poop_definition->collision_geometry);
			long node_index = collision_geometry_munger.add_node(&object->object_world_relative_orientation, strip_prefix(object->name, _object_name_prefix_poop), NONE);
			long index;

			for (index = 0; index < defining_poop_instance->collision_object_instance_indices.count; index++)
			{
				long object_index = defining_poop_instance->collision_object_instance_indices.element(index);
				intermediate_object_instance const *child_object = scene->get_instance(object_index);

				collision_geometry_munger.add_object(object_index, strip_prefix(child_object->name, _object_name_prefix_collision), node_index, true);
			}
		}
	}

	if (defining_poop_instance->physics_object_instance_indices.count > 0)
	{
		poop_definition->physics_geometry = new intermediate_geometry(error_state, 0);
		if (poop_definition->physics_geometry)
		{
			intermediate_scene_geometry_munger physics_geometry_munger(scene, poop_definition->physics_geometry);
			long node_index = physics_geometry_munger.add_node(&object->object_world_relative_orientation, strip_prefix(object->name, _object_name_prefix_poop), NONE);
			long index;

			for (index = 0; index < defining_poop_instance->physics_object_instance_indices.count; index++)
			{
				long object_index = defining_poop_instance->physics_object_instance_indices.element(index);
				intermediate_object_instance const *child_object = scene->get_instance(object_index);

				physics_geometry_munger.add_object(object_index, strip_prefix(child_object->name, _object_name_prefix_physics), node_index, true);
			}
		}
	}

	return poop_definition_index;
}

/* Objects without a node only define a poop. */
bool structure_scene_builder::create_poop_instances(long group_index, long poop_definition_index)
{
	structure_poop_group const *group = poop_groups.get_element(group_index);
	long index;

	for (index = 0; index < group->poop_object_indices.count; index++)
	{
		long poop_object_index = group->poop_object_indices.element(index);
		structure_poop_object const *poop_object = poop_objects.get_element(poop_object_index);

		if (poop_object->parent_node_index != NONE)
		{
			intermediate_object_instance const *object = scene->get_instance(poop_object->object_index);
			structure_poop_instance *poop_instance = structure->poop_instances.get_new_element();
			wchar_t const *name = strip_prefix(object->name, _object_name_prefix_poop);
			long pathfinding_policy = _structure_poop_pathfinding_policy_cutout;
			long lightmapping_policy = _structure_poop_lightmapping_policy_by_size;
			bool done = false;
			bool not_in_lightprobes = false;

			while (!done)
			{
				done = true;

				if (*name == L'^')
				{
					not_in_lightprobes = true;
					name++;
					done = false;
				}

				if (*name == L'+' || *name == L'-')
				{
					pathfinding_policy = *name == L'+' ? _structure_poop_pathfinding_policy_static : _structure_poop_pathfinding_policy_none;
					name++;
					done = false;
				}

				if (*name == L'?' || *name == L'!')
				{
					lightmapping_policy = *name == L'?' ? _structure_poop_lightmapping_policy_per_vertex : _structure_poop_lightmapping_policy_per_pixel;
					name++;
					done = false;
				}
			}

			csstrnzcpy(poop_instance->name, name, NUMBEROF(poop_instance->name));
			poop_instance->definition_index = poop_definition_index;
			poop_instance->pathfinding_policy = pathfinding_policy;
			poop_instance->lightmapping_policy = lightmapping_policy;
			poop_instance->orientation = object->geometry_world_relative_orientation;
			poop_instance->not_in_lightprobes = not_in_lightprobes;
		}
	}

	return true;
}

bool structure_scene_builder::object_is_node(long object_index) const
{
	intermediate_object_instance const *object = scene->get_instance(object_index);

	for (long prefix_index = 0; prefix_index < NUMBEROF(node_name_prefixes); prefix_index++)
	{
		wchar_t const *prefix = node_name_prefixes[prefix_index];
		long prefix_length = wcslen(node_name_prefixes[prefix_index]);

		if (wcsncmp(object->name, prefix, prefix_length) == 0 && (object->name[prefix_length] == ' ' || object->name[prefix_length] == '_'))
		{
			return true;
		}
	}

	return false;
}

bool structure_scene_builder::object_is_marker(long object_index) const
{
	return scene->get_instance(object_index)->name[0] == _object_name_prefix_marker;
}

bool structure_scene_builder::object_is_poop(long object_index) const
{
	intermediate_object_instance const *object = scene->get_instance(object_index);

	return object->name[0] == _object_name_prefix_poop && object->type == _intermediate_object_type_mesh;
}

bool structure_scene_builder::object_is_collision(long object_index) const
{
	intermediate_object_instance const *object = scene->get_instance(object_index);

	return object->name[0] == _object_name_prefix_collision && object->type == _intermediate_object_type_mesh;
}

bool structure_scene_builder::object_is_physics(long object_index) const
{
	intermediate_object_instance const *object = scene->get_instance(object_index);

	return object->name[0] == _object_name_prefix_physics && object->type != _intermediate_object_type_node;
}

/* An xref that does not lie in an xref directory. */
bool structure_scene_builder::object_is_environment_object(long object_index) const
{
	bool environment_object = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);

	if (object->definition_index != NONE)
	{
		intermediate_object_definition const *definition = scene->get_definition(object->definition_index);

		if (definition->remote_reference_path[0] != '\0' && !wcsstr(definition->remote_reference_path, xref_directory_name))
		{
			environment_object = true;
		}
	}

	return environment_object;
}

wchar_t const *structure_scene_builder::strip_node_prefix(wchar_t const *name) const
{
	for (long prefix_index = 0; prefix_index < NUMBEROF(node_name_prefixes); prefix_index++)
	{
		wchar_t const *prefix = node_name_prefixes[prefix_index];
		long prefix_length = wcslen(prefix);

		if (wcsncmp(name, prefix, prefix_length) == 0 && (name[prefix_length] == ' ' || name[prefix_length] == '_'))
		{
			return name + prefix_length + 1;
		}
	}

	return name;
}

wchar_t const *structure_scene_builder::strip_prefix(wchar_t const *name, wchar_t prefix) const
{
	if (*name == prefix)
	{
		name++;
	}

	return name;
}
