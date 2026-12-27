/* ---------- headers */

#include "cseries/cseries.h"

/* No frame pointers from here on: in blam.exe align_address, an inline function of cseries.h, has one, and nothing else in the object. */
#pragma optimize("y", on)

#include "cache/cache_files.h"
#include "errors/error_report.h"
#include "game/materials.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "physics/havok_sdk_inertia.h"
#include "physics/havok_sdk_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\physics_model_definitions.cpp"

#ifdef TAG_BUILD
static s_global_material_index const k_default_global_material_index = { 0 };
#endif

/* ---------- types */

/* What a pointer to a shape is in a tag before it is fixed up. */
struct s_shape_reference
{
	s_shape_reference(short shape_type, short shape_index);
	s_shape_reference(hkShape const *shape);

	void assert_valid();

	union
	{
		struct
		{
			short shape_type;
			short shape_index;
		};
		hkShape const *shape;
	};
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool physics_model_postprocess(long tag_index, bool for_editing);
static void physics_model_compute_physics_properties(long physics_model_definition_index);
static void physics_model_compute_mass_distribution(s_physics_model_definition *physics_model, hkShape const *shape, hkReal &mass, hkVector4 &center_of_mass, hkMatrix3 &inertia_tensor);
static long tag_block_get_shape_index_hack(tag_block const *block, hkShape const *shape);
static char *rigid_body_format(long tag_index, tag_block *block, long element_index, char *string);
static char *material_format(long tag_index, tag_block *block, long element_index, char *string);
static tag_block *permutation_resolve_block_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
static bool permutation_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition);
static tag_block *shape_resolve_block_reference(long tag_index, tag_field const *shape_index_field, void const *block_index_reference, void const *parent_element_address);
static bool shape_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition);
#endif

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition rigid_bodies_block;
extern s_block_index_custom_search_definition shape_search;
extern s_block_index_custom_search_definition permutation_search;
#endif

#ifdef TAG_BUILD

/* ---------- tag definitions */

TAG_ENUM(physics_shape_type_enum, k_physics_shape_type_count)
{
	"sphere",
	"pill",
	"box",
	"triangle",
	"polyhedron",
	"list",
	"mopp"
};

s_block_index_custom_search_definition shape_search = { shape_resolve_block_reference, shape_block_definition_can_match_field };

TAG_FLAGS(primitive_flags, 1)
{
	"unused"
};

TAG_FLAGS(physics_model_flags, 1)
{
	"unused"
};

