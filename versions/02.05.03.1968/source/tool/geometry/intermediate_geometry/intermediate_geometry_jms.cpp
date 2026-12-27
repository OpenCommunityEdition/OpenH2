/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "math/real_math.h"
#include "tag_files/tag_files.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "geometry\\intermediate_geometry\\intermediate_geometry_jms.cpp"

#define JMS_WORLD_UNITS_PER_CENTIMETER 0.01f

enum
{
	MAXIMUM_JMS_NUMBER_LENGTH = 32,
};

enum
{
	_last_jms_version_without_regions = 8197, // of markers and triangles; before, vertices had them
	_last_jms_version_without_vertex_flags,
	_last_jms_version_without_marker_radius,
	_last_jms_version_without_instances,
	_last_jms_version_without_multiple_texcoords,
	_last_jms_version_without_instance_identifiers,
	_last_jms_version_without_multiple_node_weights,
	_last_jms_version_without_worldspace_nodes, // these came with parent nodes, any number of node weights and texcoords, and no regions
	_last_jms_version_without_physics,
	_last_jms_version_without_physics_materials,
	_current_jms_version,
};

/* ---------- globals */

static long const jms_versions[] =
{
	_current_jms_version,
	_last_jms_version_without_worldspace_nodes,
	_last_jms_version_without_multiple_node_weights,
	_last_jms_version_without_instance_identifiers,
	_last_jms_version_without_multiple_texcoords,
	_last_jms_version_without_instances,
	_last_jms_version_without_marker_radius,
	_last_jms_version_without_vertex_flags,
	_last_jms_version_without_regions,
	_last_jms_version_without_physics,
	_last_jms_version_without_physics_materials,
};

/* ---------- code */

bool intermediate_geometry::parse()
{
	unsigned long size;
	char *string = (char *)file_read_into_memory(&file, &size);

	parse_success = true;
	if (string)
	{
		string[size - 1] = '\0';

		parse_string_begin(string);
		parse_version();

		csmemset(&format, 0, sizeof(format));
		if (version > _last_jms_version_without_worldspace_nodes)
		{
			format.worldspace_nodes = true;
			format.unknown_1 = true;
		}

		parse_nodes();
		if (!TEST_FLAG(flags, _intermediate_geometry_nodes_only_bit))
		{
			parse_materials();
			parse_markers();
			parse_instance_paths();
			parse_instance_markers();
			if (version <= _last_jms_version_without_worldspace_nodes)
			{
				parse_regions();
			}
			parse_vertices();
			parse_triangles();
			if (version > _last_jms_version_without_physics)
			{
				parse_spheres();
				parse_boxes();
				parse_capsules();
				parse_convex_shapes();
				parse_ragdoll_constraints();
				parse_hinge_constraints();
			}
		}

		if (!parse_success)
		{
			if (!parse_error[0])
			{
				_snprintf(parse_error, sizeof(parse_error), "unknown error");
			}
			error(_error_silent, "### ERROR %s", parse_error);
		}

		match_free(THIS_FILE, 100, string);
	}

	return parse_success;
}

