/* ---------- headers */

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

	bool process_scene();
	bool build_poops();

private:
	bool object_is_node(long object_index) const;
	bool object_is_collision(long object_index) const;
	bool object_is_physics(long object_index) const;
	bool object_is_poop(long object_index) const;
	bool object_is_environment_object(long object_index) const;
	char const *strip_node_prefix(char const *name) const;

	long add_root_node();
	bool process_object(long object_index, long node_index);
	bool process_object_children(long object_index, long node_index);
	bool process_unattached_object(long object_index);
	bool process_unattached_object_children(long object_index);

	long add_poop_object(long object_index, long parent_node_index);
	bool add_poop_child(long object_index, long poop_object_index);
	bool add_poop_children(long object_index, long poop_object_index);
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

static char const *node_name_prefixes[] =
{
	"b",
	"bone",
	"frame"
};

static char const *xref_directory_name = "\\xref\\";

/* ---------- code */

static inline char const *strip_prefix(char const *name, char prefix)
{
	if (*name == prefix)
	{
		name++;
	}

	return name;
}

structure_poop_definition::structure_poop_definition()
{
	render_geometry = NULL;
	collision_geometry = NULL;
	physics_geometry = NULL;
}

structure_poop_definition::~structure_poop_definition()
{
	delete render_geometry;
	delete collision_geometry;
	delete physics_geometry;
}

bool structure_scene::build(intermediate_scene const *scene, intermediate_geometry *geometry, error_report_state *error_state)
{
	structure_scene_builder scene_munger(scene, this, geometry, error_state);

	return scene_munger.process_scene() && scene_munger.build_poops();
}

structure_scene_builder::structure_scene_builder(intermediate_scene const *scene, structure_scene *structure, intermediate_geometry *geometry, error_report_state *error_state) :
	scene(scene),
	structure(structure),
	munger(scene, geometry),
	error_state(error_state)
{
	definition_poop_group_indices.resize_fill(this->scene->get_definition_count(), NONE);
}