TAG_BLOCK(nodes_block, MAXIMUM_NODES_PER_MODEL, sizeof(s_physics_model_node), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	FIELD_PAD(2),
	{ _field_short_block_index, "parent*", &nodes_block },
	{ _field_short_block_index, "sibling*", &nodes_block },
	{ _field_short_block_index, "child*", &nodes_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(rigid_body_indices_block, k_maximum_rigid_bodies_per_physics_model, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_block_index, "rigid body^*", &rigid_bodies_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(permutations_block, MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(s_physics_model_permutation), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_block, "rigid bodies", &rigid_body_indices_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(regions_block, MAXIMUM_REGIONS_PER_MODEL, sizeof(s_physics_model_region), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_block, "permutations", &permutations_block },
	FIELD_TERMINATOR
};

s_block_index_custom_search_definition permutation_search = { permutation_resolve_block_reference, permutation_block_definition_can_match_field };

TAG_FLAGS(rigid_body_flags, 1)
{
	"unused"
};

TAG_ENUM(rigid_body_motion_type_enum, 6)
{
	"sphere",
	"stabilized sphere",
	"box",
	"stabilized box",
	"keyframed",
	"fixed"
};

TAG_BLOCK_ALIGNED(rigid_bodies_block, k_maximum_rigid_bodies_per_physics_model, sizeof(s_physics_model_rigid_body), 4, NULL, rigid_body_format, NULL)
{
	{ _field_short_block_index, "node*", &nodes_block },
	{ _field_short_block_index, "region*", &regions_block },
	{ _field_short_block_index_custom_search, "permutation*", &permutation_search },
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &rigid_body_flags },
	{ _field_enum, "motion type", &rigid_body_motion_type_enum },
	FIELD_PAD(4),
	{ _field_real_fraction, "linear damping" },
	{ _field_real_fraction, "angular damping" },
	{ _field_enum, "shape type*", &physics_shape_type_enum },
	{ _field_short_block_index_custom_search, "shape*", &shape_search },
	{ _field_real, "mass:kg*" },
	{ _field_real_vector3d, "center of mass*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "intertia tensor x*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "intertia tensor y*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "intertia tensor z*" },
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(materials_block, k_maximum_materials_per_physics_model, sizeof(s_physics_model_material), NULL, material_format, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_string_id, "type" },
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(spheres_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_sphere), 4, NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_short_block_index, "material*", &materials_block },
	{ _field_word_flags, "flags", &primitive_flags },
	{ _field_real, "relative mass scale" },
	{ _field_real_fraction, "friction" },
	{ _field_real_fraction, "restitution" },
	{ _field_real, "volume *" },
	{ _field_real, "mass*" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	{ _field_real, "radius*" },
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_real_vector3d, "rotation i*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "rotation j*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "rotation k*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "translation*" },
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(pills_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_pill), 4, NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_short_block_index, "material*", &materials_block },
	{ _field_word_flags, "flags", &primitive_flags },
	{ _field_real, "relative mass scale" },
	{ _field_real_fraction, "friction" },
	{ _field_real_fraction, "restitution" },
	{ _field_real, "volume *" },
	{ _field_real, "mass*" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	{ _field_real, "radius*" },
	{ _field_real_vector3d, "bottom*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "top*" },
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(boxes_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_box), 4, NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_short_block_index, "material*", &materials_block },
	{ _field_word_flags, "flags", &primitive_flags },
	{ _field_real, "relative mass scale" },
	{ _field_real_fraction, "friction" },
	{ _field_real_fraction, "restitution" },
	{ _field_real, "volume *" },
	{ _field_real, "mass*" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	{ _field_real, "radius*" },
	{ _field_real_vector3d, "half extents*" },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_real_vector3d, "rotation i*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "rotation j*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "rotation k*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "translation*" },
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(triangles_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_triangle), 4, NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_short_block_index, "material*", &materials_block },
	{ _field_word_flags, "flags", &primitive_flags },
	{ _field_real, "relative mass scale" },
	{ _field_real_fraction, "friction" },
	{ _field_real_fraction, "restitution" },
	{ _field_real, "volume *" },
	{ _field_real, "mass*" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	{ _field_real, "radius*" },
	{ _field_real_vector3d, "point a*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "point b*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "point c*" },
	FIELD_SKIP(4),
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(polyhedra_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_polyhedron), 4, NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_short_block_index, "material*", &materials_block },
	{ _field_word_flags, "flags", &primitive_flags },
	{ _field_real, "relative mass scale" },
	{ _field_real_fraction, "friction" },
	{ _field_real_fraction, "restitution" },
	{ _field_real, "volume *" },
	{ _field_real, "mass*" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	{ _field_real, "radius*" },
	{ _field_real_vector3d, "aabb half extents*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "aabb center*" },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_long_integer, "four vectors size*" },
	{ _field_long_integer, "four vectors capacity*" },
	FIELD_PAD(4),
	{ _field_array_start, "four vectors storage*", (void *)3 },
	{ _field_real_vector3d, "four vectors x*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "four vectors y*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "four vectors z*" },
	FIELD_SKIP(4),
	FIELD_ARRAY_END,
	FIELD_SKIP(4),
	{ _field_long_integer, "plane equations size*" },
	{ _field_long_integer, "plane equations capacity*" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(polyhedron_four_vectors_block, k_maximum_four_vectors_per_physics_model, sizeof(hkConvexVerticesShape::FourVectors), 4, NULL, NULL, NULL)
{
	FIELD_SKIP(48),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(polyhedron_plane_equations_block, k_maximum_plane_equations_per_physics_model, sizeof(hkVector4), 4, NULL, NULL, NULL)
{
	FIELD_SKIP(16),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(mass_distributions_block, k_maximum_inertia_tensors_per_physics_model, sizeof(s_physics_model_mass_distribution), 4, NULL, NULL, NULL)
{
	{ _field_real_vector3d, "center of mass*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "inertia tensor i*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "inertia tensor j*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "inertia tensor k*" },
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(lists_block, k_maximum_rigid_bodies_per_physics_model, sizeof(hkListShape), NULL, NULL, NULL)
{
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_long_integer, "child shapes size*" },
	{ _field_long_integer, "child shapes capacity*" },
	{ _field_array_start, "child shapes storage*", (void *)4 },
	{ _field_enum, "shape type*", &physics_shape_type_enum },
	{ _field_short_block_index_custom_search, "shape*", &shape_search },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_BLOCK(list_shapes_block, k_maximum_list_shapes_per_physics_model, sizeof(hkShape *), NULL, NULL, NULL)
{
	{ _field_enum, "shape type*", &physics_shape_type_enum },
	{ _field_short_block_index_custom_search, "shape*", &shape_search },
	FIELD_TERMINATOR
};

TAG_BLOCK(mopps_block, k_maximum_rigid_bodies_per_physics_model, sizeof(hkMoppBvTreeShape), NULL, NULL, NULL)
{
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_PAD(2),
	{ _field_short_block_index, "list*", &lists_block },
	{ _field_real, "average leaf node size" },
	{ _field_long_integer, "code offset" },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(mopp_codes_data, 0, 4, k_maximum_mopp_codes_size, mopp_code_data_byte_swap_data, NULL);

TAG_BLOCK(hinge_constraints_block, k_maximum_constraints_per_physics_model, sizeof(long), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(ragdoll_constraints_block, k_maximum_constraints_per_physics_model, sizeof(long), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_GROUP(physics_model, PHYSICS_MODEL_DEFINITION_TAG, 1, sizeof(s_physics_model_definition), 0, NONE, physics_model_postprocess)
{
	{ _field_long_flags, "flags", &physics_model_flags },
	{ _field_real, "mass" },
	FIELD_PAD(56),
	{ _field_block, "rigid bodies*", &rigid_bodies_block },
	{ _field_block, "materials*", &materials_block },
	{ _field_block, "spheres*", &spheres_block },
	{ _field_block, "pills*", &pills_block },
	{ _field_block, "boxes*", &boxes_block },
	{ _field_block, "triangles*", &triangles_block },
	{ _field_block, "polyhedra*", &polyhedra_block },
	FIELD_EXPLANATION("ALL THESE WORLDS ARE YOURS, EXCEPT EUROPA...", "Attempt no landings there.  And you can't edit anything below this point, so why even look at it?"),
	{ _field_block, "polyhedron four vectors*", &polyhedron_four_vectors_block },
	{ _field_block, "polyhedron plane equations*", &polyhedron_plane_equations_block },
	{ _field_block, "mass distributions*", &mass_distributions_block },
	{ _field_block, "lists*", &lists_block },
	{ _field_block, "list shapes*", &list_shapes_block },
	{ _field_block, "mopps*", &mopps_block },
	{ _field_data, "mopp codes*", &mopp_codes_data },
	{ _field_block, "hinge constraints*", &hinge_constraints_block },
	{ _field_block, "ragdoll constraints*", &ragdoll_constraints_block },
	{ _field_block, "regions*", &regions_block },
	{ _field_block, "nodes*", &nodes_block },
	{ _field_block, "import info*", &global_tag_import_info_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

static bool physics_model_postprocess(long tag_index, bool for_editing)
{
	if (!for_editing)
	{
		s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);

		physics_model_fixup(tag_index, false);
		physics_model_compute_physics_properties(tag_index);
		tag_block_resize(&physics_model->mass_distributions, 0);
		tag_block_resize(&physics_model->import_info, 0);
	}

	return true;
}

static void physics_model_compute_physics_properties(long physics_model_definition_index)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);
	s_material_physics_properties const *material_physics_properties[32];
	real total_mass = 0.0f;

	for (long material_index = 0; material_index < physics_model->materials.count; material_index++)
	{
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, material_index, s_physics_model_material);
		s_global_material_definition *global_material = NULL;

		if (material->global_name != _string_id_empty_string)
		{
			global_material = global_name_get_material(material->global_name);
		}
		if (!global_material)
		{
			global_material = global_name_get_material(material->name);
		}
		if (!global_material)
		{
			global_material = global_get_material(k_default_global_material_index);
			error(_error_silent, "### WARNING physics model '%s' couldn't resolve material '%s' ('%s'), using default material", tag_get_name(physics_model_definition_index), string_id_get_string_const(material->name), string_id_get_string_const(material->global_name));
			match_assert(THIS_FILE, 428, global_material);
		}

		material_physics_properties[material_index] = &global_material->physics_properties;
	}

	for (long shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
	{
		tag_block *primitives = physics_model_get_primitives(physics_model, (short)shape_type);

		for (long primitive_index = 0; primitive_index < primitives->count; primitive_index++)
		{
			s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);
			s_material_physics_properties const *properties = material_physics_properties[primitive->material_index];

			match_assert(THIS_FILE, 448, primitive->material_index>=0 && primitive->material_index<physics_model->materials.count);
			match_assert(THIS_FILE, 449, properties->density>0.0f);

			if (primitive->relative_mass_scale <= 0.0f)
			{
				primitive->relative_mass_scale = 1.0f;
			}
			if (primitive->friction <= 0.0f)
			{
				primitive->friction = properties->friction;
			}
			if (primitive->restitution <= 0.0f)
			{
				primitive->restitution = properties->restitution;
			}

			match_assert(THIS_FILE, 466, primitive->relative_mass_scale>0.0f);
			match_assert(THIS_FILE, 467, primitive->friction>0.0f);
			match_assert(THIS_FILE, 468, primitive->restitution>0.0f);
			match_assert(THIS_FILE, 469, primitive->volume>0.0f);

			primitive->mass = properties->density * primitive->volume * primitive->relative_mass_scale;
			match_assert(THIS_FILE, 472, primitive->mass>0.0f);

			total_mass += primitive->mass;
		}
	}

	if (physics_model->mass <= 0.0f)
	{
		physics_model->mass = total_mass;
	}

	if (total_mass > 0.0f)
	{
		real mass_scale = physics_model->mass / total_mass;

		for (long shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
		{
			tag_block *primitives = physics_model_get_primitives(physics_model, (short)shape_type);

			for (long primitive_index = 0; primitive_index < primitives->count; primitive_index++)
			{
				s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);

				primitive->mass = mass_scale * primitive->mass;
			}
		}
	}

	for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

		physics_model_compute_mass_distribution(physics_model, rigid_body->shape, rigid_body->mass, rigid_body->center_of_mass, rigid_body->inertia_tensor);
	}
}

static void physics_model_compute_mass_distribution(s_physics_model_definition *physics_model, hkShape const *shape, hkReal &mass, hkVector4 &center_of_mass, hkMatrix3 &inertia_tensor)
{
	switch (shape->getPrimaryType())
	{
	case HK_SHAPE_SPHERE:
	case HK_SHAPE_LINE_SEGMENT:
	case HK_SHAPE_BOX:
	case HK_SHAPE_TRIANGLE:
	case HK_SHAPE_CONVEX_VERTICES:
		{
			s_physics_model_primitive const *primitive = hkShape_get_primitive(shape);
			s_physics_model_mass_distribution const *mass_distribution = TAG_BLOCK_GET_ELEMENT(&physics_model->mass_distributions, primitive->mass_distribution_index, s_physics_model_mass_distribution);

			mass = primitive->mass;
			center_of_mass = mass_distribution->center_of_mass;
			inertia_tensor.getColumn(0).setMul4(mass, mass_distribution->inertia_tensor.getColumn(0));
			inertia_tensor.getColumn(1).setMul4(mass, mass_distribution->inertia_tensor.getColumn(1));
			inertia_tensor.getColumn(2).setMul4(mass, mass_distribution->inertia_tensor.getColumn(2));
		}
		break;
	case HK_SHAPE_LIST:
		{
			hkListShape const *list_shape = static_cast<hkListShape const *>(shape);

			mass = 0.0f;
			center_of_mass.setZero4();
			inertia_tensor.setZero();

			for (long child_shape_index = 0; child_shape_index < list_shape->getNumChildShapes(); child_shape_index++)
			{
				hkReal child_mass;
				hkVector4 child_center_of_mass;
				hkMatrix3 child_inertia_tensor;

				physics_model_compute_mass_distribution(physics_model, list_shape->getChildShape(child_shape_index), child_mass, child_center_of_mass, child_inertia_tensor);

				hkReal new_mass = child_mass + mass;

				if (child_mass > 0.0f)
				{
					hkReal inverse_mass = 1.0f / new_mass;
					hkVector4 new_center_of_mass;
					hkVector4 shift;
					hkVector4 child_shift;

					new_center_of_mass.setMul4(inverse_mass * mass, center_of_mass);
					new_center_of_mass.addMul4(inverse_mass * child_mass, child_center_of_mass);

					shift.setSub4(new_center_of_mass, center_of_mass);
					hkInertiaTensorComputer::shiftInertiaFromCom(shift, mass, inertia_tensor);
					child_shift.setSub4(new_center_of_mass, child_center_of_mass);
					hkInertiaTensorComputer::shiftInertiaFromCom(child_shift, child_mass, child_inertia_tensor);

					mass = new_mass;
					center_of_mass = new_center_of_mass;
					inertia_tensor.add(child_inertia_tensor);
				}
			}
		}
		break;
	case HK_SHAPE_BV_TREE:
		physics_model_compute_mass_distribution(physics_model, static_cast<hkBvTreeShape const *>(shape)->getShapeCollection(), mass, center_of_mass, inertia_tensor);
		break;
	case HK_SHAPE_TRANSFORM:
		physics_model_compute_mass_distribution(physics_model, static_cast<hkTransformShape const *>(shape)->getChildShape(), mass, center_of_mass, inertia_tensor);
		break;
	}
}

tag_block *physics_model_get_primitives(s_physics_model_definition *physics_model, short shape_type)
{
	tag_block *primitives = NULL;

	match_assert(THIS_FILE, 640, shape_type>=0 && shape_type<k_physics_primitive_shape_type_count);

	switch (shape_type)
	{
	case _physics_shape_type_sphere:
		primitives = &physics_model->spheres;
		break;
	case _physics_shape_type_pill:
		primitives = &physics_model->pills;
		break;
	case _physics_shape_type_box:
		primitives = &physics_model->boxes;
		break;
	case _physics_shape_type_triangle:
		primitives = &physics_model->triangles;
		break;
	case _physics_shape_type_polyhedron:
		primitives = &physics_model->polyhedra;
		break;
	}

	match_assert(THIS_FILE, 651, primitives);

	return primitives;
}

tag_block const *physics_model_get_primitives(s_physics_model_definition const *physics_model, short shape_type)
{
	return physics_model_get_primitives(const_cast<s_physics_model_definition *>(physics_model), shape_type);
}

/* The primitives of all types begin with the same structure, but their sizes differ. */
s_physics_model_primitive *physics_model_get_primitive(tag_block *primitives, short primitive_index)
{
	return (s_physics_model_primitive *)tag_block_get_element(primitives, primitive_index);
}

s_physics_model_primitive *physics_model_get_primitive_from_type_and_index(s_physics_model_definition *physics_model, short shape_type, short primitive_index)
{
	return physics_model_get_primitive(physics_model_get_primitives(physics_model, shape_type), primitive_index);
}

s_physics_model_primitive const *physics_model_get_primitive(tag_block const *primitives, short primitive_index)
{
	return (s_physics_model_primitive const *)tag_block_get_element(primitives, primitive_index);
}

s_physics_model_primitive const *physics_model_get_primitive_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short primitive_index)
{
	return physics_model_get_primitive(physics_model_get_primitives(physics_model, shape_type), primitive_index);
}

char const *physics_shape_type_string(short primitive_type)
{
	match_assert(THIS_FILE, 674, primitive_type>=0 && primitive_type<k_physics_primitive_shape_type_count);

	return physics_shape_type_enum.strings[primitive_type];
}

#endif // TAG_BUILD

void physics_model_fixup(long physics_model_definition_index, bool vtables_only)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);

	if (!vtables_only)
	{
		for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

			rigid_body->shape = physics_model_fixup_shape_pointer(physics_model, rigid_body->shape);
		}
	}

	for (long sphere_index = 0; sphere_index < physics_model->spheres.count; sphere_index++)
	{
		s_physics_model_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&physics_model->spheres, sphere_index, s_physics_model_sphere);

		if (vtables_only)
		{
			new (&sphere->sphere_shape) hkSphereShape(true);
			new (&sphere->transform_shape) hkTransformShape(true);
		}
		else
		{
			new (&sphere->sphere_shape) hkSphereShape(true, sphere);
			new (&sphere->transform_shape) hkTransformShape(true, NULL, &sphere->sphere_shape);
		}
	}

	for (long pill_index = 0; pill_index < physics_model->pills.count; pill_index++)
	{
		s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&physics_model->pills, pill_index, s_physics_model_pill);

		if (vtables_only)
		{
			new (&pill->pill_shape) hkLineSegmentShape(true);
		}
		else
		{
			new (&pill->pill_shape) hkLineSegmentShape(true, pill);
		}
	}

	for (long box_index = 0; box_index < physics_model->boxes.count; box_index++)
	{
		s_physics_model_box *box = TAG_BLOCK_GET_ELEMENT(&physics_model->boxes, box_index, s_physics_model_box);

		if (vtables_only)
		{
			new (&box->box_shape) hkBoxShape(true);
			new (&box->transform_shape) hkTransformShape(true);
		}
		else
		{
			new (&box->box_shape) hkBoxShape(true, box);
			new (&box->transform_shape) hkTransformShape(true, NULL, &box->box_shape);
		}
	}

	for (long triangle_index = 0; triangle_index < physics_model->triangles.count; triangle_index++)
	{
		s_physics_model_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&physics_model->triangles, triangle_index, s_physics_model_triangle);

		if (vtables_only)
		{
			new (&triangle->triangle_shape) hkTriangleShape(true);
		}
		else
		{
			new (&triangle->triangle_shape) hkTriangleShape(true, triangle);
		}
	}

	{
		long polyhedron_index;
		long vertices_index = 0;
		long planes_index = 0;

		for (polyhedron_index = 0; polyhedron_index < physics_model->polyhedra.count; polyhedron_index++)
		{
			s_physics_model_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedra, polyhedron_index, s_physics_model_polyhedron);
			hkConvexVerticesShape *polyhedron_shape = &polyhedron->polyhedron_shape;

			if (vtables_only)
			{
				new (polyhedron_shape) hkConvexVerticesShape(true);
			}
			else
			{
				bool uses_internal_storage = polyhedron_shape->m_rotatedVertices.usesInternalStorage();
				hkConvexVerticesShape::FourVectors *vertices = uses_internal_storage ? polyhedron_shape->m_rotatedVertices.getInternalStorage() : TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedron_vertices, vertices_index, hkConvexVerticesShape::FourVectors);
				hkVector4 *planes = TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedron_planes, planes_index, hkVector4);

				new (polyhedron_shape) hkConvexVerticesShape(true, polyhedron, vertices, planes);

				vertices_index += uses_internal_storage ? 0 : polyhedron_shape->m_rotatedVertices.getSize();
				planes_index += polyhedron_shape->m_planeEquations.getSize();
			}
		}

		if (!vtables_only)
		{
			match_assert(THIS_FILE, 812, vertices_index==physics_model->polyhedron_vertices.count);
			match_assert(THIS_FILE, 813, planes_index==physics_model->polyhedron_planes.count);
		}
	}

	{
		long list_index;
		long shapes_index = 0;

		for (list_index = 0; list_index < physics_model->lists.count; list_index++)
		{
			hkListShape *list_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, list_index, hkListShape);

			if (vtables_only)
			{
				new (list_shape) hkListShape(true);
			}
			else
			{
				bool uses_internal_storage = list_shape->m_childShapes.usesInternalStorage();
				hkShape **shapes = uses_internal_storage ? list_shape->m_childShapes.getInternalStorage() : TAG_BLOCK_GET_ELEMENT(&physics_model->list_shapes, shapes_index, hkShape *);

				new (list_shape) hkListShape(true, NULL, shapes);

				for (long child_shape_index = 0; child_shape_index < list_shape->getNumChildShapes(); child_shape_index++)
				{
					shapes[child_shape_index] = physics_model_fixup_shape_pointer(physics_model, shapes[child_shape_index]);
				}

				shapes_index += uses_internal_storage ? 0 : list_shape->m_childShapes.getSize();
			}
		}

		if (!vtables_only)
		{
			match_assert(THIS_FILE, 851, shapes_index==physics_model->list_shapes.count);
		}
	}

	{
		long mopp_index;
		long mopp_code_offset = 0;

		for (mopp_index = 0; mopp_index < physics_model->mopps.count; mopp_index++)
		{
			hkMoppBvTreeShape *mopp_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, mopp_index, hkMoppBvTreeShape);

			if (vtables_only)
			{
				new (mopp_shape) hkMoppBvTreeShape(true);
			}
			else
			{
				hkShapeCollection *shape_collection = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, shape_index_from_pointer(mopp_shape->getShapeCollection()), hkListShape);
				hkMoppCode *mopp_code = TAG_DATA_GET_POINTER(&physics_model->mopp_codes, mopp_code_offset * sizeof(hkMoppCode), sizeof(hkMoppCode), hkMoppCode);

				new (mopp_shape) hkMoppBvTreeShape(true, NULL, shape_collection, mopp_code);

				mopp_code_offset += align_address(mopp_code->getSize(), 4);
			}
		}

		if (!vtables_only)
		{
			match_assert(THIS_FILE, 884, mopp_code_offset==physics_model->mopp_codes.size);
		}
	}
}