bool intermediate_geometry::parse_version()
{
	char version_string[MAXIMUM_JMS_NUMBER_LENGTH];

	match_assert(THIS_FILE, 111, parse_success);

	parse_success = parse_success && parse_string(version_string, sizeof(version_string));
	if (parse_success)
	{
		bool known_version = false;
		long version_index;

		version = atoi(version_string);
		for (version_index = 0; version_index < NUMBEROF(jms_versions); version_index++)
		{
			if (version == jms_versions[version_index])
			{
				known_version = true;
				break;
			}
		}

		if (!known_version)
		{
			_snprintf(parse_error, sizeof(parse_error), "JMS '%s' has unknown version '%s'", name, version_string);
			parse_success = false;
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_nodes()
{
	long node_list_checksum;
	long node_count;

	match_assert(THIS_FILE, 163, parse_success);

	if (version <= _last_jms_version_without_worldspace_nodes)
	{
		parse_success = parse_success && parse_integer(&node_list_checksum);
	}

	parse_success = parse_success && parse_count("node", &node_count);
	if (parse_success)
	{
		long node_index;

		nodes.resize_fill(node_count, NONE);
		for (node_index = 0; parse_success && node_index < node_count; node_index++)
		{
			intermediate_node *node = nodes.get_element(node_index);

			parse_success = parse_success && parse_string(node->name, sizeof(node->name));
			if (version <= _last_jms_version_without_worldspace_nodes)
			{
				parse_success = parse_success && parse_integer(&node->first_child_node_index);
				parse_success = parse_success && parse_integer(&node->next_sibling_node_index);
				node->parent_node_index = NONE;
			}
			else
			{
				parse_success = parse_success && parse_integer(&node->parent_node_index);
				node->first_child_node_index = NONE;
				node->next_sibling_node_index = NONE;
			}
			node->original_node_index = node_index;
			parse_success = parse_success && parse_real_orientation(&node->orientation);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_materials()
{
	long material_count;

	match_assert(THIS_FILE, 211, parse_success);

	parse_success = parse_success && parse_count("material", &material_count);
	if (parse_success)
	{
		long material_index;

		materials.resize_fill(material_count, NONE);
		for (material_index = 0; parse_success && material_index < material_count; material_index++)
		{
			intermediate_material *material = materials.get_element(material_index);
			char path[MAXIMUM_INTERMEDIATE_PATH_LENGTH] = "\n";

			parse_success = parse_success && parse_string(material->shader_name, sizeof(material->shader_name));
			if (version <= _last_jms_version_without_worldspace_nodes)
			{
				parse_success = parse_success && parse_string(path, sizeof(path));
			}

			if (parse_success)
			{
				if (version > _last_jms_version_without_instances)
				{
					char string[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
					char const *material_name = string;

					/* "(slot) name" */
					parse_success = parse_success && parse_string(string, sizeof(string));
					if (parse_success)
					{
						if (string[0] == '(')
						{
							char const *slot_end = strchr(string, ')');

							if (slot_end)
							{
								material_name = slot_end + 1;
								while (isspace(*material_name))
								{
									material_name++;
								}
							}
						}

						csstrnzcpy(material->name, material_name, sizeof(material->name));
					}
				}
				else
				{
					csstrnzcpy(material->name, tag_name_strip_path(path), sizeof(material->name));
				}
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_markers()
{
	long marker_count;

	match_assert(THIS_FILE, 281, parse_success);

	parse_success = parse_success && parse_count("marker", &marker_count);
	if (parse_success)
	{
		long marker_index;

		markers.resize_fill(marker_count, NONE);
		for (marker_index = 0; parse_success && marker_index < marker_count; marker_index++)
		{
			intermediate_marker *marker = markers.get_element(marker_index);
			long region_index;

			parse_success = parse_success && parse_string(marker->name, sizeof(marker->name));
			if (parse_success && version <= _last_jms_version_without_worldspace_nodes && version > _last_jms_version_without_regions)
			{
				parse_integer(&region_index);
			}
			parse_success = parse_success && parse_integer(&marker->node_index);
			parse_success = parse_success && parse_real_orientation(&marker->orientation);
			if (parse_success && version > _last_jms_version_without_marker_radius)
			{
				parse_success = parse_success && parse_real(&marker->orientation.scale);
				marker->orientation.scale *= JMS_WORLD_UNITS_PER_CENTIMETER;
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_instance_paths()
{
	match_assert(THIS_FILE, 329, parse_success);

	if (version > _last_jms_version_without_instances)
	{
		long xref_path_count;

		parse_success = parse_success && parse_count("instance path", &xref_path_count);
		if (parse_success)
		{
			long path_index;

			instance_paths.resize_fill(xref_path_count, NONE);
			for (path_index = 0; parse_success && path_index < xref_path_count; path_index++)
			{
				intermediate_instance_path *path = instance_paths.get_element(path_index);

				parse_success = parse_success && parse_string(path->path, sizeof(path->path));
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_instance_markers()
{
	match_assert(THIS_FILE, 358, parse_success);

	if (version > _last_jms_version_without_instances)
	{
		long xref_marker_count;

		parse_success = parse_success && parse_count("instance marker", &xref_marker_count);
		if (parse_success)
		{
			long marker_index;

			instance_markers.resize_fill(xref_marker_count, NONE);
			for (marker_index = 0; parse_success && marker_index < xref_marker_count; marker_index++)
			{
				intermediate_instance_marker *marker = instance_markers.get_element(marker_index);

				parse_success = parse_success && parse_string(marker->name, sizeof(marker->name));
				if (parse_success && version > _last_jms_version_without_instance_identifiers)
				{
					parse_success = parse_success && parse_integer(&marker->unique_identifier);
				}
				parse_success = parse_success && parse_integer(&marker->path_index);
				parse_success = parse_success && parse_real_orientation(&marker->orientation);
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_regions()
{
	if (version <= _last_jms_version_without_worldspace_nodes)
	{
		long region_count;
		long region_index;

		match_assert(THIS_FILE, 403, parse_success);

		parse_success = parse_success && parse_count("region", &region_count);
		for (region_index = 0; parse_success && region_index < region_count; region_index++)
		{
			char region_name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];

			parse_success = parse_success && parse_string(region_name, sizeof(region_name));
		}
	}
	else
	{
		match_vassert(THIS_FILE, 417, false, "regions are no longer used");
	}

	return parse_success;
}

bool intermediate_geometry::parse_vertices()
{
	long vertex_count;

	match_assert(THIS_FILE, 429, parse_success);

	parse_success = parse_success && parse_count("vertex", &vertex_count);
	if (parse_success)
	{
		long vertex_index;

		vertices.resize_fill(vertex_count, NONE);
		for (vertex_index = 0; parse_success && vertex_index < vertex_count; vertex_index++)
		{
			intermediate_vertex *vertex = vertices.get_element(vertex_index);
			long region_index;

			if (version <= _last_jms_version_without_regions)
			{
				parse_success = parse_success && parse_integer(&region_index);
			}

			if (parse_success)
			{
				long index;

				csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
				csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));

				if (version <= _last_jms_version_without_worldspace_nodes)
				{
					parse_success = parse_success && parse_integer(&vertex->node_indices[0]);
					if (version > _last_jms_version_without_multiple_node_weights)
					{
						parse_real(&vertex->node_weights[0]);
					}
				}

				parse_success = parse_success && parse_real_point3d(&vertex->position);
				parse_success = parse_success && parse_real_vector3d(&vertex->normal);

				if (version <= _last_jms_version_without_worldspace_nodes)
				{
					parse_success = parse_success && parse_integer(&vertex->node_indices[1]);
					parse_success = parse_success && parse_real(&vertex->node_weights[1]);
					if (parse_success)
					{
						if (version > _last_jms_version_without_multiple_node_weights)
						{
							for (index = 2; parse_success && index < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; index++)
							{
								parse_success = parse_success && parse_integer(&vertex->node_indices[index]);
								parse_success = parse_success && parse_real(&vertex->node_weights[index]);
							}
						}
						else
						{
							vertex->node_weights[0] = 1.0f - vertex->node_weights[1];
							for (index = 2; index < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; index++)
							{
								vertex->node_indices[index] = NONE;
								vertex->node_weights[index] = 0.0f;
							}
						}
					}

					parse_success = parse_success && parse_real_texcoord(&vertex->texcoords[0]);
					if (parse_success)
					{
						if (version > _last_jms_version_without_multiple_texcoords)
						{
							for (index = 1; parse_success && index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; index++)
							{
								parse_success = parse_success && parse_real_texcoord(&vertex->texcoords[index]);
							}
						}
						else
						{
							vertex->texcoords[1] = *global_origin2d;
							vertex->texcoords[2] = *global_origin2d;
							vertex->texcoords[3] = *global_origin2d;
						}
					}

					if (version > _last_jms_version_without_vertex_flags)
					{
						long flags;

						parse_success = parse_success && parse_integer(&flags);
					}
				}
				else
				{
					long influences_count;
					long texcoord_count;

					parse_success = parse_success && parse_integer(&influences_count);
					for (index = 0; parse_success && index < influences_count; index++)
					{
						parse_success = parse_success && parse_integer(&vertex->node_indices[index]);
						parse_success = parse_success && parse_real(&vertex->node_weights[index]);
					}
					for (; index < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; index++)
					{
						vertex->node_indices[index] = NONE;
						vertex->node_weights[index] = 0.0f;
					}

					parse_success = parse_success && parse_integer(&texcoord_count);
					for (index = 0; parse_success && index < texcoord_count; index++)
					{
						parse_success = parse_success && parse_real_texcoord(&vertex->texcoords[index]);
					}
					for (; index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; index++)
					{
						vertex->texcoords[index].x = 0.0f;
						vertex->texcoords[index].y = 1.0f;
					}
				}
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_triangles()
{
	long triangle_count;

	match_assert(THIS_FILE, 589, parse_success);

	parse_success = parse_success && parse_count("triangle", &triangle_count);
	if (parse_success)
	{
		long triangle_index;

		triangles.resize_fill(triangle_count, NONE);
		for (triangle_index = 0; parse_success && triangle_index < triangle_count; triangle_index++)
		{
			intermediate_triangle *triangle = triangles.get_element(triangle_index);
			long region_index;

			if (version <= _last_jms_version_without_worldspace_nodes && version > _last_jms_version_without_regions)
			{
				parse_success = parse_success && parse_integer(&region_index);
			}
			parse_success = parse_success && parse_integer(&triangle->material_index);
			parse_success = parse_success && parse_integer(&triangle->vertex_indices[0]);
			parse_success = parse_success && parse_integer(&triangle->vertex_indices[1]);
			parse_success = parse_success && parse_integer(&triangle->vertex_indices[2]);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_integer(long *result)
{
	char string[MAXIMUM_JMS_NUMBER_LENGTH];

	match_assert(THIS_FILE, 627, parse_success);
	match_assert(THIS_FILE, 628, result);

	parse_success = parse_success && parse_string(string, sizeof(string));
	if (parse_success)
	{
		*result = atoi(string);
	}

	return parse_success;
}

bool intermediate_geometry::parse_count(char const *type_string, long *result)
{
	match_assert(THIS_FILE, 644, parse_success);
	match_assert(THIS_FILE, 645, type_string);
	match_assert(THIS_FILE, 646, result);

	parse_success = parse_success && parse_integer(result);
	if (parse_success && *result < 0)
	{
		_snprintf(parse_error, sizeof(parse_error), "invalid %s count %d", type_string, *result);
		parse_success = false;
	}

	return parse_success;
}

bool intermediate_geometry::parse_real(real *result)
{
	char string[MAXIMUM_JMS_NUMBER_LENGTH];

	match_assert(THIS_FILE, 667, parse_success);
	match_assert(THIS_FILE, 668, result);

	parse_success = parse_success && parse_string(string, sizeof(string));
	if (parse_success)
	{
		*result = (real)atof(string);
	}

	return parse_success;
}

bool intermediate_geometry::parse_real_vector3d(real_vector3d *result)
{
	match_assert(THIS_FILE, 683, parse_success);
	match_assert(THIS_FILE, 684, result);

	parse_success = parse_success && parse_real(&result->i);
	parse_success = parse_success && parse_real(&result->j);
	parse_success = parse_success && parse_real(&result->k);

	return parse_success;
}

bool intermediate_geometry::parse_real_point3d(real_point3d *result)
{
	match_assert(THIS_FILE, 696, parse_success);
	match_assert(THIS_FILE, 697, result);

	parse_success = parse_success && parse_real(&result->x);
	parse_success = parse_success && parse_real(&result->y);
	parse_success = parse_success && parse_real(&result->z);
	if (parse_success)
	{
		result->x *= JMS_WORLD_UNITS_PER_CENTIMETER;
		result->y *= JMS_WORLD_UNITS_PER_CENTIMETER;
		result->z *= JMS_WORLD_UNITS_PER_CENTIMETER;
	}

	return parse_success;
}

bool intermediate_geometry::parse_real_orientation(real_orientation *result)
{
	bool right_handed = version > _last_jms_version_without_worldspace_nodes;

	match_assert(THIS_FILE, 719, parse_success);
	match_assert(THIS_FILE, 720, result);

	parse_success = parse_success && parse_real_vector3d(&result->rotation.v);
	parse_success = parse_success && parse_real(&result->rotation.w);
	parse_success = parse_success && parse_real_point3d(&result->translation);
	if (parse_success)
	{
		if (right_handed != true)
		{
			result->rotation.v.i = -result->rotation.v.i;
			result->rotation.v.j = -result->rotation.v.j;
			result->rotation.v.k = -result->rotation.v.k;
		}
		quaternion_normalize(&result->rotation);
		result->scale = 1.0f;
	}

	return parse_success;
}

bool intermediate_geometry::parse_real_texcoord(real_point2d *result)
{
	match_assert(THIS_FILE, 745, parse_success);
	match_assert(THIS_FILE, 746, result);

	parse_success = parse_success && parse_real(&result->x);
	parse_success = parse_success && parse_real(&result->y);
	if (parse_success)
	{
		result->y = 1.0f - result->y;
	}

	return parse_success;
}

void intermediate_geometry::parse_string_begin(char *string)
{
	match_assert(THIS_FILE, 764, parse_success);

	parse_string_ptr = string;
}

bool intermediate_geometry::parse_string(char *result, long length)
{
	char *token;
	char *token_end;

	match_assert(THIS_FILE, 778, parse_success);
	match_assert(THIS_FILE, 779, parse_string_ptr);
	match_assert(THIS_FILE, 780, result);
	match_assert(THIS_FILE, 781, length>=0);

	do
	{
		char *string;

		token_end = strpbrk(parse_string_ptr, "\n\r");
		string = parse_string_ptr;
		token = parse_string_ptr;
		parse_string_ptr = NULL;

		while (string != token_end && isspace(*string))
		{
			string++;
		}

		if (*string == ';')
		{
			/* a comment takes the whole line */
			if (token_end)
			{
				parse_string_ptr = token_end + strspn(token_end, "\n\r");
			}
		}
		else
		{
			char *new_token_end = strpbrk(token, "\n\r\t");

			if (new_token_end)
			{
				match_assert(THIS_FILE, 816, !new_token_end || new_token_end<=token_end);

				*new_token_end = '\0';
				new_token_end++;
				parse_string_ptr = new_token_end + strspn(new_token_end, "\n\r\t");
			}
			break;
		}
	}
	while (token);

	if (token)
	{
		bool found_character;
		long index;

		csstrnzcpy(result, token, length);
		csstrlwr(result);

		/* no spaces at the end */
		found_character = false;
		for (index = strlen(result) - 1; index >= 0; index--)
		{
			if (!isprint(result[index]))
			{
				result[index] = '_';
			}

			if (isspace(result[index]))
			{
				if (!found_character)
				{
					result[index] = '\0';
				}
			}
			else
			{
				found_character = true;
			}
		}

		if (!strlen(result))
		{
			csstrnzcpy(result, "<empty string>", length);
		}
	}
	else
	{
		_snprintf(parse_error, sizeof(parse_error), "unexpected end of file during parse");
		parse_success = false;
	}

	return parse_success;
}

bool intermediate_geometry::parse_spheres()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 879, parse_success);

	result = parse_success && parse_count("spheres", &object_count);
	if (result)
	{
		long sphere_index;

		spheres.resize_fill(object_count, NONE);
		for (sphere_index = 0; parse_success && sphere_index < object_count; sphere_index++)
		{
			intermediate_sphere *sphere = spheres.get_element(sphere_index);

			parse_success = parse_success && parse_string(sphere->name, sizeof(sphere->name));
			parse_success = parse_success && parse_integer(&sphere->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && parse_integer(&sphere->material_index);
			}
			else
			{
				sphere->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&sphere->orientation);
			parse_success = parse_success && parse_real(&sphere->radius);

			sphere->radius *= JMS_WORLD_UNITS_PER_CENTIMETER;
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_boxes()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 921, parse_success);

	result = parse_success && parse_count("boxes", &object_count);
	if (result)
	{
		long box_index;

		boxes.resize_fill(object_count, NONE);
		for (box_index = 0; parse_success && box_index < object_count; box_index++)
		{
			intermediate_box *box = boxes.get_element(box_index);

			parse_success = parse_success && parse_string(box->name, sizeof(box->name));
			parse_success = parse_success && parse_integer(&box->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && parse_integer(&box->material_index);
			}
			else
			{
				box->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&box->orientation);
			parse_success = parse_success && parse_real(&box->width);
			parse_success = parse_success && parse_real(&box->length);
			parse_success = parse_success && parse_real(&box->height);

			box->width *= JMS_WORLD_UNITS_PER_CENTIMETER;
			box->length *= JMS_WORLD_UNITS_PER_CENTIMETER;
			box->height *= JMS_WORLD_UNITS_PER_CENTIMETER;
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_capsules()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 968, parse_success);

	result = parse_success && parse_count("capsules", &object_count);
	if (result)
	{
		long capsule_index;

		capsules.resize_fill(object_count, NONE);
		for (capsule_index = 0; parse_success && capsule_index < object_count; capsule_index++)
		{
			intermediate_capsule *capsule = capsules.get_element(capsule_index);

			parse_success = parse_success && parse_string(capsule->name, sizeof(capsule->name));
			parse_success = parse_success && parse_integer(&capsule->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && parse_integer(&capsule->material_index);
			}
			else
			{
				capsule->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&capsule->orientation);
			parse_success = parse_success && parse_real(&capsule->height);
			parse_success = parse_success && parse_real(&capsule->radius);

			capsule->height *= JMS_WORLD_UNITS_PER_CENTIMETER;
			capsule->radius *= JMS_WORLD_UNITS_PER_CENTIMETER;
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_convex_shapes()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 1012, parse_success);

	result = parse_success && parse_count("convex shapes", &object_count);
	if (result)
	{
		long convex_shape_index;

		convex_shapes.resize_fill(object_count, NONE);
		for (convex_shape_index = 0; parse_success && convex_shape_index < object_count; convex_shape_index++)
		{
			intermediate_convex_shape *convex_shape = convex_shapes.get_element(convex_shape_index);
			long total_vertices;
			long point_index;

			parse_success = parse_success && parse_string(convex_shape->name, sizeof(convex_shape->name));
			parse_success = parse_success && parse_integer(&convex_shape->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && parse_integer(&convex_shape->material_index);
			}
			else
			{
				convex_shape->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&convex_shape->orientation);
			parse_success = parse_success && parse_integer(&total_vertices);

			convex_shape->points.resize_fill(total_vertices, NONE);
			for (point_index = 0; parse_success && point_index < total_vertices; point_index++)
			{
				real_point3d *point = convex_shape->points.get_element(point_index);

				parse_success = parse_success && parse_real_point3d(point);
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_hinge_constraints()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 1062, parse_success);

	result = parse_success && parse_count("hinges", &object_count);
	if (result)
	{
		long constraint_index;

		hinge_constraints.resize_fill(object_count, NONE);
		for (constraint_index = 0; parse_success && constraint_index < object_count; constraint_index++)
		{
			intermediate_hinge_constraint *constraint = hinge_constraints.get_element(constraint_index);

			parse_success = parse_success && parse_integer(&constraint->node_index_a);
			parse_success = parse_success && parse_integer(&constraint->node_index_b);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_a);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_b);
			parse_success = parse_success && parse_real(&constraint->minimum_twist);
			parse_success = parse_success && parse_real(&constraint->maximum_twist);
			parse_success = parse_success && parse_real(&constraint->minimum_cone);
			parse_success = parse_success && parse_real(&constraint->maximum_cone);
			parse_success = parse_success && parse_real(&constraint->minimum_plane);
			parse_success = parse_success && parse_real(&constraint->maximum_plane);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_ragdoll_constraints()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 1097, parse_success);

	result = parse_success && parse_count("ragdolls", &object_count);
	if (result)
	{
		long constraint_index;

		ragdoll_constraints.resize_fill(object_count, NONE);
		for (constraint_index = 0; parse_success && constraint_index < object_count; constraint_index++)
		{
			intermediate_ragdoll_constraint *constraint = ragdoll_constraints.get_element(constraint_index);

			parse_success = parse_success && parse_integer(&constraint->node_index_a);
			parse_success = parse_success && parse_integer(&constraint->node_index_b);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_a);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_b);
			parse_success = parse_success && parse_integer(&constraint->is_limited);
			parse_success = parse_success && parse_real(&constraint->friction_limit);
			parse_success = parse_success && parse_real(&constraint->minimum_angle);
			parse_success = parse_success && parse_real(&constraint->maximum_angle);
		}
	}

	return parse_success;
}
