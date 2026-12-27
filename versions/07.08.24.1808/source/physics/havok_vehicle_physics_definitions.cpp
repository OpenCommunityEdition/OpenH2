/* ---------- headers */

#include "physics/havok_tag_shapes.h"
#include "physics/physics_model_shapes.h"

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "physics/havok_utilities.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_vehicle_physics_definitions.cpp"

enum
{
	k_maximum_multisphere_shapes_per_phantom_shape = 4
};

enum
{
	_vehicle_phantom_shape_has_aabb_phantom_bit = 0,
	_vehicle_phantom_shape_has_suspension_bit,
	k_vehicle_phantom_shape_flag_count
};

static real const k_phantom_expansion = 0.05f; /* the name is a guess */

/* ---------- types */

struct s_vehicle_phantom_shape_definition
{
	c_list_shape list_shape;
	long multisphere_count;
	unsigned long flags;
	long pad[2];
	real_rectangle3d aabb_phantom_rectange;
	c_multi_sphere_shape multisphere_shapes[k_maximum_multisphere_shapes_per_phantom_shape];
};

#ifdef TAG_BUILD
/* ---------- tag definitions */

class c_material_string_editor;
extern c_material_string_editor g_material_string_editor;
extern s_block_index_custom_search_definition shape_search;
extern enum_definition global_model_state_enum;

TAG_ENUM(vehicle_phantom_shape_type_enum, k_physics_shape_type_count)
{
	"sphere",
	"pill",
	"box",
	"triangle",
	"polyhedron",
	"multi sphere",
	"unused 0",
	"unused 1",
	"unused 2",
	"unused 3",
	"unused 4",
	"unused 5",
	"unused 6",
	"unused 7",
	"list",
	"mopp"
};

TAG_FLAGS(vehicle_phantom_shape_flags, k_vehicle_phantom_shape_flag_count)
{
	"has aabb phantom",
	NULL
};

TAG_BLOCK_ALIGNED(vehicle_phantom_shape_block, 1, sizeof(s_vehicle_phantom_shape_definition), 4, NULL, NULL, NULL)
{
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_long_integer, "child shapes size*" },
	{ _field_long_integer, "child shapes capacity*" },
	{ _field_array_start, "child shapes storage*", (void *)4 },
	{ _field_enum, "shape type*", &vehicle_phantom_shape_type_enum },
	{ _field_short_block_index_custom_search, "shape*", &shape_search },
	{ _field_long_integer, "collision filter*" },
	FIELD_ARRAY_END,
	{ _field_long_integer, "multisphere count*" },
	{ _field_long_flags, "flags", &vehicle_phantom_shape_flags },
	FIELD_PAD(8),
	{ _field_real, "x0" },
	{ _field_real, "x1" },
	{ _field_real, "y0" },
	{ _field_real, "y1" },
	{ _field_real, "z0" },
	{ _field_real, "z1" },
	{ _field_array_start, "multispheres*", (void *)4 },
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	{ _field_long_integer, "num spheres*" },
	{ _field_array_start, "four vectors storage*", (void *)8 },
	{ _field_real_vector3d, "sphere*" },
	FIELD_SKIP(4),
	FIELD_ARRAY_END,
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_FLAGS(anti_gravity_point_definition_flags, k_anti_gravity_point_definition_flags_count)
{
	"gets damage from region"
};

TAG_BLOCK(anti_gravity_point_definition_block, k_maximum_anti_gravity_points_per_vehicle_physics_definition, sizeof(struct s_anti_gravity_point_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "marker name^" },
	{ _field_long_flags, "flags", &anti_gravity_point_definition_flags },
	{ _field_real, "antigrav strength" },
	{ _field_real, "antigrav offset" },
	{ _field_real, "antigrav height" },
	{ _field_real, "antigrav damp factor" },
	{ _field_real, "antigrav normal k1" },
	{ _field_real, "antigrav normal k0" },
	{ _field_real, "radius" },
	FIELD_PAD(12),
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "damage source region name" },
	{ _field_real, "default state error" },
	{ _field_real, "minor damage error" },
	{ _field_real, "medium damage error" },
	{ _field_real, "major damage error" },
	{ _field_real, "destroyed state error" },
	FIELD_TERMINATOR
};