hkShape *physics_model_fixup_shape_pointer(s_physics_model_definition const *physics_model, hkShape const *shape)
{
	short shape_type = shape_type_from_pointer(shape);
	short shape_index = shape_index_from_pointer(shape);

	return physics_model_get_shape_from_type_and_index(physics_model, shape_type, shape_index);
}

hkShape *physics_model_get_shape_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short shape_index)
{
	hkShape *shape = NULL;

	match_assert(THIS_FILE, 910, shape_type>=0 && shape_type<k_physics_shape_type_count);

	switch (shape_type)
	{
	case _physics_shape_type_sphere:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->spheres, shape_index, s_physics_model_sphere)->transform_shape;
		break;
	case _physics_shape_type_pill:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->pills, shape_index, s_physics_model_pill)->pill_shape;
		break;
	case _physics_shape_type_box:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->boxes, shape_index, s_physics_model_box)->transform_shape;
		break;
	case _physics_shape_type_triangle:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->triangles, shape_index, s_physics_model_triangle)->triangle_shape;
		break;
	case _physics_shape_type_polyhedron:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedra, shape_index, s_physics_model_polyhedron)->polyhedron_shape;
		break;
	case _physics_shape_type_list:
		shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, shape_index, hkListShape);
		break;
	case _physics_shape_type_mopp:
		shape = TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, shape_index, hkMoppBvTreeShape);
		break;
	}

	match_assert(THIS_FILE, 923, shape!=NULL);

	return shape;
}

