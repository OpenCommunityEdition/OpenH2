/* ---------- headers */

#include <wchar.h> /* before memmove becomes csmemmove */
#undef __analysis_assume

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "text/unicode.h"
#include "tool/geometry/intermediate_scene/intermediate_scene.h"
#include "tool/string_parser.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\intermediate_scene\\intermediate_scene.cpp"

#define INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS 0.01f

enum
{
	k_maximum_intermediate_scene_materials = 1024
};

/* ---------- macros */

#define wcsnlen csstrnlen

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
	virtual bool get_string(wchar_t *result, long size, wchar_t const *name) = 0;
	virtual bool get_real(real *result, wchar_t const *name) = 0;
	virtual bool get_long(long *result, wchar_t const *name) = 0;

	intermediate_scene *scene;

private:
	bool parse_version();
	bool parse_string(wchar_t *string, wchar_t const *name);
	bool parse_quaternion(real_quaternion *quaternion, wchar_t const *name);
	bool parse_vector3d(real_vector3d *vector, bool normal, wchar_t const *name);
	bool parse_point3d(real_point3d *point, wchar_t const *name);
	bool parse_point2d(real_point2d *point, wchar_t const *name);
	bool parse_real(real *value, wchar_t const *name);
	bool parse_long(long *value, wchar_t const *name);
	bool parse_flags(long *flags, long count, wchar_t const *name);
	bool parse_count(long *count, wchar_t const *name);
	bool parse_index(long *index, long count, bool allow_none, wchar_t const *name);
	bool parse_orientation(real_orientation *orientation, wchar_t const *object_name, wchar_t const *name);

	bool parse_materials();
	bool parse_definitions();
	bool parse_definition(intermediate_definition_reference *reference);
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
	bool parse_instance(intermediate_instance_reference *reference);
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
	c_intermediate_scene_carpenter(intermediate_scene *scene, unsigned long ass_size, wchar_t *ass);

protected:
	virtual bool get_string(wchar_t *result, long size, wchar_t const *name);
	virtual bool get_real(real *result, wchar_t const *name);
	virtual bool get_long(long *result, wchar_t const *name);

private:
	void report_error(wchar_t const *name);

	c_string_parser parser;
};

/* The same scene as binary data; the names of this class are guesses. */
class c_intermediate_scene_binary_reader : public c_intermediate_scene_builder
{
public:
	c_intermediate_scene_binary_reader(intermediate_scene *scene, unsigned long size, void const *data);

protected:
	virtual bool get_string(wchar_t *result, long result_size, wchar_t const *name);
	virtual bool get_real(real *result, wchar_t const *name);
	virtual bool get_long(long *result, wchar_t const *name);

private:
	void report_error(wchar_t const *name);

	unsigned long size;
	void const *data;
	unsigned long offset;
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
	char ass_filename[k_maximum_filename_length];
	unsigned long ass_size;
	void *ass;

	file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), ass_filename);
	ass = file_read_into_memory_with_null_padding((s_file_reference *)file, &ass_size, 1);

	{
		c_text_file_buffer buddha(ass, ass_size);
		wchar_t *wide_ass = NULL;
		long wide_ass_size = 0;

		if (buddha.get_text(&wide_ass, &wide_ass_size))
		{
			match_free(THIS_FILE, 132, ass);
			ass = wide_ass;
			ass_size = wide_ass_size;
		}
	}

	if (ass)
	{
		if (parse_text(ass_size, (wchar_t *)ass))
		{
			success = true;
		}
		else
		{
			error(_error_log, c_string_resource(3667).c_str(), c_string_converter(ass_filename).get_wide());
		}

		match_free(THIS_FILE, 149, ass);
	}
	else
	{
		error(_error_log, c_string_resource(3668).c_str(), c_string_converter(ass_filename).get_wide());
	}

	return success;
}

bool intermediate_scene::parse_text(unsigned long ass_size, wchar_t *ass)
{
	c_intermediate_scene_carpenter jesus(this, ass_size, ass);

	return jesus.parse();
}

bool intermediate_scene::parse_binary(unsigned long size, void const *data)
{
	c_intermediate_scene_binary_reader tolstoy(this, size, data);

	return tolstoy.parse();
}

