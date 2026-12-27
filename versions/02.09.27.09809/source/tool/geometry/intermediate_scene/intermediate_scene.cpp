/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tool/geometry/intermediate_scene/intermediate_scene.h"
#include "tool/string_parser.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\intermediate_scene\\intermediate_scene.cpp"

#define INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS 0.01f

/* ---------- macros */

#define strnlen csstrnlen

#define realquaternioncmp(a, b) (realcmp((a)->w, (b)->w) && realcmp((a)->v.i, (b)->v.i) && realcmp((a)->v.j, (b)->v.j) && realcmp((a)->v.k, (b)->v.k))
#define realorientationcmp(a, b) (realquaternioncmp(&(a)->rotation, &(b)->rotation) && realpoint3dcmp(&(a)->translation, &(b)->translation) && realcmp((a)->scale, (b)->scale))

/* ---------- types */

/* Reads a scene; where the values come from is up to the derived class. */
class c_intermediate_scene_builder
{
public:
	c_intermediate_scene_builder(intermediate_scene *scene) :
		scene(scene)
	{
	}

	bool parse();

protected:
	virtual bool get_string(char *result, long size, char const *name) = 0;
	virtual bool get_real(real *result, char const *name) = 0;
	virtual bool get_long(long *result, char const *name) = 0;

	intermediate_scene *scene;

private:
	bool parse_version();
	bool parse_string(char *string, char const *name);
	bool parse_quaternion(real_quaternion *quaternion, char const *name);
	__declspec(noinline) bool parse_vector3d(real_vector3d *vector, bool normal, char const *name);
	bool parse_point3d(real_point3d *point, char const *name);
	bool parse_point2d(real_point2d *point, char const *name);
	bool parse_real(real *value, char const *name);
	bool parse_count(long *count, char const *name);
	bool parse_index(long *index, long count, bool allow_none, char const *name);
	bool parse_orientation(real_orientation *orientation, char const *object_name, char const *name);

	bool parse_materials();
	bool parse_material(intermediate_scene_material *material);
	bool parse_definitions();
	bool parse_definition(intermediate_object_reference *reference);
	bool parse_object_definition(intermediate_object_definition *definition, long type);
	bool parse_sphere_definition(intermediate_sphere_definition *definition);
	bool parse_pill_definition(intermediate_pill_definition *definition);
	bool parse_box_definition(intermediate_box_definition *definition);
	bool parse_mesh_definition(intermediate_mesh_definition *definition);
	bool parse_mesh_vertices(intermediate_mesh_definition *definition);
	bool parse_mesh_vertex_nodes(intermediate_mesh_vertex *vertex);
	bool parse_mesh_vertex_texcoords(intermediate_mesh_vertex *vertex);
	bool parse_mesh_triangles(intermediate_mesh_definition *definition);
	bool parse_instances();
	bool parse_instance(intermediate_object_reference *reference);
	bool parse_object_instance(intermediate_object_instance *instance, long type, long definition_index);
	bool parse_mesh_instance(intermediate_mesh_instance *instance, long definition_index);

	bool connect_definitions();
	bool connect_children();
	bool compute_orientations();
	void compute_child_orientations(long instance_index);
};

class c_intermediate_scene_carpenter : public c_intermediate_scene_builder
{
public:
	__declspec(noinline) c_intermediate_scene_carpenter(intermediate_scene *scene, long size, char *text);

protected:
	virtual bool get_string(char *result, long size, char const *name);
	virtual bool get_real(real *result, char const *name);
	virtual bool get_long(long *result, char const *name);

private:
	void report_error(char const *name);

	c_string_parser parser;
};

/* ---------- code */

intermediate_scene::intermediate_scene()
{
	version = NONE;
	csmemset(source_name, 0, sizeof(source_name));
	csmemset(source_version, 0, sizeof(source_version));
	csmemset(owner_user, 0, sizeof(owner_user));
	csmemset(owner_machine, 0, sizeof(owner_machine));
}

bool intermediate_scene::parse(s_file_reference const *file)
{
	bool success = false;
	char path[256];
	unsigned long size;
	char *text;

	file_reference_get_path(file, path);

	text = (char *)file_read_into_memory_with_null_padding((s_file_reference *)file, &size, 1);
	if (text)
	{
		if (parse_text(size, text))
		{
			success = true;
		}
		else
		{
			error(_error_log, "couldn't parse file '%s'", path);
		}

		match_free(THIS_FILE, 137, text);
	}
	else
	{
		error(_error_log, "couldn't read file '%s' into memory", path);
	}

	return success;
}

__declspec(noinline) bool intermediate_scene::parse_text(long size, char *text)
{
	c_intermediate_scene_carpenter parser(this, size, text);

	return parser.parse();
}