hkShape const *shape_pointer_from_type_and_index(short shape_type, short shape_index)
{
	return s_shape_reference(shape_type, shape_index).shape;
}

inline s_shape_reference::s_shape_reference(short shape_type, short shape_index)
{
	this->shape_type = shape_type;
	this->shape_index = shape_index;

	assert_valid();
}

inline void s_shape_reference::assert_valid()
{
	match_assert(THIS_FILE, 936, shape_type>=0 && shape_type<k_physics_shape_type_count);
	match_assert(THIS_FILE, 936, shape_index>=0 && shape_index<k_maximum_shapes_per_physics_model);
}

short shape_type_from_pointer(hkShape const *shape)
{
	return s_shape_reference(shape).shape_type;
}

inline s_shape_reference::s_shape_reference(hkShape const *shape)
{
	this->shape = shape;

	assert_valid();
}

short shape_index_from_pointer(hkShape const *shape)
{
	return s_shape_reference(shape).shape_index;
}

#ifdef TAG_BUILD

hkShape *physics_model_breakdown_shape_pointer_hack(s_physics_model_definition const *physics_model, hkShape const *shape)
{
	short shape_type;
	short shape_index;

	physics_model_get_type_and_index_from_shape_hack(physics_model, shape, shape_type, shape_index);

	return const_cast<hkShape *>(shape_pointer_from_type_and_index(shape_type, shape_index));
}