TAG_ENUM(friction_point_definition_friction_type_enum, k_friction_point_definition_friction_types_count)
{
	"point",
	"forward"
};

TAG_FLAGS(friction_point_definition_flags, k_friction_point_definition_flags_count)
{
	"gets damage from region",
	"powered",
	"front turning",
	"rear turning",
	"attached to e-brake",
	"can be destroyed"
};

TAG_BLOCK(friction_point_definition_block, k_maximum_friction_points_per_vehicle_physics_definition, sizeof(struct s_friction_point_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "marker name^" },
	{ _field_long_flags, "flags", &friction_point_definition_flags },
	{ _field_real, "fraction of total mass#(0.0-1.0) fraction of total vehicle mass" },
	{ _field_real, "radius" },
	{ _field_real, "damaged radius#radius when the tire is blown off." },
	{ _field_enum, "friction type", &friction_point_definition_friction_type_enum },
	FIELD_PAD(2),
	{ _field_real, "moving friction velocity diff" },
	{ _field_real, "e-brake moving friction" },
	{ _field_real, "e-brake friction" },
	{ _field_real, "e-brake moving friction vel diff" },
	FIELD_PAD(20),
	{ _field_string_id, "collision global material name", &g_material_string_editor, 'sted' },
	FIELD_PAD(2),
	FIELD_EXPLANATION("friction point destruction data", ""),
	{ _field_enum, "model state destroyed#only need point can destroy flag set", &global_model_state_enum },
	{ _field_string_id, "region name#only need point can destroy flag set" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_FLAGS(havok_vehicle_physics_flags, k_havok_vehicle_physics_definition_flags_count)
{
	"invalid"
};

static tag_field havok_vehicle_physics_fields[] =
{
	{ _field_long_flags, "flags*", &havok_vehicle_physics_flags },
	{ _field_real, "ground friction#this sucks.  for friction based vehicles only" },
	{ _field_real, "ground depth#this sucks.  for friction based vehicles only" },
	{ _field_real, "ground damp factor#this sucks.  for friction based vehicles only" },
	{ _field_real, "ground moving friction#this sucks.  for friction based vehicles only" },
	{ _field_real, "ground maximum slope 0#degrees 0-90" },
	{ _field_real, "ground maximum slope 1#degrees 0-90.  and greater than slope 0" },
	FIELD_PAD(16),
	{ _field_real, "anti_gravity_bank_lift#lift per WU." },
	{ _field_real, "steering_bank_reaction_scale#how quickly we bank when we steer " },
	{ _field_real, "gravity scale#value of 0 defaults to 1.  .5 is half gravity" },
	{ _field_real, "radius*#generated from the radius of the hkConvexShape for this vehicle" },
	{ _field_block, "anti gravity points", &anti_gravity_point_definition_block },
	{ _field_block, "friction points", &friction_point_definition_block },
	{ _field_block, "*shape phantom shape*", &vehicle_phantom_shape_block },
	FIELD_TERMINATOR
};

static tag_field_set havok_vehicle_physics_struct_block_field_sets[] =
{
	TAG_FIELD_SET_FULL(havok_vehicle_physics_fields, 0, NULL, sizeof(s_havok_vehicle_physics_definition), sizeof(s_havok_vehicle_physics_definition), 0, 0)
};

TAG_BLOCK_WITH_FIELD_SETS(havok_vehicle_physics_struct_block, "havok_vehicle_physics_struct", 1, havok_vehicle_physics_struct_block_field_sets, NULL, NULL, NULL, NULL);

tag_struct_definition havok_vehicle_physics_struct = { "havok_vehicle_physics_struct", 'HVPH', "havok vehicle physics", &havok_vehicle_physics_struct_block };
#endif // TAG_BUILD

/* ---------- public code */

#ifdef TAG_BUILD
static void rectangle3d_expand_to_contain_sphere(real_rectangle3d *rectangle, real_point3d const *origin, real radius)
{
	match_assert(THIS_FILE, 467, radius>=0.0f);
	match_assert(THIS_FILE, 468, rectangle!=NULL);
	match_assert(THIS_FILE, 469, origin!=NULL);

	for (long axis_index = 0; axis_index < 3; axis_index++)
	{
		real minimum = origin->n[axis_index] - radius;
		real maximum = origin->n[axis_index] + radius;

		if (minimum < rectangle->m[axis_index][0])
		{
			rectangle->m[axis_index][0] = minimum;
		}
		if (maximum > rectangle->m[axis_index][1])
		{
			rectangle->m[axis_index][1] = maximum;
		}
	}
}

static void havok_vehicle_physics_definition_postprocess_damage_regions(s_havok_vehicle_physics_definition *physics, long model_definition_index)
{
	s_model_definition *model = model_definition_get(model_definition_index);

	for (long point_index = 0; point_index < physics->anti_gravity_points.count; point_index++)
	{
		s_anti_gravity_point_definition *point = TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, point_index, s_anti_gravity_point_definition);

		point->runtime_damage_source_region_index = NONE;
		if (point->damage_source_region_name != NONE && point->damage_source_region_name != _string_id_empty_string)
		{
			short region_index = NONE;

			match_assert(THIS_FILE, 749, model);

			for (long index = 0; index < model->runtime_regions.count; index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, index, s_model_region);

				if (region->name == point->damage_source_region_name)
				{
					region_index = (short)index;
					break;
				}
			}

			if (region_index != NONE)
			{
				point->runtime_damage_source_region_index = region_index;
			}
		}
	}
}

