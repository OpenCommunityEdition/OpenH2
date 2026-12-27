/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "math/real_math.h"
#include "tag_files/tag_files.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\intermediate_geometry\\intermediate_geometry_jms.cpp"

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
	_last_jms_version_without_instance_names,
	_last_jms_version_without_bounding_spheres,
	_last_jms_version_without_vehicle_constraints,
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
	_last_jms_version_without_instance_names,
	_last_jms_version_without_bounding_spheres,
	_last_jms_version_without_vehicle_constraints,
};

/* ---------- code */

bool intermediate_geometry::parse()
{
	unsigned long data_size;
	wchar_t *file_data = (wchar_t *)file_read_into_memory_with_null_padding(&file, &data_size, sizeof(wchar_t));

	parse_success = true;
	if (file_data)
	{
		string_parser.set_text(file_data);

		parse_success = parse_success && parse_version();
		if (parse_success)
		{
			csmemset(&format, 0, sizeof(format));
			if (version > _last_jms_version_without_worldspace_nodes)
			{
				format.worldspace_nodes = true;
				format.unknown_1 = true;
			}

			parse_success = parse_success && parse_nodes();
			if (!TEST_FLAG(flags, _intermediate_geometry_nodes_only_bit))
			{
				parse_success = parse_success && parse_materials();
				parse_success = parse_success && parse_markers();
				parse_success = parse_success && parse_instance_paths();
				parse_success = parse_success && parse_instance_markers();
				if (version <= _last_jms_version_without_worldspace_nodes)
				{
					parse_success = parse_success && parse_regions();
				}
				parse_success = parse_success && parse_vertices();
				parse_success = parse_success && parse_triangles();
				if (version > _last_jms_version_without_physics)
				{
					parse_success = parse_success && parse_spheres();
					parse_success = parse_success && parse_boxes();
					parse_success = parse_success && parse_capsules();
					parse_success = parse_success && parse_convex_shapes();
					parse_success = parse_success && parse_ragdoll_constraints();
					parse_success = parse_success && parse_hinge_constraints();
					if (version > _last_jms_version_without_vehicle_constraints)
					{
						parse_success = parse_success && parse_car_wheel_constraints();
						parse_success = parse_success && parse_point_to_point_constraints();
						parse_success = parse_success && parse_prismatic_constraints();
					}
				}
				parse_success = parse_success && build_bounding_sphere();
			}
		}

		if (!parse_success)
		{
			char const *string_parser_error = string_parser.get_error();

			if (parse_error[0])
			{
				error(_error_silent, c_string_resource(2990).c_str(), c_string_converter(parse_error).get_wide());
			}
			else if (string_parser_error[0])
			{
				error(_error_silent, c_string_resource(2990).c_str(), c_string_converter(string_parser_error).get_wide());
			}
			else
			{
				error(_error_silent, c_string_resource(3666).c_str());
			}
		}

		match_free(THIS_FILE, 124, file_data);
	}

	return parse_success;
}