/* The reverse of physics_model_fixup, for a model that is saved again. */
void physics_model_breakdown_hack(long physics_model_definition_index)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);

	for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

		rigid_body->shape = physics_model_breakdown_shape_pointer_hack(physics_model, rigid_body->shape);
	}

	for (long list_index = 0; list_index < physics_model->lists.count; list_index++)
	{
		hkListShape *list_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, list_index, hkListShape);

		for (long child_shape_index = 0; child_shape_index < list_shape->m_childShapes.getSize(); child_shape_index++)
		{
			list_shape->m_childShapes[child_shape_index] = physics_model_breakdown_shape_pointer_hack(physics_model, list_shape->m_childShapes[child_shape_index]);
		}
	}

	for (long mopp_index = 0; mopp_index < physics_model->mopps.count; mopp_index++)
	{
		hkMoppBvTreeShape *mopp_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, mopp_index, hkMoppBvTreeShape);

		mopp_shape->setShapeCollection(static_cast<hkShapeCollection const *>(physics_model_breakdown_shape_pointer_hack(physics_model, mopp_shape->getShapeCollection())));
	}
}

static long tag_block_get_shape_index_hack(tag_block const *block, hkShape const *shape)
{
	unsigned long elements_address = (unsigned long)block->address;
	unsigned long element_address = (unsigned long)shape;

	match_assert(THIS_FILE, 1032, elements_address<=element_address && element_address<elements_address+block->count*block->definition->current_field_set->element_size);

	return (element_address - elements_address) / block->definition->current_field_set->element_size;
}