static void havok_vehicle_physics_definition_build_phantom_shape(long vehicle_definition_index)
{
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle_definition_index);
	match_assert(THIS_FILE, 525, vehicle_definition);
	s_havok_vehicle_physics_definition *physics = &vehicle_definition->vehicle.physics;
	s_vehicle_phantom_shape_definition *phantom_shape_defintition;

	tag_block_resize(&physics->phantom_shapes, 1);
	phantom_shape_defintition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition);
	phantom_shape_defintition->multisphere_count = 0;
	phantom_shape_defintition->flags = 0;

	if (vehicle_definition->object.model.index != NONE)
	{
		if (match_assert_return(THIS_FILE, 536, model_definition_get(vehicle_definition->object.model.index))->render_model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
			render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);
			real_matrix4x3 nodes[MAXIMUM_NODES_PER_MODEL];
			real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];
			char region_permutation_indexes[MAXIMUM_REGIONS_PER_MODEL];
			long suspension_count = 0;

			csmemset(region_permutation_indexes, 0, sizeof(region_permutation_indexes));
			match_assert(THIS_FILE, 549, NUMBEROF(node_orientations)>model_definition->runtime_nodes.count);
			model_get_node_orientations(render_model, model_definition->runtime_nodes.count, node_orientations);
			model_node_matrices_from_orientations(render_model, model_definition->runtime_nodes.count, nodes, model_definition->runtime_nodes.count, node_orientations, global_origin3d, global_forward3d, global_up3d);

			if (model_definition->animation_graph.index != NONE && model_definition->runtime_nodes.count > 0)
			{
				c_model_animation_graph const *graph = c_model_animation_graph::get(model_definition->animation_graph.index);
				suspension_animation_iterator iterator;

				while (graph->find_next_vehicle_suspension(&iterator))
				{
					suspension_count++;
				}
			}

			if (suspension_count + physics->anti_gravity_points.count > 0)
			{
				long sphere_count = 0;

				set_real_rectangle3d(&phantom_shape_defintition->aabb_phantom_rectange, k_real_max, k_real_min, k_real_max, k_real_min, k_real_max, k_real_min);

				if (suspension_count > 0)
				{
					c_model_animation_graph const *graph = c_model_animation_graph::get(model_definition->animation_graph.index);
					suspension_animation_iterator iterator;

					while (graph->find_next_vehicle_suspension(&iterator))
					{
						long marker_group_index = render_model_find_marker_group_by_name(model_definition->render_model.index, iterator.marker_name);

						if (marker_group_index != NONE)
						{
							render_model_marker_group *marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

							for (long marker_index = 0; marker_index < marker_group->markers.count; marker_index++)
							{
								render_model_marker *marker = TAG_BLOCK_GET_ELEMENT(&marker_group->markers, marker_index, render_model_marker);
								real_point3d suspension_position = marker->translation;

								match_assert(THIS_FILE, 590, model_definition->runtime_nodes.count>MODEL_ROOT_NODE_INDEX);
								if (marker->node_index == MODEL_ROOT_NODE_INDEX)
								{
									real maximum_offset = MAX(ABS(iterator.destroyed_offset), ABS(iterator.offset));
									real maximum_extension_distance = MAX(ABS(iterator.destroyed_extension_distance), ABS(iterator.extension_distance));

									matrix4x3_transform_point(&nodes[MODEL_ROOT_NODE_INDEX], &suspension_position, &suspension_position);
									rectangle3d_expand_to_contain_sphere(&phantom_shape_defintition->aabb_phantom_rectange, &suspension_position, maximum_offset + maximum_extension_distance + k_phantom_expansion);
									SET_BIT(phantom_shape_defintition->flags, _vehicle_phantom_shape_has_suspension_bit, true);
									sphere_count++;
								}
								else
								{
									error(_error_category_objects, _error_silent, "suspension marker %s on vehicle %s needs to be attached to root node",
										string_id_get_string_const(iterator.marker_name), tag_get_name(vehicle_definition_index));
								}
							}
						}
					}
				}

				for (long point_index = 0; point_index < physics->anti_gravity_points.count; point_index++)
				{
					s_anti_gravity_point_definition *point = TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, point_index, s_anti_gravity_point_definition);
					long marker_group_index = render_model_find_marker_group_by_name(model_definition->render_model.index, point->marker_name);

					if (marker_group_index != NONE)
					{
						render_model_marker_group *marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

						for (long marker_index = 0; marker_index < marker_group->markers.count; marker_index++)
						{
							render_model_marker *marker = TAG_BLOCK_GET_ELEMENT(&marker_group->markers, marker_index, render_model_marker);
							real_point3d anitgrav_position = marker->translation;

							match_assert(THIS_FILE, 626, model_definition->runtime_nodes.count>MODEL_ROOT_NODE_INDEX);
							if (marker->node_index == MODEL_ROOT_NODE_INDEX)
							{
								real height = point->antigrav_height;
								real radius = point->radius;
								real total_radius;

								matrix4x3_transform_point(&nodes[MODEL_ROOT_NODE_INDEX], &anitgrav_position, &anitgrav_position);
								height *= 1.0f + physics->anti_gravity_bank_lift;
								radius *= 1.0f + physics->anti_gravity_bank_lift;
								total_radius = height + radius + k_phantom_expansion;
								rectangle3d_expand_to_contain_sphere(&phantom_shape_defintition->aabb_phantom_rectange, &anitgrav_position, total_radius);
								sphere_count++;
							}
							else
							{
								error(_error_category_objects, _error_silent, "antigrav marker %s on vehicle %s needs to be attached to root node",
									string_id_get_string_const(point->marker_name), tag_get_name(vehicle_definition_index));
							}
						}
					}
				}

				SET_BIT(phantom_shape_defintition->flags, _vehicle_phantom_shape_has_aabb_phantom_bit, sphere_count != 0);
				if (TEST_BIT(phantom_shape_defintition->flags, _vehicle_phantom_shape_has_aabb_phantom_bit))
				{
					match_assert(THIS_FILE, 653, phantom_shape_defintition->aabb_phantom_rectange.x1>=phantom_shape_defintition->aabb_phantom_rectange.x0);
					match_assert(THIS_FILE, 654, phantom_shape_defintition->aabb_phantom_rectange.y1>=phantom_shape_defintition->aabb_phantom_rectange.y0);
					match_assert(THIS_FILE, 655, phantom_shape_defintition->aabb_phantom_rectange.z1>=phantom_shape_defintition->aabb_phantom_rectange.z0);
				}
			}

			if (physics->friction_points.count > 0)
			{
				hkInplaceArray<hkVector4, k_maximum_friction_points_per_vehicle_physics_definition> spheres(static_cast<int>(physics->friction_points.count));

				for (long point_index = 0; point_index < physics->friction_points.count; point_index++)
				{
					s_friction_point_definition *point = TAG_BLOCK_GET_ELEMENT(&physics->friction_points, point_index, s_friction_point_definition);
					object_marker marker;
					long marker_count = render_model_get_markers_by_name(model_definition->render_model.index, point->marker_name, region_permutation_indexes, NONE, NULL, model_definition->runtime_nodes.count, nodes, false, &marker, 1);

					if (marker_count > 0)
					{
						hkVector4_from_real_point3d(&spheres[point_index], &marker.matrix.position);
						spheres[point_index](3) = point->radius;
					}
					else
					{
						hkVector4_from_real_point3d(&spheres[point_index], global_origin3d);
						spheres[point_index](3) = 0.1f;
						error(_error_category_objects, _error_silent, "could not find marker %s for friction on vehicle %s",
							string_id_get_string_const(point->marker_name), tag_get_name(vehicle_definition_index));
					}
				}

				{
					long const k_maximum_spheres_per_shape = hkMultiSphereShape::MAX_SPHERES;
					long remaining_sphere_count = physics->friction_points.count % hkMultiSphereShape::MAX_SPHERES;
					long shape_count = physics->friction_points.count / hkMultiSphereShape::MAX_SPHERES + (remaining_sphere_count != 0);
					c_list_shape *list_shape = &phantom_shape_defintition->list_shape;
					hkListShape::ChildInfo *shapes = list_shape->m_childInfo.getInternalStorage();

					new (list_shape) c_list_shape(true, NULL, shape_count, shapes);
					match_assert(THIS_FILE, 703, list_shape->m_childInfo.usesInternalStorage());

					for (long iteration_index = 0; iteration_index < shape_count; iteration_index++)
					{
						long sphere_count = shape_count == 1 ? physics->friction_points.count :
							iteration_index < shape_count - 1 ? hkMultiSphereShape::MAX_SPHERES : remaining_sphere_count;
						long first_sphere_index = iteration_index * hkMultiSphereShape::MAX_SPHERES;

						match_assert(THIS_FILE, 710, _tmpl_IN_RANGE<long>(iteration_index, 0, static_cast<real>(NUMBEROF(phantom_shape_defintition->multisphere_shapes))-1));
						shapes[iteration_index].m_shape = new (&phantom_shape_defintition->multisphere_shapes[iteration_index]) c_multi_sphere_shape(&spheres[first_sphere_index], sphere_count);
						shapes[iteration_index].m_collisionFilterInfo = 0;
						shapes[iteration_index].m_shape->setUserData(iteration_index + 1);
						match_assert(THIS_FILE, 716, HAVOK_USER_DATA_IS_INDEX(shapes[iteration_index].m_shape->getUserData()));
					}

					phantom_shape_defintition->multisphere_count = shape_count;
				}
			}
		}
	}
	else
	{
		tag_block_resize(&physics->phantom_shapes, 0);
	}
}
#endif // TAG_BUILD