bool structure_scene_builder::process_scene()
{
	bool success = false;
	long root_node_index = add_root_node();
	long object_index;

	for (object_index = 0; object_index < scene->get_instance_count(); object_index++)
	{
		if (scene->get_instance(object_index)->parent_instance_index == NONE)
		{
			bool processed;

			if (root_node_index == NONE)
			{
				processed = process_unattached_object(object_index);
			}
			else
			{
				processed = process_object(object_index, root_node_index);
			}

			if (!processed)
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
		root_node_index = munger.add_node(global_identity_orientation, "fake root", NONE);
	}

	return root_node_index;
}

bool structure_scene_builder::process_unattached_object(long object_index)
{
	char const *name = scene->get_instance(object_index)->name;

	if (object_is_node(object_index))
	{
		long node_index = munger.add_object_node(object_index, strip_node_prefix(name), NONE);

		if (process_object_children(object_index, node_index))
		{
			return true;
		}
	}
	else if (object_is_poop(object_index))
	{
		long poop_object_index = add_poop_object(object_index, NONE);

		if (add_poop_children(object_index, poop_object_index))
		{
			return true;
		}
	}
	else if (process_unattached_object_children(object_index))
	{
		return true;
	}

	return false;
}

bool structure_scene_builder::process_unattached_object_children(long object_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);
	long index;

	for (index = 0; index < object->child_instance_indices.count; index++)
	{
		long child_object_index = object->child_instance_indices.element(index);

		if (!process_unattached_object(child_object_index))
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
	char const *name = scene->get_instance(object_index)->name;

	if (object_is_poop(object_index))
	{
		long poop_object_index = add_poop_object(object_index, node_index);

		if (add_poop_children(object_index, poop_object_index))
		{
			return true;
		}
	}
	else
	{
		if (object_is_node(object_index))
		{
			node_index = munger.add_object_node(object_index, strip_node_prefix(name), node_index);
		}
		else if (scene->get_instance(object_index)->name[0] == _object_name_prefix_marker)
		{
			munger.add_marker(object_index, strip_prefix(name, _object_name_prefix_marker), node_index);
		}
		else if (object_is_collision(object_index) || object_is_physics(object_index))
		{
			error(_error_silent, "### WARNING ignored '%s' because it's not the child of a poop", name);
		}
		else if (object_is_environment_object(object_index))
		{
			munger.add_instance(object_index, name);
		}
		else
		{
			munger.add_object(object_index, name, node_index, true);
		}

		if (process_object_children(object_index, node_index))
		{
			return true;
		}
	}

	return false;
}

bool structure_scene_builder::process_object_children(long object_index, long node_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);
	long index;

	for (index = 0; index < object->child_instance_indices.count; index++)
	{
		long child_object_index = object->child_instance_indices.element(index);

		if (!process_object(child_object_index, node_index))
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
	long definition_index = scene->get_instance(object_index)->definition_index;
	long group_index = definition_poop_group_indices.element(definition_index);
	structure_poop_group *group;

	if (group_index == NONE)
	{
		group_index = poop_groups.new_element_index();
		definition_poop_group_indices.element(definition_index) = group_index;
	}

	group = poop_groups.get_element(group_index);
	poop_object->group_index = group_index;
	poop_object->parent_node_index = parent_node_index;
	poop_object->object_index = object_index;
	poop_object->render_object_instance_indices.new_element() = object_index;
	group->poop_object_indices.new_element() = poop_object_index;

	return poop_object_index;
}

bool structure_scene_builder::add_poop_children(long object_index, long poop_object_index)
{
	bool success = false;
	intermediate_object_instance const *object = scene->get_instance(object_index);
	long index;

	for (index = 0; index < object->child_instance_indices.count; index++)
	{
		long child_object_index = object->child_instance_indices.element(index);

		if (!add_poop_child(child_object_index, poop_object_index))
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
	char const *name = scene->get_instance(object_index)->name;
	structure_poop_object *poop_object = poop_objects.get_element(poop_object_index);

	if (scene->get_instance(object_index)->name[0] == _object_name_prefix_marker)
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
		error(_error_silent, "### WARNING ignored '%s' because it's the child of a poop but not a marker, collision geometry, or physics geometry", name);
	}

	return success;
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

			if (poop_definition_index == NONE || !create_poop_instances(group_index, poop_definition_index))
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
	structure_poop_group const *group = poop_groups.get_element(group_index);
	long index;

	for (index = 0; index < group->poop_object_indices.count; index++)
	{
		long poop_object_index = group->poop_object_indices.element(index);
		structure_poop_object const *poop_object = poop_objects.get_element(poop_object_index);
		long child_count = poop_object->render_object_instance_indices.count + poop_object->collision_object_instance_indices.count + poop_object->physics_object_instance_indices.count - 1;

		if (poop_objects.get_element(poop_object_index)->parent_node_index != NONE)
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
		defining_poop_object_index = group->poop_object_indices.element(0);
	}

	if (defining_poop_instance_indices.count > 1)
	{
		error(_error_silent, "### WARNING found multiple defining poop instances:");
		for (index = 0; index < defining_poop_instance_indices.count; index++)
		{
			error(_error_silent, "\t'%s'", scene->get_instance(poop_objects.get_element(defining_poop_instance_indices.element(index))->object_index)->name);
		}
	}

	return instance_found ? defining_poop_object_index : NONE;
}

long structure_scene_builder::create_poop_definition(long poop_object_index)
{
	long poop_definition_index = structure->poop_definitions.new_element_index();
	structure_poop_definition *poop_definition = structure->poop_definitions.get_element(poop_definition_index);
	structure_poop_object const *defining_poop_instance = poop_objects.get_element(poop_object_index);
	intermediate_object_instance const *object = scene->get_instance(defining_poop_instance->object_index);
	long index;

	csstrnzcpy(poop_definition->name, strip_prefix(object->name, _object_name_prefix_poop), sizeof(poop_definition->name));
	poop_definition->orientation = object->geometry_world_relative_orientation;

	match_vassert(THIS_FILE, 586, defining_poop_instance->render_object_instance_indices.count > 0, "defining_poop_instance->render_object_instance_indices.count>0");
	poop_definition->render_geometry = new intermediate_geometry(error_state, 0);
	if (poop_definition->render_geometry)
	{
		intermediate_scene_geometry_munger render_geometry_munger(scene, poop_definition->render_geometry);
		long node_index = render_geometry_munger.add_node(&object->object_world_relative_orientation, strip_prefix(object->name, _object_name_prefix_poop), NONE);

		for (index = 0; index < defining_poop_instance->render_object_instance_indices.count; index++)
		{
			long object_index = defining_poop_instance->render_object_instance_indices.element(index);
			char const *name = scene->get_instance(object_index)->name;

			if (scene->get_instance(object_index)->name[0] == _object_name_prefix_marker)
			{
				render_geometry_munger.add_marker(object_index, strip_prefix(name, _object_name_prefix_marker), node_index);
			}
			else
			{
				render_geometry_munger.add_object(object_index, strip_prefix(name, _object_name_prefix_poop), node_index, true);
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

			for (index = 0; index < defining_poop_instance->collision_object_instance_indices.count; index++)
			{
				long object_index = defining_poop_instance->collision_object_instance_indices.element(index);
				char const *name = scene->get_instance(object_index)->name;

				collision_geometry_munger.add_object(object_index, strip_prefix(name, _object_name_prefix_collision), node_index, true);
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

			for (index = 0; index < defining_poop_instance->physics_object_instance_indices.count; index++)
			{
				long object_index = defining_poop_instance->physics_object_instance_indices.element(index);
				char const *name = scene->get_instance(object_index)->name;

				physics_geometry_munger.add_object(object_index, strip_prefix(name, _object_name_prefix_physics), node_index, true);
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
		structure_poop_object const *poop_object = poop_objects.get_element(group->poop_object_indices.element(index));

		if (poop_object->parent_node_index != NONE)
		{
			intermediate_object_instance const *object = scene->get_instance(poop_object->object_index);
			structure_poop_instance *poop_instance = structure->poop_instances.get_new_element();
			char const *name = strip_prefix(object->name, _object_name_prefix_poop);
			long pathfinding_policy = _structure_poop_pathfinding_policy_cutout;
			long lightmapping_policy = _structure_poop_lightmapping_policy_by_size;
			bool not_in_lightprobes = false;
			bool done;

			do
			{
				done = true;

				if (*name == '^')
				{
					not_in_lightprobes = true;
					name++;
					done = false;
				}

				if (*name == '+' || *name == '-')
				{
					pathfinding_policy = *name == '+' ? _structure_poop_pathfinding_policy_static : _structure_poop_pathfinding_policy_none;
					name++;
					done = false;
				}

				if (*name == '?' || *name == '!')
				{
					lightmapping_policy = *name == '?' ? _structure_poop_lightmapping_policy_per_vertex : _structure_poop_lightmapping_policy_per_pixel;
					name++;
					done = false;
				}
			} while (!done);

			csstrnzcpy(poop_instance->name, name, sizeof(poop_instance->name));
			poop_instance->pathfinding_policy = pathfinding_policy;
			poop_instance->lightmapping_policy = lightmapping_policy;
			poop_instance->definition_index = poop_definition_index;
			poop_instance->orientation = object->geometry_world_relative_orientation;
			poop_instance->not_in_lightprobes = not_in_lightprobes;
		}
	}

	return true;
}

bool structure_scene_builder::object_is_node(long object_index) const
{
	char const *name = scene->get_instance(object_index)->name;

	for (long prefix_index = 0; prefix_index < NUMBEROF(node_name_prefixes); prefix_index++)
	{
		char const *prefix = node_name_prefixes[prefix_index];
		long prefix_length = strlen(prefix);

		if (strncmp(name, prefix, prefix_length) == 0 && (name[prefix_length] == ' ' || name[prefix_length] == '_'))
		{
			return true;
		}
	}

	return false;
}

char const *structure_scene_builder::strip_node_prefix(char const *name) const
{
	for (long prefix_index = 0; prefix_index < NUMBEROF(node_name_prefixes); prefix_index++)
	{
		char const *prefix = node_name_prefixes[prefix_index];
		long prefix_length = strlen(prefix);

		if (strncmp(name, prefix, prefix_length) == 0 && (name[prefix_length] == ' ' || name[prefix_length] == '_'))
		{
			return name + prefix_length + 1;
		}
	}

	return name;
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
	long definition_index = scene->get_instance(object_index)->definition_index;

	if (definition_index != NONE)
	{
		char const *xref_path = scene->get_definition(definition_index)->remote_reference_path;

		if (xref_path[0] != '\0')
		{
			if (!strstr(xref_path, xref_directory_name))
			{
				environment_object = true;
			}
		}
	}

	return environment_object;
}