void physics_model_get_type_and_index_from_shape_hack(s_physics_model_definition const *physics_model, hkShape const *shape, short &shape_type, short &shape_index)
{
	switch (shape->getPrimaryType())
	{
	case HK_SHAPE_SPHERE:
		shape_type = _physics_shape_type_sphere;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->spheres, shape);
		break;
	case HK_SHAPE_LINE_SEGMENT:
		shape_type = _physics_shape_type_pill;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->pills, shape);
		break;
	case HK_SHAPE_BOX:
		shape_type = _physics_shape_type_box;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->boxes, shape);
		break;
	case HK_SHAPE_TRIANGLE:
		shape_type = _physics_shape_type_triangle;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->triangles, shape);
		break;
	case HK_SHAPE_CONVEX_VERTICES:
		shape_type = _physics_shape_type_polyhedron;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->polyhedra, shape);
		break;
	case HK_SHAPE_LIST:
		shape_type = _physics_shape_type_list;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->lists, shape);
		break;
	case HK_SHAPE_BV_TREE:
		shape_type = _physics_shape_type_mopp;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->mopps, shape);
		break;
	case HK_SHAPE_TRANSFORM:
		physics_model_get_type_and_index_from_shape_hack(physics_model, static_cast<hkTransformShape const *>(shape)->getChildShape(), shape_type, shape_index);
		break;
	default:
		match_vassert(THIS_FILE, 1056, false, "physics model references an unknown shape type");
		break;
	}
}