/* Moves the scales of all orientations into the definitions: a definition is copied for each scale it is used with. */
bool intermediate_scene::remove_scales()
{
	long definition_count = get_definition_count();
	long scale_index = 0;

	for (long definition_index = 0; definition_index < definition_count; definition_index++)
	{
		intermediate_object_definition *definition = get_definition(definition_index);

		if (!definition)
		{
			return false;
		}

		array_template<real> scales;
		array_template<long> scaled_definition_indices;

		for (long index = 0; index < definition->instance_indices.count; index++)
		{
			long instance_index = definition->instance_indices.element(index);
			intermediate_object_instance *instance = get_instance(instance_index);

			if (!realcmp(instance->geometry_world_relative_orientation.scale, 1.0f))
			{
				if (instance->definition_index != NONE)
				{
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
					definition->instance_indices.delete_element(index--);
					get_definition(instance->definition_index)->instance_indices.new_element() = instance_index;
				}

				instance->geometry_object_relative_orientation.scale *= 1.0f / instance->geometry_world_relative_orientation.scale;
				instance->geometry_world_relative_orientation.scale = 1.0f;
			}
		}
	}

	for (long instance_index = 0; instance_index < get_instance_count(); instance_index++)
	{
		intermediate_object_instance *instance = get_instance(instance_index);

		if (!realcmp(instance->object_world_relative_orientation.scale, 1.0f))
		{
			for (long index = 0; index < instance->child_instance_indices.count; index++)
			{
				long child_instance_index = instance->child_instance_indices.element(index);
				intermediate_object_instance *child = get_instance(child_instance_index);

				child->object_parent_relative_orientation.scale *= instance->object_world_relative_orientation.scale;
				scale_vector3d((real_vector3d *)&child->object_parent_relative_orientation.translation, instance->object_world_relative_orientation.scale,
					(real_vector3d *)&child->object_parent_relative_orientation.translation);
			}

			instance->geometry_object_relative_orientation.scale *= instance->object_world_relative_orientation.scale;
			scale_vector3d((real_vector3d *)&instance->geometry_object_relative_orientation.translation, instance->object_world_relative_orientation.scale,
				(real_vector3d *)&instance->geometry_object_relative_orientation.translation);
			instance->object_parent_relative_orientation.scale *= 1.0f / instance->object_world_relative_orientation.scale;
			instance->object_world_relative_orientation.scale = 1.0f;
		}
	}

	if (!assert_valid())
	{
		return false;
	}

	for (long instance_index = 0; instance_index < get_instance_count(); instance_index++)
	{
		intermediate_object_instance const *instance = get_instance(instance_index);

		match_assert(THIS_FILE, 277, realcmp(instance->object_parent_relative_orientation.scale, 1.0f));
		match_assert(THIS_FILE, 278, realcmp(instance->object_world_relative_orientation.scale, 1.0f));

		if (instance->parent_instance_index != NONE)
		{
			intermediate_object_instance const *parent = get_instance(instance->parent_instance_index);
			real_orientation computed_object_world_relative_orientation;

			orientations_multiply(&parent->object_world_relative_orientation, &instance->object_parent_relative_orientation, &computed_object_world_relative_orientation);
			match_assert(THIS_FILE, 286, realorientationcmp(&instance->object_world_relative_orientation, &computed_object_world_relative_orientation));
		}

		if (instance->definition_index != NONE)
		{
			real_orientation computed_geometry_world_relative_orientation;

			match_assert(THIS_FILE, 293, realcmp(instance->geometry_object_relative_orientation.scale, 1.0f));
			match_assert(THIS_FILE, 294, realcmp(instance->geometry_world_relative_orientation.scale, 1.0f));

			orientations_multiply(&instance->object_world_relative_orientation, &instance->geometry_object_relative_orientation, &computed_geometry_world_relative_orientation);
			match_assert(THIS_FILE, 297, realorientationcmp(&instance->geometry_world_relative_orientation, &computed_geometry_world_relative_orientation));
		}
	}

	return true;
}