hkShape const *havok_vehicle_physics_get_phantom_shape(s_havok_vehicle_physics_definition const *physics)
{
	hkShape const *shape = NULL;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (phantom_shape_definition->multisphere_count > 0)
		{
			if (phantom_shape_definition->list_shape.getNumChildShapes() > 1)
			{
				shape = &phantom_shape_definition->list_shape;
			}
			else
			{
				match_assert(THIS_FILE, 791, phantom_shape_definition->list_shape.getNumChildShapes()==1);
				shape = &phantom_shape_definition->multisphere_shapes[0];
			}
			match_assert(THIS_FILE, 796, shape!=NULL);
		}
	}

	return shape;
}

bool havok_vehicle_physics_get_phantom_aabb(s_havok_vehicle_physics_definition const *physics, real_rectangle3d *aabb)
{
	bool result = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_aabb_phantom_bit))
		{
			*aabb = phantom_shape_definition->aabb_phantom_rectange;
			result = true;
		}
	}

	return result;
}

bool havok_vehicle_physics_has_suspension(s_havok_vehicle_physics_definition const *physics)
{
	bool has_suspension = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		has_suspension = TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_suspension_bit);
	}

	return has_suspension;
}

void havok_vehicle_physics_definition_fixup(s_havok_vehicle_physics_definition *physics)
{
	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition);

		for (long multisphere_index = 0; multisphere_index < phantom_shape_definition->multisphere_count; multisphere_index++)
		{
			new (&phantom_shape_definition->multisphere_shapes[multisphere_index]) c_multi_sphere_shape(true);
		}

		if (phantom_shape_definition->multisphere_count > 0)
		{
			c_list_shape *list_shape = &phantom_shape_definition->list_shape;
			hkListShape::ChildInfo *shapes = list_shape->m_childInfo.getInternalStorage();

			match_assert(THIS_FILE, 856, list_shape->m_childInfo.usesInternalStorage());

			for (long shape_index = 0; shape_index < phantom_shape_definition->multisphere_count; shape_index++)
			{
				shapes[shape_index].m_shape = &phantom_shape_definition->multisphere_shapes[shape_index];
				shapes[shape_index].m_collisionFilterInfo = 0;
				shapes[shape_index].m_shape->setUserData(shape_index + 1);
				match_assert(THIS_FILE, 863, HAVOK_USER_DATA_IS_INDEX(shapes[shape_index].m_shape->getUserData()));
			}

			new (list_shape) c_list_shape(true, NULL, phantom_shape_definition->multisphere_count, shapes);
		}
	}
}