static char *rigid_body_format(long tag_index, tag_block *block, long element_index, char *string)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, element_index, s_physics_model_rigid_body);
	char const *node_name = "NONE";
	char const *region_name = "NONE";
	char const *permutation_name = "NONE";

	if (rigid_body->node_index >= 0 && rigid_body->node_index < physics_model->nodes.count)
	{
		node_name = string_id_get_string_const(TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, rigid_body->node_index, s_physics_model_node)->name);
	}

	if (rigid_body->region_index >= 0 && rigid_body->region_index < physics_model->regions.count)
	{
		s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&physics_model->regions, rigid_body->region_index, s_physics_model_region);

		region_name = string_id_get_string_const(region->name);
		if (rigid_body->permutation_index >= 0 && rigid_body->permutation_index < region->permutations.count)
		{
			permutation_name = string_id_get_string_const(TAG_BLOCK_GET_ELEMENT(&region->permutations, rigid_body->permutation_index, s_physics_model_permutation)->name);
		}
	}

	sprintf(string, "%s (%s %s)", node_name, region_name, permutation_name);

	return string;
}

static tag_block *permutation_resolve_block_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	tag_block *block = NULL;
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);
	s_physics_model_rigid_body const *rigid_body = (s_physics_model_rigid_body const *)parent_element_address;

	if (rigid_body->region_index >= 0 && rigid_body->region_index < physics_model->regions.count)
	{
		block = &TAG_BLOCK_GET_ELEMENT(&physics_model->regions, rigid_body->region_index, s_physics_model_region)->permutations;
	}

	return block;
}