/* Moves the scales of all orientations into the definitions: a definition is copied for each scale it is used with. */
void intermediate_scene::remove_scales()
{
	long definition_count = get_definition_count();
	long definition_index;
	long instance_index;

	for (definition_index = 0; definition_index < definition_count; definition_index++)
	{
		intermediate_object_definition *definition = get_definition(definition_index);
		array_template<real> scales;
		array_template<long> scaled_definition_indices;
		long index;

		for (index = 0; index < definition->instance_indices.count; index++)
		{
			long scaled_instance_index = definition->instance_indices.element(index);
			intermediate_object_instance *instance = get_instance(scaled_instance_index);

			if (!realcmp(instance->geometry_world_relative_orientation.scale, 1.0f))
			{
				if (instance->definition_index != NONE)
				{
					long scale_index;

					for (scale_index = 0; scale_index < scales.count; scale_index++)
					{
						if (realcmp(scales.element(scale_index), instance->geometry_world_relative_orientation.scale))
						{
							break;
						}
					}

					if (scale_index >= scales.count)
					{
						scales.new_element() = instance->geometry_world_relative_orientation.scale;
						scaled_definition_indices.new_element() = create_scaled_definition(definition_index, instance->geometry_world_relative_orientation.scale);
						definition = get_definition(definition_index);
					}

					instance->definition_index = scaled_definition_indices.element(scale_index);
					definition->instance_indices.delete_element(index);
					index--;
					get_definition(instance->definition_index)->instance_indices.new_element() = scaled_instance_index;
				}

				instance->geometry_object_relative_orientation.scale /= instance->geometry_world_relative_orientation.scale;
				instance->geometry_world_relative_orientation.scale = 1.0f;
			}
		}
	}

	for (instance_index = 0; instance_index < get_instance_count(); instance_index++)
	{
		intermediate_object_instance *instance = get_instance(instance_index);

		if (!realcmp(instance->object_world_relative_orientation.scale, 1.0f))
		{
			long index;

			for (index = 0; index < instance->child_instance_indices.count; index++)
			{
				intermediate_object_instance *child = get_instance(instance->child_instance_indices.element(index));

				child->object_parent_relative_orientation.scale *= instance->object_world_relative_orientation.scale;
				scale_vector3d((real_vector3d *)&child->object_parent_relative_orientation.translation, instance->object_world_relative_orientation.scale,
					(real_vector3d *)&child->object_parent_relative_orientation.translation);
			}

			instance->geometry_object_relative_orientation.scale *= instance->object_world_relative_orientation.scale;
			scale_vector3d((real_vector3d *)&instance->geometry_object_relative_orientation.translation, instance->object_world_relative_orientation.scale,
				(real_vector3d *)&instance->geometry_object_relative_orientation.translation);
			instance->object_parent_relative_orientation.scale /= instance->object_world_relative_orientation.scale;
			instance->object_world_relative_orientation.scale = 1.0f;
		}
	}

	assert_valid();

	for (instance_index = 0; instance_index < get_instance_count(); instance_index++)
	{
		intermediate_object_instance const *instance = get_instance(instance_index);

		match_assert(THIS_FILE, 258, realcmp(instance->object_parent_relative_orientation.scale, 1.0f));
		match_assert(THIS_FILE, 259, realcmp(instance->object_world_relative_orientation.scale, 1.0f));

		if (instance->parent_instance_index != NONE)
		{
			intermediate_object_instance const *parent = get_instance(instance->parent_instance_index);
			real_orientation computed_object_world_relative_orientation;

			orientations_multiply(&parent->object_world_relative_orientation, &instance->object_parent_relative_orientation, &computed_object_world_relative_orientation);
			match_assert(THIS_FILE, 267, realorientationcmp(&instance->object_world_relative_orientation, &computed_object_world_relative_orientation));
		}

		if (instance->definition_index != NONE)
		{
			real_orientation computed_geometry_world_relative_orientation;

			match_assert(THIS_FILE, 274, realcmp(instance->geometry_object_relative_orientation.scale, 1.0f));
			match_assert(THIS_FILE, 275, realcmp(instance->geometry_world_relative_orientation.scale, 1.0f));

			orientations_multiply(&instance->object_world_relative_orientation, &instance->geometry_object_relative_orientation, &computed_geometry_world_relative_orientation);
			match_assert(THIS_FILE, 278, realorientationcmp(&instance->geometry_world_relative_orientation, &computed_geometry_world_relative_orientation));
		}
	}
}

/* The copy has no instances yet. */
long intermediate_scene::create_scaled_definition(long definition_index, real scale)
{
	long scaled_definition_index = definition_references.new_element_index();
	intermediate_object_reference const *reference = definition_references.get_element(definition_index);
	intermediate_object_reference *scaled_reference = definition_references.get_element(scaled_definition_index);

	switch (reference->type)
	{
		case _intermediate_object_type_node:
			match_vassert(THIS_FILE, 298, false, "nodes are instance only");
			break;

		case _intermediate_object_type_sphere:
		{
			long index = sphere_definitions.new_element_index();
			intermediate_sphere_definition *scaled_definition = sphere_definitions.get_element(index);
			intermediate_sphere_definition const *definition = get_sphere_definition(get_definition(definition_index));

			scaled_reference->type = _intermediate_object_type_sphere;
			scaled_reference->index = index;

			scaled_definition->type = _intermediate_object_type_sphere;
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, sizeof(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, sizeof(scaled_definition->remote_reference_name));
			scaled_definition->radius = scale * definition->radius;
			scaled_definition->material_index = definition->material_index;
			break;
		}

		case _intermediate_object_type_pill:
		{
			long index = pill_definitions.new_element_index();
			intermediate_pill_definition *scaled_definition = pill_definitions.get_element(index);
			intermediate_pill_definition const *definition = get_pill_definition(get_definition(definition_index));

			scaled_reference->type = _intermediate_object_type_pill;
			scaled_reference->index = index;

			scaled_definition->type = _intermediate_object_type_pill;
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, sizeof(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, sizeof(scaled_definition->remote_reference_name));
			scaled_definition->height = scale * definition->height;
			scaled_definition->radius = scale * definition->radius;
			scaled_definition->material_index = definition->material_index;
			break;
		}

		case _intermediate_object_type_box:
		{
			long index = box_definitions.new_element_index();
			intermediate_box_definition *scaled_definition = box_definitions.get_element(index);
			intermediate_box_definition const *definition = get_box_definition(get_definition(definition_index));

			scaled_reference->type = _intermediate_object_type_box;
			scaled_reference->index = index;

			scaled_definition->type = _intermediate_object_type_box;
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, sizeof(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, sizeof(scaled_definition->remote_reference_name));
			scale_vector3d(&definition->half_extents, scale, &scaled_definition->half_extents);
			scaled_definition->material_index = definition->material_index;
			break;
		}

		case _intermediate_object_type_mesh:
		{
			long index = mesh_definitions.new_element_index();
			intermediate_mesh_definition *scaled_definition = mesh_definitions.get_element(index);
			intermediate_mesh_definition const *definition = get_mesh_definition(get_definition(definition_index));
			long vertex_index;
			long triangle_index;

			scaled_reference->type = _intermediate_object_type_mesh;
			scaled_reference->index = index;

			scaled_definition->type = _intermediate_object_type_mesh;
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, sizeof(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, sizeof(scaled_definition->remote_reference_name));
			scaled_definition->node_count = definition->node_count;

			scaled_definition->vertices.resize_fill(definition->vertices.count, 0);
			for (vertex_index = 0; vertex_index < definition->vertices.count; vertex_index++)
			{
				intermediate_mesh_vertex const *vertex = definition->vertices.get_element(vertex_index);
				intermediate_mesh_vertex *scaled_vertex = scaled_definition->vertices.get_element(vertex_index);

				scale_vector3d((real_vector3d const *)&vertex->position, scale, (real_vector3d *)&scaled_vertex->position);

				if (scale > 0.0f)
				{
					scaled_vertex->normal = vertex->normal;
				}
				else
				{
					negate_vector3d(&vertex->normal, &scaled_vertex->normal);
				}

				csmemcpy(scaled_vertex->node_indices, vertex->node_indices, sizeof(scaled_vertex->node_indices));
				csmemcpy(scaled_vertex->node_weights, vertex->node_weights, sizeof(scaled_vertex->node_weights));
				csmemcpy(scaled_vertex->texcoords, vertex->texcoords, sizeof(scaled_vertex->texcoords));
			}

			/* a negative scale turns the triangles around */
			scaled_definition->triangles.resize_fill(definition->triangles.count, 0);
			for (triangle_index = 0; triangle_index < definition->triangles.count; triangle_index++)
			{
				intermediate_mesh_triangle const *triangle = definition->triangles.get_element(triangle_index);
				intermediate_mesh_triangle *scaled_triangle = scaled_definition->triangles.get_element(triangle_index);

				scaled_triangle->material_index = triangle->material_index;
				scaled_triangle->vertex_indices[0] = triangle->vertex_indices[0];
				scaled_triangle->vertex_indices[1] = triangle->vertex_indices[scale > 0.0f ? 1 : 2];
				scaled_triangle->vertex_indices[2] = triangle->vertex_indices[scale > 0.0f ? 2 : 1];
			}
			break;
		}

		default:
			match_vassert(THIS_FILE, 406, false, "unhandled definition type");
			break;
	}

	return scaled_definition_index;
}