bool intermediate_geometry::parse_version()
{
	wchar_t version_string[MAXIMUM_JMS_NUMBER_LENGTH];

	match_assert(THIS_FILE, 135, parse_success);

	parse_success = parse_success && string_parser.get_string(version_string, NUMBEROF(version_string));
	if (parse_success)
	{
		bool known_version = false;
		long version_index;

		version = _wtoi(version_string);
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
			csnzprintf(parse_error, sizeof(parse_error), "JMS '%s' has unknown version '%s'", name, version_string);
			parse_success = false;
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_nodes()
{
	long node_list_checksum;
	long node_count;

	match_assert(THIS_FILE, 190, parse_success);

	if (version <= _last_jms_version_without_worldspace_nodes)
	{
		parse_success = parse_success && string_parser.get_long(&node_list_checksum);
	}

	parse_success = parse_success && string_parser.get_count("node", &node_count);
	if (parse_success)
	{
		long node_index;

		nodes.resize_fill(node_count, NONE);
		for (node_index = 0; parse_success && node_index < node_count; node_index++)
		{
			intermediate_node *node = nodes.get_element(node_index);

			parse_success = parse_success && string_parser.get_string(node->name, NUMBEROF(node->name));
			if (version <= _last_jms_version_without_worldspace_nodes)
			{
				parse_success = parse_success && string_parser.get_long(&node->first_child_node_index);
				parse_success = parse_success && string_parser.get_long(&node->next_sibling_node_index);
				node->parent_node_index = NONE;
			}
			else
			{
				parse_success = parse_success && string_parser.get_long(&node->parent_node_index);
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

	match_assert(THIS_FILE, 238, parse_success);

	parse_success = parse_success && string_parser.get_count("material", &material_count);
	if (parse_success)
	{
		long material_index;

		materials.resize_fill(material_count, NONE);
		for (material_index = 0; parse_success && material_index < material_count; material_index++)
		{
			intermediate_material *material = materials.get_element(material_index);
			wchar_t path[MAXIMUM_INTERMEDIATE_PATH_LENGTH] = L"\n";

			parse_success = parse_success && string_parser.get_string(material->shader_name, NUMBEROF(material->shader_name));
			if (version <= _last_jms_version_without_worldspace_nodes)
			{
				parse_success = parse_success && string_parser.get_string(path, NUMBEROF(path));
			}

			if (parse_success)
			{
				if (version > _last_jms_version_without_instances)
				{
					wchar_t material_name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];
					wchar_t const *name = material_name;

					/* "(slot) name" */
					parse_success = parse_success && string_parser.get_string(material_name, NUMBEROF(material_name));
					if (parse_success)
					{
						if (material_name[0] == '(')
						{
							wchar_t const *slot_end = wcschr(material_name, ')');

							if (slot_end)
							{
								name = slot_end + 1;
								while (isspace(*name))
								{
									name++;
								}
							}
						}

						csstrnzcpy(material->name, name, NUMBEROF(material->name));
					}
				}
				else
				{
					csstrnzcpy(material->name, tag_name_strip_path(path), NUMBEROF(material->name));
				}
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_markers()
{
	long marker_count;

	match_assert(THIS_FILE, 308, parse_success);

	parse_success = parse_success && string_parser.get_count("marker", &marker_count);
	if (parse_success)
	{
		long marker_index;

		markers.resize_fill(marker_count, NONE);
		for (marker_index = 0; parse_success && marker_index < marker_count; marker_index++)
		{
			intermediate_marker *marker = markers.get_element(marker_index);
			long region_index;

			csstrnzcpy(marker->jms_name, name, NUMBEROF(marker->jms_name));
			parse_success = parse_success && string_parser.get_string(marker->name, NUMBEROF(marker->name));
			if (parse_success && version <= _last_jms_version_without_worldspace_nodes && version > _last_jms_version_without_regions)
			{
				string_parser.get_long(&region_index);
			}
			parse_success = parse_success && string_parser.get_long(&marker->node_index);
			parse_success = parse_success && parse_real_orientation(&marker->orientation);
			if (parse_success && version > _last_jms_version_without_marker_radius)
			{
				parse_success = parse_success && string_parser.get_real(&marker->orientation.scale);
				marker->orientation.scale *= JMS_WORLD_UNITS_PER_CENTIMETER;
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_instance_paths()
{
	match_assert(THIS_FILE, 359, parse_success);

	if (version > _last_jms_version_without_instances)
	{
		long xref_path_count;

		parse_success = parse_success && string_parser.get_count("xref path", &xref_path_count);
		if (parse_success)
		{
			long path_index;

			instance_paths.resize_fill(xref_path_count, NONE);
			for (path_index = 0; parse_success && path_index < xref_path_count; path_index++)
			{
				intermediate_instance_path *path = instance_paths.get_element(path_index);

				parse_success = parse_success && string_parser.get_string(path->path, NUMBEROF(path->path));
				if (version > _last_jms_version_without_instance_names)
				{
					parse_success = parse_success && string_parser.get_string(path->name, NUMBEROF(path->name));
				}
				else if (parse_success)
				{
					char source_name[k_maximum_filename_length];
					s_file_reference source_file;
					char path_char[k_maximum_filename_length];

					if (!WideCharToMultiByte(CP_UTF8, 0, path->path, -1, path_char, sizeof(path_char), NULL, NULL))
					{
						match_assert(THIS_FILE, 390, false);
					}

					file_reference_create_from_path(&source_file, path_char, false);
					file_reference_get_name(&source_file, FLAG(_name_filename_bit), source_name);

					/* an original bug: this was meant for the name, which stays empty */
					if (!MultiByteToWideChar(CP_UTF8, 0, source_name, -1, path->path, NUMBEROF(path->path)))
					{
						match_assert(THIS_FILE, 398, false);
					}
				}
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_instance_markers()
{
	match_assert(THIS_FILE, 411, parse_success);

	if (version > _last_jms_version_without_instances)
	{
		long xref_marker_count;

		parse_success = parse_success && string_parser.get_count("xref marker", &xref_marker_count);
		if (parse_success)
		{
			long marker_index;

			instance_markers.resize_fill(xref_marker_count, NONE);
			for (marker_index = 0; parse_success && marker_index < xref_marker_count; marker_index++)
			{
				intermediate_instance_marker *marker = instance_markers.get_element(marker_index);

				parse_success = parse_success && string_parser.get_string(marker->name, NUMBEROF(marker->name));
				if (parse_success && version > _last_jms_version_without_instance_identifiers)
				{
					parse_success = parse_success && string_parser.get_long(&marker->unique_identifier);
				}
				parse_success = parse_success && string_parser.get_long(&marker->path_index);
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

		match_assert(THIS_FILE, 456, parse_success);

		parse_success = parse_success && string_parser.get_count("region", &region_count);
		for (region_index = 0; parse_success && region_index < region_count; region_index++)
		{
			wchar_t region_name[MAXIMUM_INTERMEDIATE_NAME_LENGTH];

			parse_success = parse_success && string_parser.get_string(region_name, NUMBEROF(region_name));
		}
	}
	else
	{
		match_vassert(THIS_FILE, 470, false, "regions are no longer used");
	}

	return parse_success;
}

bool intermediate_geometry::parse_vertices()
{
	long vertex_count;

	match_assert(THIS_FILE, 482, parse_success);

	parse_success = parse_success && string_parser.get_count("vertex", &vertex_count);
	if (parse_success)
	{
		long vertex_index;

		vertices.resize_fill(vertex_count, NONE);
		for (vertex_index = 0; parse_success && vertex_index < vertex_count; vertex_index++)
		{
			intermediate_vertex *vertex = vertices.get_element(vertex_index);
			long region_index;

			if (version > _last_jms_version_without_regions)
			{
			}
			else
			{
				parse_success = parse_success && string_parser.get_long(&region_index);
			}

			if (parse_success)
			{
				csmemset(vertex->node_indices, NONE, sizeof(vertex->node_indices));
				csmemset(vertex->node_weights, 0, sizeof(vertex->node_weights));

				if (version <= _last_jms_version_without_worldspace_nodes)
				{
					parse_success = parse_success && string_parser.get_long(&vertex->node_indices[0]);
					if (version > _last_jms_version_without_multiple_node_weights)
					{
						string_parser.get_real(&vertex->node_weights[0]);
					}
				}

				parse_success = parse_success && parse_real_point3d(&vertex->position);
				parse_success = parse_success && parse_real_vector3d(&vertex->normal);

				if (version <= _last_jms_version_without_worldspace_nodes)
				{
					parse_success = parse_success && string_parser.get_long(&vertex->node_indices[1]);
					parse_success = parse_success && string_parser.get_real(&vertex->node_weights[1]);
					if (parse_success)
					{
						if (version > _last_jms_version_without_multiple_node_weights)
						{
							for (long index = 2; parse_success && index < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; index++)
							{
								parse_success = parse_success && string_parser.get_long(&vertex->node_indices[index]);
								parse_success = parse_success && string_parser.get_real(&vertex->node_weights[index]);
							}
						}
						else
						{
							vertex->node_weights[0] = 1.0f - vertex->node_weights[1];
							for (long index = 2; index < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; index++)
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
							for (long index = 1; parse_success && index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; index++)
							{
								parse_success = parse_success && parse_real_texcoord(&vertex->texcoords[index]);
							}
						}
						else
						{
							for (long index = 1; index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; index++)
							{
								vertex->texcoords[index] = *global_origin2d;
							}
						}
					}

					if (version > _last_jms_version_without_vertex_flags)
					{
						long flags;

						parse_success = parse_success && string_parser.get_long(&flags);
					}
				}
				else
				{
					{
						long influences_count;
						long influence_index;

						parse_success = parse_success && string_parser.get_long(&influences_count);
						for (influence_index = 0; parse_success && influence_index < influences_count; influence_index++)
						{
							parse_success = parse_success && string_parser.get_long(&vertex->node_indices[influence_index]);
							parse_success = parse_success && string_parser.get_real(&vertex->node_weights[influence_index]);
						}
						for (; influence_index < MAXIMUM_NODES_PER_INTERMEDIATE_VERTEX; influence_index++)
						{
							vertex->node_indices[influence_index] = NONE;
							vertex->node_weights[influence_index] = 0.0f;
						}
					}
					{
						long texcoord_count;
						long texcoord_index;

						parse_success = parse_success && string_parser.get_long(&texcoord_count);
						for (texcoord_index = 0; parse_success && texcoord_index < texcoord_count; texcoord_index++)
						{
							parse_success = parse_success && parse_real_texcoord(&vertex->texcoords[texcoord_index]);
						}
						for (; texcoord_index < MAXIMUM_TEXCOORDS_PER_INTERMEDIATE_VERTEX; texcoord_index++)
						{
							vertex->texcoords[texcoord_index].x = 0.0f;
							vertex->texcoords[texcoord_index].y = 1.0f;
						}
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

	match_assert(THIS_FILE, 642, parse_success);

	parse_success = parse_success && string_parser.get_count("triangle", &triangle_count);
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
				parse_success = parse_success && string_parser.get_long(&region_index);
			}
			parse_success = parse_success && string_parser.get_long(&triangle->material_index);
			parse_success = parse_success && string_parser.get_long(&triangle->vertex_indices[0]);
			parse_success = parse_success && string_parser.get_long(&triangle->vertex_indices[1]);
			parse_success = parse_success && string_parser.get_long(&triangle->vertex_indices[2]);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_real_vector3d(real_vector3d *result)
{
	match_assert(THIS_FILE, 678, parse_success);
	match_assert(THIS_FILE, 679, result);

	parse_success = parse_success && string_parser.get_real(&result->i);
	parse_success = parse_success && string_parser.get_real(&result->j);
	parse_success = parse_success && string_parser.get_real(&result->k);

	return parse_success;
}

bool intermediate_geometry::parse_real_point3d(real_point3d *result)
{
	match_assert(THIS_FILE, 691, parse_success);
	match_assert(THIS_FILE, 692, result);

	parse_success = parse_success && string_parser.get_real(&result->x);
	parse_success = parse_success && string_parser.get_real(&result->y);
	parse_success = parse_success && string_parser.get_real(&result->z);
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
	bool const engine_right_handed = true;
	bool right_handed = version > _last_jms_version_without_worldspace_nodes;

	match_assert(THIS_FILE, 715, parse_success);
	match_assert(THIS_FILE, 716, result);

	parse_success = parse_success && parse_real_vector3d(&result->rotation.v);
	parse_success = parse_success && string_parser.get_real(&result->rotation.w);
	parse_success = parse_success && parse_real_point3d(&result->translation);
	if (parse_success)
	{
		if (right_handed != engine_right_handed)
		{
			negate_vector3d(&result->rotation.v, &result->rotation.v);
		}
		quaternion_normalize(&result->rotation);
		result->scale = 1.0f;
	}

	return parse_success;
}

bool intermediate_geometry::parse_real_texcoord(real_point2d *result)
{
	match_assert(THIS_FILE, 741, parse_success);
	match_assert(THIS_FILE, 742, result);

	parse_success = parse_success && string_parser.get_real(&result->x);
	parse_success = parse_success && string_parser.get_real(&result->y);
	if (parse_success)
	{
		result->y = 1.0f - result->y;
	}

	return parse_success;
}

bool intermediate_geometry::parse_spheres()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 761, parse_success);

	result = parse_success && string_parser.get_count("spheres", &object_count);
	if (result)
	{
		long sphere_index;

		spheres.resize_fill(object_count, NONE);
		for (sphere_index = 0; parse_success && sphere_index < object_count; sphere_index++)
		{
			intermediate_sphere *sphere = spheres.get_element(sphere_index);

			parse_success = parse_success && string_parser.get_string(sphere->name, NUMBEROF(sphere->name));
			parse_success = parse_success && string_parser.get_long(&sphere->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && string_parser.get_long(&sphere->material_index);
			}
			else
			{
				sphere->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&sphere->orientation);
			parse_success = parse_success && string_parser.get_real(&sphere->radius);

			sphere->radius *= JMS_WORLD_UNITS_PER_CENTIMETER;
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_boxes()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 803, parse_success);

	result = parse_success && string_parser.get_count("boxes", &object_count);
	if (result)
	{
		long box_index;

		boxes.resize_fill(object_count, NONE);
		for (box_index = 0; parse_success && box_index < object_count; box_index++)
		{
			intermediate_box *box = boxes.get_element(box_index);

			parse_success = parse_success && string_parser.get_string(box->name, NUMBEROF(box->name));
			parse_success = parse_success && string_parser.get_long(&box->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && string_parser.get_long(&box->material_index);
			}
			else
			{
				box->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&box->orientation);
			parse_success = parse_success && string_parser.get_real(&box->width);
			parse_success = parse_success && string_parser.get_real(&box->length);
			parse_success = parse_success && string_parser.get_real(&box->height);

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

	match_assert(THIS_FILE, 850, parse_success);

	result = parse_success && string_parser.get_count("pills", &object_count);
	if (result)
	{
		long capsule_index;

		capsules.resize_fill(object_count, NONE);
		for (capsule_index = 0; parse_success && capsule_index < object_count; capsule_index++)
		{
			intermediate_capsule *capsule = capsules.get_element(capsule_index);

			parse_success = parse_success && string_parser.get_string(capsule->name, NUMBEROF(capsule->name));
			parse_success = parse_success && string_parser.get_long(&capsule->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && string_parser.get_long(&capsule->material_index);
			}
			else
			{
				capsule->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&capsule->orientation);
			parse_success = parse_success && string_parser.get_real(&capsule->height);
			parse_success = parse_success && string_parser.get_real(&capsule->radius);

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

	match_assert(THIS_FILE, 894, parse_success);

	result = parse_success && string_parser.get_count("convex shapes", &object_count);
	if (result)
	{
		long convex_shape_index;

		convex_shapes.resize_fill(object_count, NONE);
		for (convex_shape_index = 0; parse_success && convex_shape_index < object_count; convex_shape_index++)
		{
			intermediate_convex_shape *convex_shape = convex_shapes.get_element(convex_shape_index);

			parse_success = parse_success && string_parser.get_string(convex_shape->name, NUMBEROF(convex_shape->name));
			parse_success = parse_success && string_parser.get_long(&convex_shape->node_index);
			if (version > _last_jms_version_without_physics_materials)
			{
				parse_success = parse_success && string_parser.get_long(&convex_shape->material_index);
			}
			else
			{
				convex_shape->material_index = NONE;
			}
			parse_success = parse_success && parse_real_orientation(&convex_shape->orientation);

			long total_vertices = 0;
			long point_index;

			parse_success = parse_success && string_parser.get_long(&total_vertices);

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

	match_assert(THIS_FILE, 944, parse_success);

	result = parse_success && string_parser.get_count("hinges", &object_count);
	if (result)
	{
		long constraint_index;

		hinge_constraints.resize_fill(object_count, NONE);
		for (constraint_index = 0; parse_success && constraint_index < object_count; constraint_index++)
		{
			intermediate_hinge_constraint *constraint = hinge_constraints.get_element(constraint_index);

			parse_success = parse_success && string_parser.get_string(constraint->name, NUMBEROF(constraint->name));
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_a);
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_b);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_a);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_b);
			parse_success = parse_success && string_parser.get_long(&constraint->is_limited);
			parse_success = parse_success && string_parser.get_real(&constraint->friction_limit);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_angle);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_angle);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_ragdoll_constraints()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 978, parse_success);

	result = parse_success && string_parser.get_count("ragdolls", &object_count);
	if (result)
	{
		long constraint_index;

		ragdoll_constraints.resize_fill(object_count, NONE);
		for (constraint_index = 0; parse_success && constraint_index < object_count; constraint_index++)
		{
			intermediate_ragdoll_constraint *constraint = ragdoll_constraints.get_element(constraint_index);

			parse_success = parse_success && string_parser.get_string(constraint->name, NUMBEROF(constraint->name));
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_a);
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_b);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_a);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_b);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_twist);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_twist);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_cone);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_cone);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_plane);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_plane);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_car_wheel_constraints()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 1014, parse_success);

	result = parse_success && string_parser.get_count("car_wheel", &object_count);
	if (result)
	{
		long constraint_index;

		car_wheel_constraints.resize_fill(object_count, NONE);
		for (constraint_index = 0; parse_success && constraint_index < object_count; constraint_index++)
		{
			intermediate_car_wheel_constraint *constraint = car_wheel_constraints.get_element(constraint_index);

			parse_success = parse_success && string_parser.get_string(constraint->name, NUMBEROF(constraint->name));
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_a);
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_b);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_a);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_b);
			parse_success = parse_success && parse_real_orientation(&constraint->suspension_orientation);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_suspension_limit);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_suspension_limit);
			parse_success = parse_success && string_parser.get_real(&constraint->friction_limit);
			parse_success = parse_success && string_parser.get_real(&constraint->velocity);
			parse_success = parse_success && string_parser.get_real(&constraint->gain);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_point_to_point_constraints()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 1050, parse_success);

	result = parse_success && string_parser.get_count("point_to_point", &object_count);
	if (result)
	{
		long constraint_index;

		point_to_point_constraints.resize_fill(object_count, NONE);
		for (constraint_index = 0; parse_success && constraint_index < object_count; constraint_index++)
		{
			intermediate_point_to_point_constraint *constraint = point_to_point_constraints.get_element(constraint_index);

			parse_success = parse_success && string_parser.get_string(constraint->name, NUMBEROF(constraint->name));
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_a);
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_b);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_a);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_b);
			parse_success = parse_success && string_parser.get_long(&constraint->constraint_type);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_x);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_x);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_y);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_y);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_z);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_z);
			parse_success = parse_success && string_parser.get_real(&constraint->spring_length);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_prismatic_constraints()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 1088, parse_success);

	result = parse_success && string_parser.get_count("prismatic", &object_count);
	if (result)
	{
		long constraint_index;

		prismatic_constraints.resize_fill(object_count, NONE);
		for (constraint_index = 0; parse_success && constraint_index < object_count; constraint_index++)
		{
			intermediate_prismatic_constraint *constraint = prismatic_constraints.get_element(constraint_index);

			parse_success = parse_success && string_parser.get_string(constraint->name, NUMBEROF(constraint->name));
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_a);
			parse_success = parse_success && string_parser.get_long(&constraint->node_index_b);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_a);
			parse_success = parse_success && parse_real_orientation(&constraint->orientation_b);
			parse_success = parse_success && string_parser.get_long(&constraint->is_limited);
			parse_success = parse_success && string_parser.get_real(&constraint->friction_limit);
			parse_success = parse_success && string_parser.get_real(&constraint->minimum_limit);
			parse_success = parse_success && string_parser.get_real(&constraint->maximum_limit);
		}
	}

	return parse_success;
}