static bool permutation_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition)
{
	return block_definition == &permutations_block;
}

/* The type of the shape is the field before its index. */
static tag_block *shape_resolve_block_reference(long tag_index, tag_field const *shape_index_field, void const *block_index_reference, void const *parent_element_address)
{
	tag_block *block = NULL;
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);

	match_assert(THIS_FILE, 1142, shape_index_field[-1].type==_field_enum);

	switch (((short const *)block_index_reference)[-1])
	{
	case _physics_shape_type_sphere:
		block = &physics_model->spheres;
		break;
	case _physics_shape_type_pill:
		block = &physics_model->pills;
		break;
	case _physics_shape_type_triangle:
		block = &physics_model->triangles;
		break;
	case _physics_shape_type_box:
		block = &physics_model->boxes;
		break;
	case _physics_shape_type_polyhedron:
		block = &physics_model->polyhedra;
		break;
	case _physics_shape_type_list:
		block = &physics_model->lists;
		break;
	case _physics_shape_type_mopp:
		block = &physics_model->mopps;
		break;
	}

	return block;
}

static bool shape_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition)
{
	return block_definition == &spheres_block ||
		block_definition == &pills_block ||
		block_definition == &triangles_block ||
		block_definition == &boxes_block ||
		block_definition == &polyhedra_block ||
		block_definition == &lists_block ||
		block_definition == &mopps_block;
}

static char *material_format(long tag_index, tag_block *block, long element_index, char *string)
{
	s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(block, element_index, s_physics_model_material);

	if (material->global_name != _string_id_empty_string)
	{
		sprintf(string, "%s (%s)", string_id_get_string_const(material->name), string_id_get_string_const(material->global_name));
	}
	else
	{
		sprintf(string, "%s", string_id_get_string_const(material->name));
	}

	return string;
}

#endif // TAG_BUILD