void intermediate_scene::assert_valid()
{
	long material_index;
	long definition_index;
	long instance_index;

	match_assert(THIS_FILE, 417, IN_RANGE(version, k_intermediate_scene_first_version, k_intermediate_scene_current_version));
	match_assert(THIS_FILE, 418, strnlen(source_name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 419, strnlen(source_version, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 420, strnlen(owner_user, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 421, strnlen(owner_machine, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);

	match_assert(THIS_FILE, 423, materials.count>=0);
	for (material_index = 0; material_index < materials.count; material_index++)
	{
		intermediate_scene_material const *material = materials.get_element(material_index);

		match_assert(THIS_FILE, 428, strnlen(material->name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
		match_assert(THIS_FILE, 429, strnlen(material->shader, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	}

	match_assert(THIS_FILE, 432, get_definition_count()>=0);
	match_assert(THIS_FILE, 433, get_definition_count()==object_definitions.count+sphere_definitions.count+pill_definitions.count+box_definitions.count+mesh_definitions.count);
	for (definition_index = 0; definition_index < get_definition_count(); definition_index++)
	{
		intermediate_object_definition const *definition = get_definition(definition_index);

		match_assert(THIS_FILE, 438, definition->type>=0 && definition->type<k_intermediate_object_type_count);

		switch (definition->type)
		{
			case _intermediate_object_type_node:
				match_vassert(THIS_FILE, 443, false, "nodes are instance only");
				break;

			case _intermediate_object_type_sphere:
			{
				intermediate_sphere_definition const *sphere_definition = (intermediate_sphere_definition const *)definition;

				assert_valid_definition(definition_index);
				match_assert_valid_real(THIS_FILE, 452, sphere_definition->radius);
				match_assert(THIS_FILE, 453, sphere_definition->material_index==NONE || materials.is_valid_index(sphere_definition->material_index));
				break;
			}

			case _intermediate_object_type_pill:
			{
				intermediate_pill_definition const *pill_definition = (intermediate_pill_definition const *)definition;

				assert_valid_definition(definition_index);
				match_assert_valid_real(THIS_FILE, 462, pill_definition->height);
				match_assert_valid_real(THIS_FILE, 463, pill_definition->radius);
				match_assert(THIS_FILE, 464, pill_definition->material_index==NONE || materials.is_valid_index(pill_definition->material_index));
				break;
			}

			case _intermediate_object_type_box:
			{
				intermediate_box_definition const *box_definition = (intermediate_box_definition const *)definition;

				assert_valid_definition(definition_index);
				match_assert_valid_real_vector3d(THIS_FILE, 473, &box_definition->half_extents);
				match_assert(THIS_FILE, 474, box_definition->material_index==NONE || materials.is_valid_index(box_definition->material_index));
				break;
			}

			case _intermediate_object_type_mesh:
			{
				intermediate_mesh_definition const *mesh_definition = (intermediate_mesh_definition const *)definition;
				long maximum_node_index = NONE;
				long vertex_index;
				long triangle_index;

				assert_valid_definition(definition_index);
				match_assert(THIS_FILE, 484, mesh_definition->node_count>=0);

				match_assert(THIS_FILE, 485, mesh_definition->vertices.count>=0);
				for (vertex_index = 0; vertex_index < mesh_definition->vertices.count; vertex_index++)
				{
					intermediate_mesh_vertex const *vertex = mesh_definition->vertices.get_element(vertex_index);
					long node_index_index;
					long texcoords_index;

					match_assert_valid_real_point3d(THIS_FILE, 490, &vertex->position);
					match_assert_valid_real_normal3d(THIS_FILE, 491, &vertex->normal);

					for (node_index_index = 0; node_index_index < k_maximum_intermediate_scene_nodes_per_vertex; node_index_index++)
					{
						match_assert(THIS_FILE, 494, vertex->node_indices[node_index_index]==NONE || (vertex->node_indices[node_index_index]>=0 && vertex->node_indices[node_index_index]<mesh_definition->node_count));
						match_assert_valid_real(THIS_FILE, 495, vertex->node_weights[node_index_index]);

						if (maximum_node_index < vertex->node_indices[node_index_index])
						{
							maximum_node_index = vertex->node_indices[node_index_index];
						}
					}

					for (texcoords_index = 0; texcoords_index < k_maximum_intermediate_scene_texcoords_per_vertex; texcoords_index++)
					{
						match_assert_valid_real_point2d(THIS_FILE, 502, &vertex->texcoords[texcoords_index]);
					}
				}

				match_assert(THIS_FILE, 505, mesh_definition->triangles.count>=0);
				for (triangle_index = 0; triangle_index < mesh_definition->triangles.count; triangle_index++)
				{
					intermediate_mesh_triangle const *triangle = mesh_definition->triangles.get_element(triangle_index);
					long vertex_index_index;

					for (vertex_index_index = 0; vertex_index_index < k_intermediate_scene_vertices_per_triangle; vertex_index_index++)
					{
						match_assert(THIS_FILE, 512, mesh_definition->vertices.is_valid_index(triangle->vertex_indices[vertex_index_index]));
					}
					match_assert(THIS_FILE, 514, triangle->material_index==NONE || materials.is_valid_index(triangle->material_index));
				}
				match_assert(THIS_FILE, 516, mesh_definition->node_count==maximum_node_index+1);
				break;
			}

			default:
				match_vassert(THIS_FILE, 522, false, "unasserted definition type");
		}
	}

	match_assert(THIS_FILE, 527, get_instance_count()>=0);
	match_assert(THIS_FILE, 528, get_instance_count()==object_instances.count+mesh_instances.count);
	for (instance_index = 0; instance_index < get_instance_count(); instance_index++)
	{
		intermediate_object_instance const *instance = get_instance(instance_index);

		match_assert(THIS_FILE, 533, instance->type>=0 && instance->type<k_intermediate_object_type_count);

		switch (instance->type)
		{
			case _intermediate_object_type_node:
			case _intermediate_object_type_sphere:
			case _intermediate_object_type_pill:
			case _intermediate_object_type_box:
				assert_valid_instance(instance_index);
				break;

			case _intermediate_object_type_mesh:
			{
				intermediate_mesh_instance const *mesh_instance = (intermediate_mesh_instance const *)instance;
				long node_instance_index_index;

				assert_valid_instance(instance_index);
				match_assert(THIS_FILE, 550, mesh_instance->node_instance_indices.count>=0);
				match_assert(THIS_FILE, 551, mesh_instance->node_instance_indices.count==get_mesh_definition(get_definition(mesh_instance->definition_index))->node_count);
				for (node_instance_index_index = 0; node_instance_index_index < mesh_instance->node_instance_indices.count; node_instance_index_index++)
				{
					match_assert(THIS_FILE, 554, instance_references.is_valid_index(mesh_instance->node_instance_indices.element(node_instance_index_index)));
				}
				break;
			}

			default:
				match_vassert(THIS_FILE, 561, false, "unasserted instance type");
		}
	}
}

void intermediate_scene::assert_valid_definition(long definition_index) const
{
	intermediate_object_definition const *object_definition = get_definition(definition_index);
	long index;

	match_assert(THIS_FILE, 579, object_definition->type>=0 && object_definition->type<k_intermediate_object_type_count);
	match_assert(THIS_FILE, 580, strnlen(object_definition->remote_reference_path, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 581, strnlen(object_definition->remote_reference_name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);

	for (index = 0; index < object_definition->instance_indices.count; index++)
	{
		long instance_index = object_definition->instance_indices.element(index);

		match_assert(THIS_FILE, 586, instance_references.is_valid_index(instance_index));
		match_assert(THIS_FILE, 587, get_instance(instance_index)->definition_index==definition_index);
	}
}

void intermediate_scene::assert_valid_instance(long instance_index) const
{
	intermediate_object_instance const *object_instance = get_instance(instance_index);
	long index;

	match_assert(THIS_FILE, 600, object_instance->type>=0 && object_instance->type<k_intermediate_object_type_count);
	match_assert(THIS_FILE, 601, strnlen(object_instance->name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 602, object_instance->definition_index==NONE || definition_references.is_valid_index(object_instance->definition_index));
	match_assert(THIS_FILE, 603, object_instance->type==(object_instance->definition_index==NONE ? _intermediate_object_type_node : get_definition(object_instance->definition_index)->type));
	match_assert(THIS_FILE, 604, object_instance->parent_instance_index==NONE || instance_references.is_valid_index(object_instance->parent_instance_index));

	match_assert(THIS_FILE, 605, object_instance->child_instance_indices.count>=0);
	for (index = 0; index < object_instance->child_instance_indices.count; index++)
	{
		long child_instance_index = object_instance->child_instance_indices.element(index);

		match_assert(THIS_FILE, 610, instance_references.is_valid_index(child_instance_index));
		match_assert(THIS_FILE, 611, get_instance(child_instance_index)->parent_instance_index==instance_index);
	}

	match_assert(THIS_FILE, 613, VALID_BITS(object_instance->inheritance_flags, k_intermediate_object_inheritance_flags_count));
	match_assert_valid_real_orientation(THIS_FILE, 614, &object_instance->object_parent_relative_orientation);
	match_assert_valid_real_orientation(THIS_FILE, 615, &object_instance->object_world_relative_orientation);
	match_assert_valid_real_orientation(THIS_FILE, 616, &object_instance->geometry_object_relative_orientation);
	match_assert_valid_real_orientation(THIS_FILE, 617, &object_instance->geometry_world_relative_orientation);
}

long intermediate_scene::get_definition_count() const
{
	return definition_references.count;
}

long intermediate_scene::get_instance_count() const
{
	return instance_references.count;
}

intermediate_object_definition const *intermediate_scene::get_definition(long definition_index) const
{
	intermediate_object_definition const *definition = NULL;
	intermediate_object_reference const *reference = definition_references.get_element(definition_index);

	switch (reference->type)
	{
		case _intermediate_object_type_node:
			match_vassert(THIS_FILE, 646, false, "nodes are instance only");
			break;

		case _intermediate_object_type_sphere:
			definition = sphere_definitions.get_element(reference->index);
			break;

		case _intermediate_object_type_pill:
			definition = pill_definitions.get_element(reference->index);
			break;

		case _intermediate_object_type_box:
			definition = box_definitions.get_element(reference->index);
			break;

		case _intermediate_object_type_mesh:
			definition = mesh_definitions.get_element(reference->index);
			break;

		default:
			match_vassert(THIS_FILE, 676, false, "unhandled definition type");
			break;
	}

	return definition;
}

intermediate_object_instance const *intermediate_scene::get_instance(long instance_index) const
{
	intermediate_object_instance const *instance = NULL;
	intermediate_object_reference const *reference = instance_references.get_element(instance_index);

	switch (reference->type)
	{
		case _intermediate_object_type_node:
		case _intermediate_object_type_sphere:
		case _intermediate_object_type_pill:
		case _intermediate_object_type_box:
			instance = object_instances.get_element(reference->index);
			break;

		case _intermediate_object_type_mesh:
			instance = mesh_instances.get_element(reference->index);
			break;

		default:
			match_vassert(THIS_FILE, 720, false, "unhandled instance type");
			break;
	}

	return instance;
}

intermediate_sphere_definition const *intermediate_scene::get_sphere_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 730, definition->type==_intermediate_object_type_sphere);

	return (intermediate_sphere_definition const *)definition;
}

intermediate_pill_definition const *intermediate_scene::get_pill_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 738, definition->type==_intermediate_object_type_pill);

	return (intermediate_pill_definition const *)definition;
}

intermediate_box_definition const *intermediate_scene::get_box_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 746, definition->type==_intermediate_object_type_box);

	return (intermediate_box_definition const *)definition;
}

intermediate_mesh_definition const *intermediate_scene::get_mesh_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 754, definition->type==_intermediate_object_type_mesh);

	return (intermediate_mesh_definition const *)definition;
}

intermediate_mesh_instance const *intermediate_scene::get_mesh_instance(intermediate_object_instance const *instance) const
{
	match_assert(THIS_FILE, 762, instance->type==_intermediate_object_type_mesh);

	return (intermediate_mesh_instance const *)instance;
}

bool c_intermediate_scene_builder::parse()
{
	bool success = false;

	if (parse_version() &&
		parse_string(scene->source_name, "source name") &&
		parse_string(scene->source_version, "source version") &&
		parse_string(scene->owner_user, "owner user") &&
		parse_string(scene->owner_machine, "owner machine") &&
		parse_materials() &&
		parse_definitions() &&
		parse_instances() &&
		connect_definitions() &&
		connect_children() &&
		compute_orientations())
	{
		scene->assert_valid();
		success = true;
	}

	return success;
}

bool c_intermediate_scene_builder::parse_version()
{
	bool success = false;

	if (get_long(&scene->version, "version"))
	{
		if (IN_RANGE(scene->version, k_intermediate_scene_first_version, k_intermediate_scene_current_version))
		{
			success = true;
		}
		else
		{
			error(_error_log, "unknown version: #%d not in [#%d, #%d]", scene->version, k_intermediate_scene_first_version, k_intermediate_scene_current_version);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_materials()
{
	bool success = false;
	long count;

	if (parse_count(&count, "materials count"))
	{
		long material_index;

		scene->materials.resize_fill(count, 0);

		for (material_index = 0; material_index < count; material_index++)
		{
			if (!parse_material(scene->materials.get_element(material_index)))
			{
				break;
			}
		}

		if (material_index >= count)
		{
			success = true;
		}
		else
		{
			error(_error_log, "couldn't parse material #%d", material_index);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_material(intermediate_scene_material *material)
{
	return parse_string(material->shader, "material shader") &&
		parse_string(material->name, "material name");
}

bool c_intermediate_scene_builder::parse_definitions()
{
	bool success = false;
	long definition_count;

	if (parse_count(&definition_count, "definitions count"))
	{
		long definition_index;

		scene->definition_references.resize_fill(definition_count, 0);

		for (definition_index = 0; definition_index < definition_count; definition_index++)
		{
			if (!parse_definition(scene->definition_references.get_element(definition_index)))
			{
				break;
			}
		}

		if (definition_index >= definition_count)
		{
			success = true;
		}
		else
		{
			error(_error_log, "couldn't parse definition #%d", definition_index);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_definition(intermediate_object_reference *reference)
{
	bool success = false;
	char type_string[k_maximum_intermediate_string_size];

	if (parse_string(type_string, "definition type"))
	{
		if (!strcmp(type_string, "sphere"))
		{
			reference->type = _intermediate_object_type_sphere;
			reference->index = scene->sphere_definitions.new_element_index();
			if (parse_sphere_definition(scene->sphere_definitions.get_element(reference->index)))
			{
				success = true;
			}
		}
		else if (!strcmp(type_string, "pill"))
		{
			reference->type = _intermediate_object_type_pill;
			reference->index = scene->pill_definitions.new_element_index();
			if (parse_pill_definition(scene->pill_definitions.get_element(reference->index)))
			{
				success = true;
			}
		}
		else if (!strcmp(type_string, "box"))
		{
			reference->type = _intermediate_object_type_box;
			reference->index = scene->box_definitions.new_element_index();
			if (parse_box_definition(scene->box_definitions.get_element(reference->index)))
			{
				success = true;
			}
		}
		else if (!strcmp(type_string, "mesh"))
		{
			reference->type = _intermediate_object_type_mesh;
			reference->index = scene->mesh_definitions.new_element_index();
			if (parse_mesh_definition(scene->mesh_definitions.get_element(reference->index)))
			{
				success = true;
			}
		}
		else
		{
			error(_error_log, "couldn't parse definition type: '%s' unrecognized", type_string);
		}
	}

	return success;
}

inline bool c_intermediate_scene_builder::parse_object_definition(intermediate_object_definition *definition, long type)
{
	definition->type = type;

	return parse_string(definition->remote_reference_path, "definition remote reference path") &&
		parse_string(definition->remote_reference_name, "definition remote reference name");
}

bool c_intermediate_scene_builder::parse_sphere_definition(intermediate_sphere_definition *definition)
{
	bool success = false;

	if (parse_object_definition(definition, _intermediate_object_type_sphere) &&
		parse_index(&definition->material_index, scene->materials.count, true, "sphere definition material index") &&
		parse_real(&definition->radius, "sphere definition radius"))
	{
		definition->radius *= INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS;
		success = true;
	}

	return success;
}

bool c_intermediate_scene_builder::parse_pill_definition(intermediate_pill_definition *definition)
{
	bool success = false;

	if (parse_object_definition(definition, _intermediate_object_type_pill) &&
		parse_index(&definition->material_index, scene->materials.count, true, "pill definition material index") &&
		parse_real(&definition->height, "pill definition height") &&
		parse_real(&definition->radius, "pill definition radius"))
	{
		definition->height *= INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS;
		definition->radius *= INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS;
		success = true;
	}

	return success;
}

bool c_intermediate_scene_builder::parse_box_definition(intermediate_box_definition *definition)
{
	bool success = false;

	if (parse_object_definition(definition, _intermediate_object_type_box) &&
		parse_index(&definition->material_index, scene->materials.count, true, "box definition material index") &&
		parse_vector3d(&definition->half_extents, false, "box definition half extents"))
	{
		scale_vector3d(&definition->half_extents, INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS, &definition->half_extents);
		success = true;
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_definition(intermediate_mesh_definition *definition)
{
	bool success = false;

	if (parse_object_definition(definition, _intermediate_object_type_mesh) &&
		parse_mesh_vertices(definition) &&
		parse_mesh_triangles(definition))
	{
		long maximum_node_index = NONE;
		long vertex_index;

		for (vertex_index = 0; vertex_index < definition->vertices.count; vertex_index++)
		{
			intermediate_mesh_vertex const *vertex = definition->vertices.get_element(vertex_index);
			long node_index_index;

			for (node_index_index = 0; node_index_index < k_maximum_intermediate_scene_nodes_per_vertex; node_index_index++)
			{
				if (maximum_node_index < vertex->node_indices[node_index_index])
				{
					maximum_node_index = vertex->node_indices[node_index_index];
				}
			}
		}

		definition->node_count = maximum_node_index + 1;
		success = true;
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_vertices(intermediate_mesh_definition *definition)
{
	bool success = false;
	long vertex_count;

	if (parse_count(&vertex_count, "mesh definition vertices count"))
	{
		long vertex_index;

		definition->vertices.resize_fill(vertex_count, 0);

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			intermediate_mesh_vertex *vertex = definition->vertices.get_element(vertex_index);

			if (!parse_point3d(&vertex->position, "mesh definition vertex position") ||
				!parse_vector3d(&vertex->normal, true, "mesh definition vertex normal") ||
				!parse_mesh_vertex_nodes(vertex) ||
				!parse_mesh_vertex_texcoords(vertex))
			{
				break;
			}

			scale_vector3d((real_vector3d *)&vertex->position, INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS, (real_vector3d *)&vertex->position);
		}

		if (vertex_index >= vertex_count)
		{
			success = true;
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_vertex_nodes(intermediate_mesh_vertex *vertex)
{
	bool success = false;
	long node_influence_count;

	if (parse_count(&node_influence_count, "mesh definition vertex node influences count"))
	{
		if (node_influence_count <= k_maximum_intermediate_scene_nodes_per_vertex)
		{
			long index;

			csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
			csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));

			for (index = 0; index < node_influence_count; index++)
			{
				long *node_index = &vertex->node_indices[index];

				if (!get_long(node_index, "mesh definition vertex node index"))
				{
					break;
				}

				if (*node_index < 0)
				{
					error(_error_log, "%s invalid: #%d negative", "mesh definition vertex node index", *node_index);
					break;
				}

				if (!parse_real(&vertex->node_weights[index], "mesh definition vertex node weight"))
				{
					break;
				}
			}

			if (index >= node_influence_count)
			{
				success = true;
			}
		}
		else
		{
			error(_error_log, "mesh definition vertex node influences count too large: #%d larger than #%d", node_influence_count, k_maximum_intermediate_scene_nodes_per_vertex);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_vertex_texcoords(intermediate_mesh_vertex *vertex)
{
	bool success = false;
	long texcoords_count;

	if (parse_count(&texcoords_count, "mesh definition vertex texcoords count"))
	{
		if (texcoords_count <= k_maximum_intermediate_scene_texcoords_per_vertex)
		{
			long index;

			csmemset(vertex->texcoords, 0, sizeof(vertex->texcoords));

			for (index = 0; index < texcoords_count; index++)
			{
				if (!parse_point2d(&vertex->texcoords[index], "mesh definition vertex texcoords"))
				{
					break;
				}

				vertex->texcoords[index].y = 1.0f - vertex->texcoords[index].y;
			}

			if (index >= texcoords_count)
			{
				success = true;
			}
		}
		else
		{
			error(_error_log, "mesh definition vertex texcoords count too large: #%d larger than #%d", texcoords_count, k_maximum_intermediate_scene_texcoords_per_vertex);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_triangles(intermediate_mesh_definition *definition)
{
	bool success = false;
	long triangle_count;

	if (parse_count(&triangle_count, "mesh definition triangles count"))
	{
		long triangle_index;

		definition->triangles.resize_fill(triangle_count, 0);

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			intermediate_mesh_triangle *triangle = definition->triangles.get_element(triangle_index);

			if (!parse_index(&triangle->material_index, scene->materials.count, true, "mesh definition triangle material index") ||
				!parse_index(&triangle->vertex_indices[0], definition->vertices.count, false, "mesh definition triangle vertex index") ||
				!parse_index(&triangle->vertex_indices[1], definition->vertices.count, false, "mesh definition triangle vertex index") ||
				!parse_index(&triangle->vertex_indices[2], definition->vertices.count, false, "mesh definition triangle vertex index"))
			{
				break;
			}
		}

		if (triangle_index >= triangle_count)
		{
			success = true;
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_instances()
{
	bool success = false;
	long instance_count;

	if (parse_count(&instance_count, "instances count"))
	{
		long instance_index;

		scene->instance_references.resize_fill(instance_count, 0);

		for (instance_index = 0; instance_index < instance_count; instance_index++)
		{
			if (!parse_instance(scene->instance_references.get_element(instance_index)))
			{
				break;
			}
		}

		if (instance_index >= instance_count)
		{
			success = true;
		}
		else
		{
			error(_error_log, "couldn't parse instance #%d", instance_index);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_instance(intermediate_object_reference *reference)
{
	bool success = false;
	long definition_index;

	if (parse_index(&definition_index, scene->get_definition_count(), true, "instance definition index"))
	{
		reference->type = definition_index == NONE ? _intermediate_object_type_node : scene->definition_references.get_element(definition_index)->type;

		switch (reference->type)
		{
			case _intermediate_object_type_node:
			case _intermediate_object_type_sphere:
			case _intermediate_object_type_pill:
			case _intermediate_object_type_box:
				reference->index = scene->object_instances.new_element_index();
				if (parse_object_instance(scene->object_instances.get_element(reference->index), reference->type, definition_index))
				{
					success = true;
				}
				break;

			case _intermediate_object_type_mesh:
				reference->index = scene->mesh_instances.new_element_index();
				if (parse_mesh_instance(scene->mesh_instances.get_element(reference->index), definition_index))
				{
					success = true;
				}
				break;

			default:
				match_vassert(THIS_FILE, 1287, false, "unhandled instance type");
				break;
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_object_instance(intermediate_object_instance *instance, long type, long definition_index)
{
	bool success = false;

	instance->type = type;
	instance->definition_index = definition_index;

	if (parse_string(instance->name, "instance name") &&
		get_long(&instance->identifier, "instance identifier") &&
		parse_index(&instance->parent_instance_index, scene->get_instance_count(), true, "instance parent index") &&
		get_long((long *)&instance->inheritance_flags, "instance object inheritance flags"))
	{
		if (!VALID_BITS(instance->inheritance_flags, k_intermediate_object_inheritance_flags_count))
		{
			error(_error_log, "%s invalid: 0x%d not subset of 0x%d", "instance object inheritance flags", instance->inheritance_flags,
							FLAG(k_intermediate_object_inheritance_flags_count) - 1);
		}
		else
		{
			if (parse_orientation(&instance->object_parent_relative_orientation, instance->name, "object orientation") &&
							parse_orientation(&instance->geometry_object_relative_orientation, instance->name, "geometry orientation"))
						{
							scale_vector3d((real_vector3d *)&instance->object_parent_relative_orientation.translation, INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS,
								(real_vector3d *)&instance->object_parent_relative_orientation.translation);
							scale_vector3d((real_vector3d *)&instance->geometry_object_relative_orientation.translation, INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS,
								(real_vector3d *)&instance->geometry_object_relative_orientation.translation);
							success = true;
						}

		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_instance(intermediate_mesh_instance *instance, long definition_index)
{
	bool success = false;

	if (parse_object_instance(instance, _intermediate_object_type_mesh, definition_index))
	{
		long node_count = scene->mesh_definitions.get_element(scene->definition_references.get_element(definition_index)->index)->node_count;
		long index;

		instance->node_instance_indices.resize_fill(node_count, 0);

		for (index = 0; index < node_count; index++)
		{
			if (!parse_index(instance->node_instance_indices.get_element(index), scene->object_instances.count, false, "mesh instance node index"))
			{
				break;
			}
		}

		if (index >= node_count)
		{
			success = true;
		}
	}

	return success;
}

bool c_intermediate_scene_builder::connect_definitions()
{
	long instance_index;

	for (instance_index = 0; instance_index < scene->get_instance_count(); instance_index++)
	{
		long definition_index = scene->get_instance(instance_index)->definition_index;

		if (definition_index != NONE)
		{
			scene->get_definition(definition_index)->instance_indices.new_element() = instance_index;
		}
	}

	return true;
}

bool c_intermediate_scene_builder::connect_children()
{
	long instance_index;

	for (instance_index = 0; instance_index < scene->get_instance_count(); instance_index++)
	{
		long parent_instance_index = scene->get_instance(instance_index)->parent_instance_index;

		if (parent_instance_index != NONE)
		{
			scene->get_instance(parent_instance_index)->child_instance_indices.new_element() = instance_index;
		}
	}

	return true;
}

bool c_intermediate_scene_builder::compute_orientations()
{
	long instance_index;

	for (instance_index = 0; instance_index < scene->get_instance_count(); instance_index++)
	{
		intermediate_object_instance *instance = scene->get_instance(instance_index);

		if (instance->parent_instance_index == NONE)
		{
			instance->object_world_relative_orientation = instance->object_parent_relative_orientation;
			orientations_multiply(&instance->object_world_relative_orientation, &instance->geometry_object_relative_orientation, &instance->geometry_world_relative_orientation);
			compute_child_orientations(instance_index);
		}
	}

	return true;
}

void c_intermediate_scene_builder::compute_child_orientations(long instance_index)
{
	intermediate_object_instance const *instance = scene->get_instance(instance_index);
	long index;

	for (index = 0; index < instance->child_instance_indices.count; index++)
	{
		long child_instance_index = instance->child_instance_indices.element(index);
		intermediate_object_instance *child = scene->get_instance(child_instance_index);

		orientations_multiply(&instance->object_world_relative_orientation, &child->object_parent_relative_orientation, &child->object_world_relative_orientation);
		orientations_multiply(&child->object_world_relative_orientation, &child->geometry_object_relative_orientation, &child->geometry_world_relative_orientation);
		compute_child_orientations(child_instance_index);
	}
}

bool c_intermediate_scene_builder::parse_string(char *string, char const *name)
{
	bool success = false;

	if (get_string(string, k_maximum_intermediate_string_size, name))
	{
		if (strnlen(string, k_maximum_intermediate_string_size) < k_maximum_intermediate_string_size)
		{
			success = true;
		}
		else
		{
			error(_error_log, "%s too long", name);
		}
	}

	return success;
}

inline bool c_intermediate_scene_builder::parse_count(long *count, char const *name)
{
	bool success = false;

	if (get_long(count, name))
	{
		if (*count >= 0)
		{
			success = true;
		}
		else
		{
			error(_error_log, "%s invalid: #%d negative", name, *count);
		}
	}

	return success;
}

inline bool c_intermediate_scene_builder::parse_index(long *index, long count, bool allow_none, char const *name)
{
	bool success = false;

	if (get_long(index, name))
	{
		if (IN_RANGE(*index, 0, count - 1) || (allow_none && *index == NONE))
		{
			success = true;
		}
		else
		{
			error(_error_log, "%s out of range: #%d not in [#0, #%d)", name, *index, count);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_orientation(real_orientation *orientation, char const *object_name, char const *name)
{
	bool success = false;

	if (scene->version < k_intermediate_scene_uniform_scale_version)
	{
		real scale_x;
		real scale_y;
		real scale_z;

			if (parse_quaternion(&orientation->rotation, name) &&
				parse_point3d(&orientation->translation, name) &&
				parse_real(&scale_x, name) &&
				parse_real(&scale_y, name) &&
				parse_real(&scale_z, name))
			{
				if (!realcmp(scale_x, scale_y) || !realcmp(scale_y, scale_z))
				{
					error(_error_silent, "'%s' %s has nonuniform scale: (%f, %f, %f)", object_name, name, scale_x, scale_y, scale_z);
				}

				orientation->scale = scale_x;
				success = true;
			}
	}
	else
	{
			if (parse_quaternion(&orientation->rotation, name) &&
				parse_point3d(&orientation->translation, name) &&
				parse_real(&orientation->scale, name))
			{
				success = true;
			}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_quaternion(real_quaternion *quaternion, char const *name)
{
	bool success = false;

	if (get_real(&quaternion->v.i, name) &&
		get_real(&quaternion->v.j, name) &&
		get_real(&quaternion->v.k, name) &&
		get_real(&quaternion->w, name))
	{
		if (valid_real_quaternion(quaternion))
		{
			success = true;
		}
		else
		{
			error(_error_log, "%s invalid: (%f, %f, %f, %f)", name, quaternion->v.i, quaternion->v.j, quaternion->v.k, quaternion->w);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_vector3d(real_vector3d *vector, bool normal, char const *name)
{
	bool success = false;

	if (get_real(&vector->i, name) && get_real(&vector->j, name) && get_real(&vector->k, name))
	{
		if (normal)
		{
			if (valid_real_normal3d(vector))
				return true;
			error(_error_log, "%s invalid: (%f, %f, %f)", name, vector->i, vector->j, vector->k);
			return false;
		}
		else
		{
			if (valid_real_vector3d(vector))
				return true;
			error(_error_log, "%s invalid: (%f, %f, %f)", name, vector->i, vector->j, vector->k);
			return false;
		}
	}

	return false;
}

bool c_intermediate_scene_builder::parse_point3d(real_point3d *point, char const *name)
{
	bool success = false;

	if (get_real(&point->x, name) &&
		get_real(&point->y, name) &&
		get_real(&point->z, name))
	{
		if (valid_real_point3d(point))
		{
			success = true;
		}
		else
		{
			error(_error_log, "%s invalid: (%f, %f, %f)", name, point->x, point->y, point->z);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_point2d(real_point2d *point, char const *name)
{
	bool success = false;

	if (get_real(&point->x, name) &&
		get_real(&point->y, name))
	{
		if (valid_real_point2d(point))
		{
			success = true;
		}
		else
		{
			error(_error_log, "%s invalid: (%f, %f)", name, point->x, point->y);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_real(real *value, char const *name)
{
	bool success = false;

	if (get_real(value, name))
	{
		if (valid_real(*value))
		{
			success = true;
		}
		else
		{
			error(_error_log, "%s invalid: %f", name, *value);
		}
	}

	return success;
}

c_intermediate_scene_carpenter::c_intermediate_scene_carpenter(intermediate_scene *scene, long size, char *text) :
	c_intermediate_scene_builder(scene)
{
	parser.set_text(text);
}

bool c_intermediate_scene_carpenter::get_string(char *result, long size, char const *name)
{
	bool success = false;

	if (parser.get_string(result, size))
	{
		unsigned int length = strnlen(result, size);

		if (length >= 2 && result[0] == '"' && result[length - 1] == '"')
		{
			csmemmove(result, result + 1, length - 1);
			result[length - 2] = '\0';
			success = true;
		}
		else
		{
			error(_error_log, "%s string is missing quotes:  '%s'", name, result);
		}
	}
	else
	{
		report_error(name);
	}

	return success;
}

bool c_intermediate_scene_carpenter::get_real(real *result, char const *name)
{
	bool success = false;

	if (parser.get_real(result))
	{
		success = true;
	}
	else
	{
		report_error(name);
	}

	return success;
}

bool c_intermediate_scene_carpenter::get_long(long *result, char const *name)
{
	bool success = false;

	if (parser.get_long(result))
	{
		success = true;
	}
	else
	{
		report_error(name);
	}

	return success;
}

void c_intermediate_scene_carpenter::report_error(char const *name)
{
	match_assert(THIS_FILE, 1763, name);

	error(_error_log, "couldn't read %s: %s", name, parser.error);
}