#ifdef TAG_BUILD
void havok_vehicle_physics_definition_postprocess(long vehicle_definition_index)
{
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle_definition_index);
	match_assert(THIS_FILE, 263, vehicle_definition);
	s_havok_vehicle_physics_definition *physics = &vehicle_definition->vehicle.physics;

	SET_BIT(physics->flags, _havok_vehicle_physics_definition_invalid_bit, true);
	tag_block_resize(&physics->phantom_shapes, 0);

	if (vehicle_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);

		if (model_definition->physics_model.index != NONE &&
			model_definition->render_model.index != NONE &&
			physics_model_definition_get(model_definition->physics_model.index)->rigid_bodies.count > 0)
		{
			bool valid = true;
			s_physics_model_definition *physics_model = physics_model_definition_get(model_definition->physics_model.index);
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, 0, s_physics_model_rigid_body);

			physics->ground_maximum_slope0 = cosine(k_degrees_to_radians * physics->ground_maximum_slope0);
			physics->ground_maximum_slope1 = cosine(k_degrees_to_radians * physics->ground_maximum_slope1);
			physics->ground_maximum_slope1 = MIN(physics->ground_maximum_slope1, physics->ground_maximum_slope0);
			if (physics->ground_maximum_slope1 > physics->ground_maximum_slope0 - 0.001f)
			{
				physics->ground_maximum_slope1 = physics->ground_maximum_slope0 - 0.001f;
			}
			physics->radius = calculate_havok_shape_bounding_sphere_radius(rigid_body->shape);

			if (physics->gravity_scale <= 0.0f)
			{
				physics->gravity_scale = 1.0f;
			}
			else if (physics->gravity_scale <= 0.001f)
			{
				physics->gravity_scale = 0.0f;
			}

			for (long point_index = 0; point_index < physics->anti_gravity_points.count; point_index++)
			{
				s_anti_gravity_point_definition *point = TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, point_index, s_anti_gravity_point_definition);

				long marker_group_index = render_model_find_marker_group_by_name(model_definition->render_model.index, point->marker_name);

				if (marker_group_index == NONE)
				{
					char buffer[1024];

					error(_error_category_objects, _error_delayed, csnzprintf(buffer, sizeof(buffer), "ERROR (vehicle_physics): marker %s not found for vehicle (%s.vehicle) anti gravity point",
						string_id_get_string_const(point->marker_name), tag_get_name(vehicle_definition_index)));
					valid = false;
				}
			}

			for (long point_index = 0; point_index < physics->friction_points.count; point_index++)
			{
				s_friction_point_definition *point = TAG_BLOCK_GET_ELEMENT(&physics->friction_points, point_index, s_friction_point_definition);

				long marker_group_index = render_model_find_marker_group_by_name(model_definition->render_model.index, point->marker_name);

				if (marker_group_index == NONE)
				{
					char buffer[1024];

					error(_error_category_objects, _error_delayed, csnzprintf(buffer, sizeof(buffer), "ERROR (vehicle_physics): marker %s not found for vehicle (%s.vehicle) friction point",
						string_id_get_string_const(point->marker_name), tag_get_name(vehicle_definition_index)));
					valid = false;
				}

				point->collision_global_material_type = c_global_material_type(point->collision_global_material_name);
				if (!point->collision_global_material_type.valid())
				{
					point->collision_global_material_type = k_global_material_type_default;
					error(_error_category_objects, _error_silent, "### the vehicle '%s' has no valid collision global material name set for friction point index %d.  Using default material",
						tag_get_name(vehicle_definition_index), point_index);
				}

				point->destroyed_runtime_region_index = NONE;
				for (long region_index = 0; region_index < model_definition->runtime_regions.count; region_index++)
				{
					s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model_definition->runtime_regions, region_index, s_model_region);

					if (region->name == point->destroyed_region_name)
					{
						point->destroyed_runtime_region_index = region_index;
						break;
					}
				}
			}

			havok_vehicle_physics_definition_postprocess_damage_regions(physics, vehicle_definition->object.model.index);

			if (physics->friction_points.count > 0.0f)
			{
				if (vehicle_definition->vehicle.engine_max_angular_velocity <= 0.0001f)
				{
					char buffer[1024];

					error(_error_category_objects, _error_delayed, csnzprintf(buffer, sizeof(buffer), "ERROR (vehicle_physics): engine max angular velocity < %f (%s.vehicle)",
						0.0001f, tag_get_name(vehicle_definition_index)));
					valid = false;
				}

				if (vehicle_definition->vehicle.engine_moment <= 0.0001f)
				{
					char buffer[1024];

					error(_error_category_objects, _error_delayed, csnzprintf(buffer, sizeof(buffer), "ERROR (vehicle_physics): engine moment is < %f (%s.vehicle)",
						0.0001f, tag_get_name(vehicle_definition_index)));
					valid = false;
				}

				if (vehicle_definition->vehicle.gears.count < 2)
				{
					char buffer[1024];

					error(_error_category_objects, _error_delayed, csnzprintf(buffer, sizeof(buffer), "ERROR (vehicle_physics): must supply at least two gear definitions: reverse and 1st (%s.vehicle)",
						tag_get_name(vehicle_definition_index)));
					valid = false;
				}

				for (long gear_index = 0; gear_index < vehicle_definition->vehicle.gears.count; gear_index++)
				{
					s_vehicle_gear *gear = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 406, vehicle_definition)->vehicle.gears, gear_index, s_vehicle_gear);

					if (ABS(gear->gear_ratio) <= 0.0001f)
					{
						char buffer[1024];

						error(_error_category_objects, _error_delayed, csnzprintf(buffer, sizeof(buffer), "ERROR (vehicle_physics): must supply valid gear ratio with an absolute value greater than %f in gear %d (%s.vehicle)",
							0.0001f, gear_index, tag_get_name(vehicle_definition_index)));
						valid = false;
					}

					for (long curve_index = 0; curve_index < 2; curve_index++)
					{
						s_toruqe_curve *curve = curve_index == 0 ? &gear->loaded : &gear->cruising;

						if (curve->peak_torque_scale > 0.0001f && curve->peak_torque_scale < 1.0f - 0.0001f && curve->past_peak_torque_exponent > 0.0001f)
						{
						}
						else
						{
							char buffer[1024];

							error(_error_category_objects, _error_delayed, csnzprintf(buffer, sizeof(buffer), "ERROR (vehicle_physics): invalid torque curve %s in gear %d. peak torque scale must be in range [%f, %f] and past peak torque exponent be greater than %f (%s.vehicle)",
								curve_index == 0 ? "loaded" : "cruising", gear_index, 0.0001f, 1.0f - 0.0001f, 0.0001f, tag_get_name(vehicle_definition_index)));
							valid = false;
						}
					}
				}
			}

			if (valid)
			{
				havok_vehicle_physics_definition_build_phantom_shape(vehicle_definition_index);
			}
			SET_BIT(physics->flags, _havok_vehicle_physics_definition_invalid_bit, !valid);
		}
	}
}
#endif // TAG_BUILD

inline c_list_shape::c_list_shape(bool finish, void *user_data, long shape_count, ChildInfo *child_info) :
	hkListShape(finish, user_data, shape_count, child_info)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}