/* The copy has no instances yet. */
long intermediate_scene::create_scaled_definition(long definition_index, real scale)
{
	long scaled_definition_index = definition_references.new_element_index();
	intermediate_definition_reference const *reference = definition_references.get_element(definition_index);
	intermediate_definition_reference *scaled_reference = definition_references.get_element(scaled_definition_index);

	switch (reference->type)
	{
		case _intermediate_object_type_node:
			match_vassert(THIS_FILE, 317, false, "nodes are instance only");
			break;

		case _intermediate_object_type_sphere:
		{
			long index = sphere_definitions.new_element_index();
			intermediate_sphere_definition *scaled_definition = sphere_definitions.get_element(index);
			intermediate_sphere_definition const *definition = get_sphere_definition(get_definition(definition_index));

			scaled_reference->type = _intermediate_object_type_sphere;
			scaled_reference->index = index;

			scaled_definition->type = _intermediate_object_type_sphere;
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, NUMBEROF(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, NUMBEROF(scaled_definition->remote_reference_name));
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
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, NUMBEROF(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, NUMBEROF(scaled_definition->remote_reference_name));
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
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, NUMBEROF(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, NUMBEROF(scaled_definition->remote_reference_name));
			scale_vector3d(&definition->half_extents, scale, &scaled_definition->half_extents);
			scaled_definition->material_index = definition->material_index;
			break;
		}

		case _intermediate_object_type_mesh:
		{
			long index = mesh_definitions.new_element_index();
			intermediate_mesh_definition *scaled_definition = mesh_definitions.get_element(index);
			intermediate_mesh_definition const *definition = get_mesh_definition(get_definition(definition_index));

			scaled_reference->type = _intermediate_object_type_mesh;
			scaled_reference->index = index;

			scaled_definition->type = _intermediate_object_type_mesh;
			csstrnzcpy(scaled_definition->remote_reference_path, definition->remote_reference_path, NUMBEROF(scaled_definition->remote_reference_path));
			csstrnzcpy(scaled_definition->remote_reference_name, definition->remote_reference_name, NUMBEROF(scaled_definition->remote_reference_name));
			scaled_definition->node_count = definition->node_count;

			scaled_definition->vertices.resize(definition->vertices.count);
			for (long vertex_index = 0; vertex_index < definition->vertices.count; vertex_index++)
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
			scaled_definition->triangles.resize(definition->triangles.count);
			for (long triangle_index = 0; triangle_index < definition->triangles.count; triangle_index++)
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
			match_vassert(THIS_FILE, 425, false, "unhandled definition type");
			break;
	}

	return scaled_definition_index;
}

bool intermediate_scene::assert_valid()
{
	if (!IN_RANGE(version, k_intermediate_scene_first_version, k_intermediate_scene_current_version))
	{
		return false;
	}

	match_assert(THIS_FILE, 438, IN_RANGE(version, k_intermediate_scene_first_version, k_intermediate_scene_current_version));
	match_assert(THIS_FILE, 439, wcsnlen(source_name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 440, wcsnlen(source_version, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 441, wcsnlen(owner_user, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 442, wcsnlen(owner_machine, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);

	match_assert(THIS_FILE, 444, materials.count>=0);
	for (long material_index = 0; material_index < materials.count; material_index++)
	{
		intermediate_scene_material const *material = materials.get_element(material_index);

		match_assert(THIS_FILE, 449, wcsnlen(material->name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
		match_assert(THIS_FILE, 450, wcsnlen(material->shader, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	}

	match_assert(THIS_FILE, 453, get_definition_count()>=0);
	match_assert(THIS_FILE, 454, get_definition_count()==object_definitions.count+sphere_definitions.count+pill_definitions.count+box_definitions.count+mesh_definitions.count);
	for (long definition_index = 0; definition_index < get_definition_count(); definition_index++)
	{
		intermediate_object_definition const *definition = get_definition(definition_index);

		match_assert(THIS_FILE, 459, definition->type>=0 && definition->type<k_intermediate_object_type_count);

		switch (definition->type)
		{
			case _intermediate_object_type_node:
				match_vassert(THIS_FILE, 464, false, "nodes are instance only");
				break;

			case _intermediate_object_type_sphere:
			{
				intermediate_sphere_definition const *sphere_definition = get_sphere_definition(definition);

				assert_valid_definition(definition_index);
				match_assert_valid_real(THIS_FILE, 473, sphere_definition->radius);
				match_assert(THIS_FILE, 474, sphere_definition->material_index==NONE || materials.is_valid_index(sphere_definition->material_index));
				break;
			}

			case _intermediate_object_type_pill:
			{
				intermediate_pill_definition const *pill_definition = get_pill_definition(definition);

				assert_valid_definition(definition_index);
				match_assert_valid_real(THIS_FILE, 483, pill_definition->height);
				match_assert_valid_real(THIS_FILE, 484, pill_definition->radius);
				match_assert(THIS_FILE, 485, pill_definition->material_index==NONE || materials.is_valid_index(pill_definition->material_index));
				break;
			}

			case _intermediate_object_type_box:
			{
				intermediate_box_definition const *box_definition = get_box_definition(definition);

				assert_valid_definition(definition_index);
				match_assert_valid_real_vector3d(THIS_FILE, 494, &box_definition->half_extents);
				match_assert(THIS_FILE, 495, box_definition->material_index==NONE || materials.is_valid_index(box_definition->material_index));
				break;
			}

			case _intermediate_object_type_mesh:
			{
				intermediate_mesh_definition const *mesh_definition = get_mesh_definition(definition);
				long maximum_node_index = NONE;

				assert_valid_definition(definition_index);
				match_assert(THIS_FILE, 505, mesh_definition->node_count>=0);

				match_assert(THIS_FILE, 506, mesh_definition->vertices.count>=0);
				for (long vertex_index = 0; vertex_index < mesh_definition->vertices.count; vertex_index++)
				{
					intermediate_mesh_vertex const *vertex = mesh_definition->vertices.get_element(vertex_index);

					match_assert_valid_real_point3d(THIS_FILE, 511, &vertex->position);
					match_assert_valid_real_normal3d(THIS_FILE, 512, &vertex->normal);

					for (long node_index_index = 0; node_index_index < k_maximum_intermediate_scene_nodes_per_vertex; node_index_index++)
					{
						match_assert(THIS_FILE, 515, vertex->node_indices[node_index_index]==NONE || (vertex->node_indices[node_index_index]>=0 && vertex->node_indices[node_index_index]<mesh_definition->node_count));
						match_assert_valid_real(THIS_FILE, 516, vertex->node_weights[node_index_index]);

						if (maximum_node_index < vertex->node_indices[node_index_index])
						{
							maximum_node_index = vertex->node_indices[node_index_index];
						}
					}

					for (long texcoords_index = 0; texcoords_index < k_maximum_intermediate_scene_texcoords_per_vertex; texcoords_index++)
					{
						match_assert_valid_real_point2d(THIS_FILE, 523, &vertex->texcoords[texcoords_index]);
					}
				}

				match_assert(THIS_FILE, 526, mesh_definition->triangles.count>=0);
				for (long triangle_index = 0; triangle_index < mesh_definition->triangles.count; triangle_index++)
				{
					intermediate_mesh_triangle const *triangle = mesh_definition->triangles.get_element(triangle_index);

					for (long vertex_index_index = 0; vertex_index_index < k_intermediate_scene_vertices_per_triangle; vertex_index_index++)
					{
						match_assert(THIS_FILE, 533, mesh_definition->vertices.is_valid_index(triangle->vertex_indices[vertex_index_index]));
					}
					match_assert(THIS_FILE, 535, triangle->material_index==NONE || materials.is_valid_index(triangle->material_index));
				}
				match_assert(THIS_FILE, 537, mesh_definition->node_count==maximum_node_index+1);
				break;
			}

			default:
				match_vassert(THIS_FILE, 543, false, "unasserted definition type");
		}
	}

	match_assert(THIS_FILE, 548, get_instance_count()>=0);
	match_assert(THIS_FILE, 549, get_instance_count()==object_instances.count+mesh_instances.count);
	for (long instance_index = 0; instance_index < get_instance_count(); instance_index++)
	{
		intermediate_object_instance const *instance = get_instance(instance_index);

		match_assert(THIS_FILE, 554, instance->type>=0 && instance->type<k_intermediate_object_type_count);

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
				intermediate_mesh_instance const *mesh_instance = get_mesh_instance(instance);

				assert_valid_instance(instance_index);
				match_assert(THIS_FILE, 571, mesh_instance->node_instance_indices.count>=0);
				match_assert(THIS_FILE, 572, mesh_instance->node_instance_indices.count==get_mesh_definition(get_definition(mesh_instance->definition_index))->node_count);
				for (long node_instance_index_index = 0; node_instance_index_index < mesh_instance->node_instance_indices.count; node_instance_index_index++)
				{
					match_assert(THIS_FILE, 575, instance_references.is_valid_index(mesh_instance->node_instance_indices.element(node_instance_index_index)));
				}
				break;
			}

			default:
				match_vassert(THIS_FILE, 582, false, "unasserted instance type");
		}
	}

	return true;
}

void intermediate_scene::assert_valid_definition(long definition_index)
{
	intermediate_object_definition const *object_definition = get_definition(definition_index);

	match_assert(THIS_FILE, 600, object_definition->type>=0 && object_definition->type<k_intermediate_object_type_count);
	match_assert(THIS_FILE, 601, wcsnlen(object_definition->remote_reference_path, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 602, wcsnlen(object_definition->remote_reference_name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);

	for (long index = 0; index < object_definition->instance_indices.count; index++)
	{
		long instance_index = object_definition->instance_indices.element(index);

		match_assert(THIS_FILE, 607, instance_references.is_valid_index(instance_index));
		match_assert(THIS_FILE, 608, get_instance(instance_index)->definition_index==definition_index);
	}
}

void intermediate_scene::assert_valid_instance(long instance_index)
{
	intermediate_object_instance const *object_instance = get_instance(instance_index);

	match_assert(THIS_FILE, 621, object_instance->type>=0 && object_instance->type<k_intermediate_object_type_count);
	match_assert(THIS_FILE, 622, wcsnlen(object_instance->name, k_maximum_intermediate_string_size)<k_maximum_intermediate_string_size);
	match_assert(THIS_FILE, 623, object_instance->definition_index==NONE || definition_references.is_valid_index(object_instance->definition_index));
	match_assert(THIS_FILE, 624, object_instance->type==(object_instance->definition_index==NONE ? _intermediate_object_type_node : get_definition(object_instance->definition_index)->type));
	match_assert(THIS_FILE, 625, object_instance->parent_instance_index==NONE || instance_references.is_valid_index(object_instance->parent_instance_index));

	match_assert(THIS_FILE, 626, object_instance->child_instance_indices.count>=0);
	for (long index = 0; index < object_instance->child_instance_indices.count; index++)
	{
		long child_instance_index = object_instance->child_instance_indices.element(index);

		match_assert(THIS_FILE, 631, instance_references.is_valid_index(child_instance_index));
		match_assert(THIS_FILE, 632, get_instance(child_instance_index)->parent_instance_index==instance_index);
	}

	match_assert(THIS_FILE, 634, VALID_BITS(object_instance->inheritance_flags, k_intermediate_object_inheritance_flags_count));
	match_assert_valid_real_orientation(THIS_FILE, 635, &object_instance->object_parent_relative_orientation);
	match_assert_valid_real_orientation(THIS_FILE, 636, &object_instance->object_world_relative_orientation);
	match_assert_valid_real_orientation(THIS_FILE, 637, &object_instance->geometry_object_relative_orientation);
	match_assert_valid_real_orientation(THIS_FILE, 638, &object_instance->geometry_world_relative_orientation);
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
	intermediate_definition_reference const *reference = definition_references.get_element(definition_index);

	switch (reference->type)
	{
		case _intermediate_object_type_node:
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
			match_vassert(THIS_FILE, 699, false, "unhandled definition type");
			break;
	}

	return definition;
}

intermediate_object_instance const *intermediate_scene::get_instance(long instance_index) const
{
	intermediate_object_instance const *instance = NULL;
	intermediate_instance_reference const *reference = instance_references.get_element(instance_index);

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
			match_vassert(THIS_FILE, 743, false, "unhandled instance type");
			break;
	}

	return instance;
}

intermediate_sphere_definition const *intermediate_scene::get_sphere_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 753, definition->type==_intermediate_object_type_sphere);

	return (intermediate_sphere_definition const *)definition;
}

intermediate_pill_definition const *intermediate_scene::get_pill_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 761, definition->type==_intermediate_object_type_pill);

	return (intermediate_pill_definition const *)definition;
}

intermediate_box_definition const *intermediate_scene::get_box_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 769, definition->type==_intermediate_object_type_box);

	return (intermediate_box_definition const *)definition;
}

intermediate_mesh_definition const *intermediate_scene::get_mesh_definition(intermediate_object_definition const *definition) const
{
	match_assert(THIS_FILE, 777, definition->type==_intermediate_object_type_mesh);

	return (intermediate_mesh_definition const *)definition;
}

intermediate_mesh_instance const *intermediate_scene::get_mesh_instance(intermediate_object_instance const *instance) const
{
	match_assert(THIS_FILE, 785, instance->type==_intermediate_object_type_mesh);

	return (intermediate_mesh_instance const *)instance;
}

bool c_intermediate_scene_builder::parse()
{
	bool success = false;

	if (parse_version() &&
		parse_string(scene->source_name, L"source name") &&
		parse_string(scene->source_version, L"source version") &&
		parse_string(scene->owner_user, L"owner user") &&
		parse_string(scene->owner_machine, L"owner machine") &&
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

	if (get_long(&scene->version, L"version"))
	{
		if (IN_RANGE(scene->version, k_intermediate_scene_first_version, k_intermediate_scene_current_version))
		{
			success = true;
		}
		else
		{
			error(_error_log, c_string_resource(3669).c_str(), scene->version, k_intermediate_scene_first_version, k_intermediate_scene_current_version);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_materials()
{
	bool success = false;
	long material_index = 0;
	long material_count;

	if (parse_count(&material_count, L"materials count"))
	{
		if (material_count < 0 || material_count > k_maximum_intermediate_scene_materials)
		{
			error(_error_log, c_string_resource(3670).c_str(), material_index);
			return false;
		}

		scene->materials.resize(material_count);

		for (material_index = 0; material_index < material_count; material_index++)
		{
			intermediate_scene_material *material = scene->materials.get_element(material_index);

			if (parse_string(material->shader, L"material shader") &&
				parse_string(material->name, L"material name"))
			{
			}
			else
			{
				break;
			}
		}

		if (material_index >= material_count)
		{
			success = true;
		}
		else
		{
			error(_error_log, c_string_resource(3670).c_str(), material_index);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_definitions()
{
	bool success = false;
	long definition_index = 0;
	long definition_count;

	if (parse_count(&definition_count, L"definitions count"))
	{
		if (definition_count < 0 || definition_count > MAXIMUM_ARRAY_SIZE)
		{
			return false;
		}

		scene->definition_references.resize(definition_count);

		for (definition_index = 0; definition_index < definition_count; definition_index++)
		{
			if (parse_definition(scene->definition_references.get_element(definition_index)))
			{
			}
			else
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
			error(_error_log, c_string_resource(3671).c_str(), definition_index);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_definition(intermediate_definition_reference *reference)
{
	bool success = false;
	wchar_t type_string[k_maximum_intermediate_string_size];

	if (parse_string(type_string, L"definition type"))
	{
		if (!wcscmp(type_string, L"sphere"))
		{
			reference->type = _intermediate_object_type_sphere;
			reference->index = scene->sphere_definitions.new_element_index();
			if (parse_sphere_definition(scene->sphere_definitions.get_element(reference->index)))
			{
				success = true;
			}
		}
		else if (!wcscmp(type_string, L"pill"))
		{
			reference->type = _intermediate_object_type_pill;
			reference->index = scene->pill_definitions.new_element_index();
			if (parse_pill_definition(scene->pill_definitions.get_element(reference->index)))
			{
				success = true;
			}
		}
		else if (!wcscmp(type_string, L"box"))
		{
			reference->type = _intermediate_object_type_box;
			reference->index = scene->box_definitions.new_element_index();
			if (parse_box_definition(scene->box_definitions.get_element(reference->index)))
			{
				success = true;
			}
		}
		else if (!wcscmp(type_string, L"mesh"))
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
			error(_error_log, c_string_resource(3672).c_str(), c_string_converter(type_string).get_wide());
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_sphere_definition(intermediate_sphere_definition *definition)
{
	bool success = false;

	if (parse_object_definition(definition, _intermediate_object_type_sphere) &&
		parse_index(&definition->material_index, scene->materials.count, true, L"sphere definition material index") &&
		parse_real(&definition->radius, L"sphere definition radius"))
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
		parse_index(&definition->material_index, scene->materials.count, true, L"pill definition material index") &&
		parse_real(&definition->height, L"pill definition height") &&
		parse_real(&definition->radius, L"pill definition radius"))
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
		parse_index(&definition->material_index, scene->materials.count, true, L"box definition material index") &&
		parse_vector3d(&definition->half_extents, false, L"box definition half extents"))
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

		for (long vertex_index = 0; vertex_index < definition->vertices.count; vertex_index++)
		{
			intermediate_mesh_vertex const *vertex = definition->vertices.get_element(vertex_index);

			for (long node_index_index = 0; node_index_index < k_maximum_intermediate_scene_nodes_per_vertex; node_index_index++)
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
	long vertex_index = 0;
	long vertex_count;

	if (parse_count(&vertex_count, L"mesh definition vertices count"))
	{
		if (vertex_count >= MAXIMUM_ARRAY_SIZE)
		{
			return false;
		}

		definition->vertices.resize(vertex_count);

		for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			intermediate_mesh_vertex *vertex = definition->vertices.get_element(vertex_index);

			if (parse_point3d(&vertex->position, L"mesh definition vertex position") &&
				parse_vector3d(&vertex->normal, true, L"mesh definition vertex normal") &&
				parse_mesh_vertex_nodes(vertex) &&
				parse_mesh_vertex_texcoords(vertex))
			{
				scale_vector3d((real_vector3d *)&vertex->position, INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS, (real_vector3d *)&vertex->position);
			}
			else
			{
				break;
			}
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
	long index = 0;
	long node_influence_count;

	if (parse_count(&node_influence_count, L"mesh definition vertex node influences count"))
	{
		if (node_influence_count <= k_maximum_intermediate_scene_nodes_per_vertex)
		{
			csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
			csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));

			for (index = 0; index < node_influence_count; index++)
			{
				if (parse_count(&vertex->node_indices[index], L"mesh definition vertex node index") &&
					parse_real(&vertex->node_weights[index], L"mesh definition vertex node weight"))
				{
				}
				else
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
			error(_error_log, c_string_resource(3673).c_str(), node_influence_count, k_maximum_intermediate_scene_nodes_per_vertex);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_vertex_texcoords(intermediate_mesh_vertex *vertex)
{
	bool success = false;
	long index = 0;
	long texcoords_count;

	if (parse_count(&texcoords_count, L"mesh definition vertex texcoords count"))
	{
		if (texcoords_count <= k_maximum_intermediate_scene_texcoords_per_vertex)
		{
			csmemset(vertex->texcoords, 0, sizeof(vertex->texcoords));

			for (index = 0; index < texcoords_count; index++)
			{
				if (parse_point2d(&vertex->texcoords[index], L"mesh definition vertex texcoords"))
				{
					vertex->texcoords[index].y = 1.0f - vertex->texcoords[index].y;
				}
				else
				{
					break;
				}
			}

			if (index >= texcoords_count)
			{
				success = true;
			}
		}
		else
		{
			error(_error_log, c_string_resource(3674).c_str(), texcoords_count, k_maximum_intermediate_scene_texcoords_per_vertex);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_mesh_triangles(intermediate_mesh_definition *definition)
{
	bool success = false;
	long triangle_index = 0;
	long triangle_count;

	if (parse_count(&triangle_count, L"mesh definition triangles count"))
	{
		if (triangle_count > UNSIGNED_SHORT_MAX)
		{
			return false;
		}

		definition->triangles.resize(triangle_count);

		for (triangle_index = 0; triangle_index < triangle_count; triangle_index++)
		{
			intermediate_mesh_triangle *triangle = definition->triangles.get_element(triangle_index);

			if (parse_index(&triangle->material_index, scene->materials.count, true, L"mesh definition triangle material index") &&
				parse_index(&triangle->vertex_indices[0], definition->vertices.count, false, L"mesh definition triangle vertex index") &&
				parse_index(&triangle->vertex_indices[1], definition->vertices.count, false, L"mesh definition triangle vertex index") &&
				parse_index(&triangle->vertex_indices[2], definition->vertices.count, false, L"mesh definition triangle vertex index"))
			{
			}
			else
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

bool c_intermediate_scene_builder::parse_object_definition(intermediate_object_definition *definition, long type)
{
	bool success = false;

	definition->type = type;

	if (parse_string(definition->remote_reference_path, L"definition remote reference path") &&
		parse_string(definition->remote_reference_name, L"definition remote reference name"))
	{
		success = true;
	}

	return success;
}

bool c_intermediate_scene_builder::parse_instances()
{
	bool success = false;
	long instance_count;

	if (parse_count(&instance_count, L"instances count"))
	{
		long instance_index;

		scene->instance_references.resize(instance_count);

		for (instance_index = 0; instance_index < instance_count; instance_index++)
		{
			if (parse_instance(scene->instance_references.get_element(instance_index)))
			{
			}
			else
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
			error(_error_log, c_string_resource(3675).c_str(), instance_index);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_instance(intermediate_instance_reference *reference)
{
	bool success = false;
	long definition_index;

	if (parse_index(&definition_index, scene->definition_references.count, true, L"instance definition index"))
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
				match_vassert(THIS_FILE, 1336, false, "unhandled instance type");
				break;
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

		instance->node_instance_indices.resize(node_count);

		for (index = 0; index < node_count; index++)
		{
			if (parse_index(&instance->node_instance_indices.element(index), scene->object_instances.count, false, L"mesh instance node index"))
			{
			}
			else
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

bool c_intermediate_scene_builder::parse_object_instance(intermediate_object_instance *instance, long type, long definition_index)
{
	bool success = false;

	instance->type = type;
	instance->definition_index = definition_index;

	if (parse_string(instance->name, L"instance name") &&
		parse_long(&instance->identifier, L"instance identifier") &&
		parse_index(&instance->parent_instance_index, scene->instance_references.count, true, L"instance parent index") &&
		parse_flags((long *)&instance->inheritance_flags, k_intermediate_object_inheritance_flags_count, L"instance object inheritance flags") &&
		parse_orientation(&instance->object_parent_relative_orientation, instance->name, L"object orientation") &&
		parse_orientation(&instance->geometry_object_relative_orientation, instance->name, L"geometry orientation"))
	{
		scale_vector3d((real_vector3d *)&instance->object_parent_relative_orientation.translation, INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS,
			(real_vector3d *)&instance->object_parent_relative_orientation.translation);
		scale_vector3d((real_vector3d *)&instance->geometry_object_relative_orientation.translation, INTERMEDIATE_SCENE_UNITS_TO_WORLD_UNITS,
			(real_vector3d *)&instance->geometry_object_relative_orientation.translation);
		success = true;
	}

	return success;
}

bool c_intermediate_scene_builder::parse_string(wchar_t *string, wchar_t const *name)
{
	bool success = false;

	if (get_string(string, k_maximum_intermediate_string_size, name))
	{
		if (wcsnlen(string, k_maximum_intermediate_string_size) < k_maximum_intermediate_string_size)
		{
			success = true;
		}
		else
		{
			error(_error_log, c_string_resource(3676).c_str(), name);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_orientation(real_orientation *orientation, wchar_t const *object_name, wchar_t const *name)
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
				error(_error_silent, c_string_resource(3677).c_str(), c_string_converter(object_name).get_wide(), c_string_converter(name).get_wide(), scale_x, scale_y, scale_z);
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

bool c_intermediate_scene_builder::parse_quaternion(real_quaternion *quaternion, wchar_t const *name)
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
			error(_error_log, c_string_resource(3678).c_str(), name, quaternion->v.i, quaternion->v.j, quaternion->v.k, quaternion->w);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_vector3d(real_vector3d *vector, bool normal, wchar_t const *name)
{
	bool success = false;

	if (get_real(&vector->i, name) &&
		get_real(&vector->j, name) &&
		get_real(&vector->k, name))
	{
		if ((normal && valid_real_normal3d(vector)) || (!normal && valid_real_vector3d(vector)))
		{
			success = true;
		}
		else
		{
			error(_error_log, c_string_resource(3679).c_str(), name, vector->i, vector->j, vector->k);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_point3d(real_point3d *point, wchar_t const *name)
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
			error(_error_log, c_string_resource(3679).c_str(), name, point->x, point->y, point->z);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_point2d(real_point2d *point, wchar_t const *name)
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
			error(_error_log, c_string_resource(3680).c_str(), name, point->x, point->y);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_real(real *value, wchar_t const *name)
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
			error(_error_log, c_string_resource(3681).c_str(), name, *value);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_count(long *count, wchar_t const *name)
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
			error(_error_log, c_string_resource(3682).c_str(), name, *count);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_index(long *index, long count, bool allow_none, wchar_t const *name)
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
			error(_error_log, c_string_resource(3683).c_str(), name, *index, count);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_flags(long *flags, long count, wchar_t const *name)
{
	bool success = false;

	if (get_long(flags, name))
	{
		if (VALID_BITS(*flags, count))
		{
			success = true;
		}
		else
		{
			error(_error_log, c_string_resource(3684).c_str(), name, *flags, FLAG(count) - 1);
		}
	}

	return success;
}

bool c_intermediate_scene_builder::parse_long(long *value, wchar_t const *name)
{
	return get_long(value, name);
}

bool c_intermediate_scene_builder::connect_definitions()
{
	for (long instance_index = 0; instance_index < scene->get_instance_count(); instance_index++)
	{
		intermediate_object_instance const *instance = scene->get_instance(instance_index);

		if (instance->definition_index != NONE)
		{
			intermediate_object_definition *definition = scene->get_definition(instance->definition_index);

			definition->instance_indices.new_element() = instance_index;
		}
	}

	return true;
}

bool c_intermediate_scene_builder::connect_children()
{
	for (long instance_index = 0; instance_index < scene->get_instance_count(); instance_index++)
	{
		intermediate_object_instance const *instance = scene->get_instance(instance_index);

		if (instance->parent_instance_index != NONE)
		{
			intermediate_object_instance *parent = scene->get_instance(instance->parent_instance_index);

			parent->child_instance_indices.new_element() = instance_index;
		}
	}

	return true;
}

bool c_intermediate_scene_builder::compute_orientations()
{
	for (long instance_index = 0; instance_index < scene->get_instance_count(); instance_index++)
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

	for (long index = 0; index < instance->child_instance_indices.count; index++)
	{
		long child_instance_index = instance->child_instance_indices.element(index);
		intermediate_object_instance *child = scene->get_instance(child_instance_index);

		orientations_multiply(&instance->object_world_relative_orientation, &child->object_parent_relative_orientation, &child->object_world_relative_orientation);
		orientations_multiply(&child->object_world_relative_orientation, &child->geometry_object_relative_orientation, &child->geometry_world_relative_orientation);
		compute_child_orientations(child_instance_index);
	}
}

c_intermediate_scene_carpenter::c_intermediate_scene_carpenter(intermediate_scene *scene, unsigned long ass_size, wchar_t *ass) :
	c_intermediate_scene_builder(scene)
{
	match_assert(THIS_FILE, 1735, ass_size>=0);

	parser.set_text(ass);
}

bool c_intermediate_scene_carpenter::get_string(wchar_t *result, long size, wchar_t const *name)
{
	bool success = false;

	if (parser.get_string(result, size))
	{
		unsigned int length = wcsnlen(result, size);

		if (length >= 2 && result[0] == '"' && result[length - 1] == '"')
		{
			wmemmove(result, result + 1, length - 1);
			result[length - 2] = '\0';
			success = true;
		}
		else
		{
			error(_error_log, c_string_resource(3685).c_str(), c_string_converter(name).get_wide(), result);
		}
	}
	else
	{
		report_error(name);
	}

	return success;
}

bool c_intermediate_scene_carpenter::get_real(real *result, wchar_t const *name)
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

bool c_intermediate_scene_carpenter::get_long(long *result, wchar_t const *name)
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

void c_intermediate_scene_carpenter::report_error(wchar_t const *name)
{
	match_assert(THIS_FILE, 1813, name);

	error(_error_log, c_string_resource(3686).c_str(), c_string_converter(name).get_wide(), c_string_converter(parser.get_error()).get_wide());
}

c_intermediate_scene_binary_reader::c_intermediate_scene_binary_reader(intermediate_scene *scene, unsigned long size, void const *data) :
	c_intermediate_scene_builder(scene),
	size(size),
	data(data),
	offset(0)
{
}

/* The characters are bytes in the data. */
bool c_intermediate_scene_binary_reader::get_string(wchar_t *result, long result_size, wchar_t const *name)
{
	bool success = false;
	long index;

	for (index = 0; index < result_size && offset < size; index++)
	{
		result[index] = *(char const *)offset_pointer(data, offset);
		offset += sizeof(char);

		if (result[index] == '\0')
		{
			break;
		}
	}

	if (index >= result_size || result[index] == '\0')
	{
		while (++index < result_size)
		{
			result[index] = '\0';
		}

		success = true;
	}
	else
	{
		match_assert(THIS_FILE, 1860, offset>=size);

		report_error(name);
	}

	return success;
}

bool c_intermediate_scene_binary_reader::get_real(real *result, wchar_t const *name)
{
	bool success = false;

	if (offset + sizeof(real) <= size)
	{
		*result = *(real const *)offset_pointer(data, offset);
		offset += sizeof(real);
		success = true;
	}
	else
	{
		report_error(name);
	}

	return success;
}

bool c_intermediate_scene_binary_reader::get_long(long *result, wchar_t const *name)
{
	bool success = false;

	if (offset + sizeof(long) <= size)
	{
		*result = *(long const *)offset_pointer(data, offset);
		offset += sizeof(long);
		success = true;
	}
	else
	{
		report_error(name);
	}

	return success;
}

void c_intermediate_scene_binary_reader::report_error(wchar_t const *name)
{
	error(_error_log, c_string_resource(3687).c_str(), c_string_converter(name).get_wide());
}