bool intermediate_geometry::parse_bounding_spheres()
{
	long object_count;
	bool result;

	match_assert(THIS_FILE, 1122, parse_success);

	result = parse_success && string_parser.get_count("bounding_spheres", &object_count);
	if (result)
	{
		long bounding_sphere_index;

		for (bounding_sphere_index = 0; parse_success && bounding_sphere_index < object_count; bounding_sphere_index++)
		{
			parse_success = parse_success && parse_real_point3d(&bounding_sphere.center);
			parse_success = parse_success && string_parser.get_real(&bounding_sphere.radius);

			bounding_sphere.radius *= JMS_WORLD_UNITS_PER_CENTIMETER;
			if (parse_success)
			{
				bounding_sphere.type = _intermediate_bounding_sphere_type_imported;
			}
		}
	}

	return parse_success;
}

bool intermediate_geometry::build_bounding_sphere()
{
	bounding_sphere.type = _intermediate_bounding_sphere_type_none;
	if (version > _last_jms_version_without_bounding_spheres)
	{
		parse_bounding_spheres();
	}

	if (bounding_sphere.type == _intermediate_bounding_sphere_type_none && vertices.count)
	{
		real_point3d box_min;
		real_point3d box_max;

		intermediate_vertex const &first_vertex = vertices.element(0);

		box_max = first_vertex.position;
		box_min = box_max;

		for (long vertex_index = 1; vertex_index < vertices.count; vertex_index++)
		{
			real_point3d const *position = &vertices.element(vertex_index).position;

			box_max.x = MAX(box_max.x, position->x);
			box_max.y = MAX(box_max.y, position->y);
			box_max.z = MAX(box_max.z, position->z);
			box_min.x = MIN(box_min.x, position->x);
			box_min.y = MIN(box_min.y, position->y);
			box_min.z = MIN(box_min.z, position->z);
		}

		bounding_sphere.type = _intermediate_bounding_sphere_type_computed;
		bounding_sphere.center.x = (box_min.x + box_max.x) * 0.5f;
		bounding_sphere.center.y = (box_min.y + box_max.y) * 0.5f;
		bounding_sphere.center.z = (box_min.z + box_max.z) * 0.5f;
		bounding_sphere.radius = distance3d(&bounding_sphere.center, &box_max);
	}

	return true;
}
