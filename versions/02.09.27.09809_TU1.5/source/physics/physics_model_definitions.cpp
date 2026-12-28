/* ---------- headers */

#include "cseries/cseries.h"

#include "physics/havok_memory_interface.h"

/* Bungie's copy of the SDK has the reference count public. */
#define protected public
#include "physics/havok_referenced_object.h"
#undef protected

#include "physics/havok_tag_shapes.h"
#include "physics/physics_model_shapes.h"

#include "cache/cache_files.h"
#include "game/materials.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <hkdynamics2/entity/hkRigidBody.h>
#ifdef OPENH2_NATIVE
/* port: validate loaded physics data before fixing up pointers. */
#include "cache/cache_file_tag_blocks.h"
#include "models/render_model_definitions.h"
#include <stdexcept>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\physics_model_definitions.cpp"

#define VALID_PHYSICS_SHAPE_TYPE(shape_type) ((shape_type)==_physics_shape_type_phantom || IN_RANGE(shape_type, _physics_shape_type_sphere, _physics_shape_type_multi_sphere) || IN_RANGE(shape_type, _physics_shape_type_list, _physics_shape_type_mopp))

/* ---------- types */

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

hkShape *physics_model_fixup_shape_pointer(s_physics_model_definition const *physics_model, hkShape const *shape);
hkShape *physics_model_get_shape_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short shape_index);
hkShape const *shape_pointer_from_type_and_index(short shape_type, short shape_index);
short shape_type_from_pointer(hkShape const *shape);
short shape_index_from_pointer(hkShape const *shape);
tag_block *physics_model_constraint_reference_get_tag_block(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference, long *tag_block_element_size);
void physics_model_flag_deterministic_nodes(long physics_model_definition_index, c_static_flags<255> *deterministic_nodes);

/* ---------- public code */

void update_physics_referenced_object_to_minimum_reference_count(hkReferencedObject const *object)
{
	match_assert(THIS_FILE, 1867, object!=NULL);

	object->m_referenceCount = k_minimum_physics_model_shape_reference_count;

	match_assert(THIS_FILE, 1871, halo_managed_memory_address(object));
}

#ifdef OPENH2_NATIVE
/* port: validate every encoded reference before replacing any of them with runtime pointers. */
static bool physics_model_shape_valid(s_physics_model_definition const *model, hkShape const *shape, short maximum_type)
{
	s_shape_reference reference(shape);
	long index = reference.shape_index;
	if (reference.shape_type > maximum_type)
		return false;

	switch (reference.shape_type)
	{
	case _physics_shape_type_sphere: return index < model->spheres.count;
	case _physics_shape_type_multi_sphere: return index < model->multi_spheres.count;
	case _physics_shape_type_pill: return index < model->pills.count;
	case _physics_shape_type_box: return index < model->boxes.count;
	case _physics_shape_type_triangle: return index < model->triangles.count;
	case _physics_shape_type_polyhedron: return index < model->polyhedra.count;
	case _physics_shape_type_list: return index < model->lists.count;
	case _physics_shape_type_mopp: return index < model->mopps.count;
	case _physics_shape_type_phantom: return index < model->phantoms.count;
	default: return false;
	}
}

template<typename primitive_type>
static bool physics_model_primitives_valid(tag_block const &block, long material_count)
{
	if (!cache_file_tag_block_valid<primitive_type>(block))
		return false;
	primitive_type const *primitives = (primitive_type const *)block.address;
	for (long index = 0; index < block.count; index++)
	{
		long material_index = primitives[index].material_index;
		if (material_index < NONE || material_index >= material_count)
			return false;
	}
	return true;
}

static bool physics_model_shapes_valid(s_physics_model_definition *model, bool vtables_only)
{
	long materials = model->materials.count;
	if (!cache_file_tag_block_valid<s_physics_model_material>(model->materials) ||
		!physics_model_primitives_valid<s_physics_model_sphere>(model->spheres, materials) ||
		!physics_model_primitives_valid<s_physics_model_multi_sphere>(model->multi_spheres, materials) ||
		!physics_model_primitives_valid<s_physics_model_pill>(model->pills, materials) ||
		!physics_model_primitives_valid<s_physics_model_box>(model->boxes, materials) ||
		!physics_model_primitives_valid<s_physics_model_triangle>(model->triangles, materials) ||
		!physics_model_primitives_valid<s_physics_model_polyhedron>(model->polyhedra, materials) ||
		!cache_file_tag_block_valid<hkConvexVerticesShape::FourVectors>(model->polyhedron_vertices) ||
		!cache_file_tag_block_valid<hkVector4>(model->polyhedron_planes) ||
		!cache_file_tag_block_valid<c_list_shape>(model->lists) ||
		!cache_file_tag_block_valid<hkListShape::ChildInfo>(model->list_shapes) ||
		!cache_file_tag_block_valid<c_mopp_bv_tree_shape>(model->mopps) ||
		!cache_file_tag_block_valid<s_physics_model_phantom>(model->phantoms))
		return false;
	if (vtables_only)
		return true;

	s_physics_model_rigid_body const *bodies = (s_physics_model_rigid_body const *)model->rigid_bodies.address;
	for (long index = 0; index < model->rigid_bodies.count; index++)
	{
		if (!physics_model_shape_valid(model, bodies[index].shape, _physics_shape_type_mopp))
			return false;
	}

	long vertices = model->polyhedron_vertices.count;
	long planes = model->polyhedron_planes.count;
	for (long index = 0; index < model->polyhedra.count; index++)
	{
		c_convex_vertices_shape &shape = ((s_physics_model_polyhedron *)model->polyhedra.address)[index].polyhedron_shape;
		long groups = shape.m_rotatedVertices.getSize();
		long count = shape.m_planeEquations.getSize();
		if (shape.m_numVertices <= 0 || groups != 1 + (shape.m_numVertices - 1) / 4 ||
			groups > shape.m_rotatedVertices.getCapacity() || count <= 0 || count > planes ||
			count > shape.m_planeEquations.getCapacity())
			return false;
		if (!shape.m_rotatedVertices.usesInternalStorage())
		{
			if (groups > vertices)
				return false;
			vertices -= groups;
		}
		planes -= count;
	}
	if (vertices || planes)
		return false;

	long offset = 0;
	for (long index = 0; index < model->lists.count; index++)
	{
		c_list_shape &list = ((c_list_shape *)model->lists.address)[index];
		long count = list.m_childInfo.getSize();
		if (count <= 0 || count > list.m_childInfo.getCapacity())
			return false;
		hkListShape::ChildInfo const *children;
		if (list.m_childInfo.usesInternalStorage())
			children = list.m_childInfo.getInternalStorage();
		else
		{
			if (count > model->list_shapes.count - offset)
				return false;
			children = (hkListShape::ChildInfo const *)model->list_shapes.address + offset;
			offset += count;
		}
		for (long child = 0; child < count; child++)
		{
			if (!physics_model_shape_valid(model, children[child].m_shape, _physics_shape_type_phantom))
				return false;
		}
	}
	if (offset != model->list_shapes.count)
		return false;

	for (long index = 0; index < model->phantoms.count; index++)
	{
		s_physics_model_phantom const &phantom = ((s_physics_model_phantom const *)model->phantoms.address)[index];
		if (!physics_model_shape_valid(model, phantom.bv_shape.m_boundingVolumeShape, _physics_shape_type_multi_sphere))
			return false;
	}

	tag_block codes = {model->mopp_codes.size, model->mopp_codes.address};
	if (!cache_file_tag_block_valid<byte>(codes))
		return false;
	long remaining = codes.count;
	for (long index = 0; index < model->mopps.count; index++)
	{
		c_mopp_bv_tree_shape const &mopp = ((c_mopp_bv_tree_shape const *)model->mopps.address)[index];
		hkShapeCollection const *collection = mopp.getShapeCollection();
		if (!physics_model_shape_valid(model, collection, _physics_shape_type_list) ||
			shape_type_from_pointer(collection) != _physics_shape_type_list || remaining < (long)sizeof(hkMoppCode))
			return false;
		byte *address = (byte *)codes.address + (codes.count - remaining);
		if ((unsigned long)address % alignof(hkMoppCode))
			return false;
		long size = ((hkMoppCode *)address)->getSize();
		if (size < (long)sizeof(hkMoppCode) || align_address(size, 4) > (unsigned long)remaining)
			return false;
		remaining -= align_address(size, 4);
	}
	return remaining == 0;
}

/* port: node mappings and component construction share these TU limits. NONE denotes object space. */
static bool physics_model_bodies_valid(s_physics_model_definition const *model)
{
	if (model->nodes.count > MAXIMUM_NODES_PER_MODEL || model->rigid_bodies.count > k_maximum_rigid_bodies_per_physics_model ||
		model->node_constraint_edges.count > k_maximum_node_constraint_edges_per_physics_model ||
		!cache_file_tag_block_valid<s_physics_model_node>(model->nodes) ||
		!cache_file_tag_block_valid<s_physics_model_rigid_body>(model->rigid_bodies) ||
		!cache_file_tag_block_valid<s_physics_model_node_constraint_edge>(model->node_constraint_edges))
		return false;

	s_physics_model_rigid_body const *bodies = (s_physics_model_rigid_body const *)model->rigid_bodies.address;
	for (long index = 0; index < model->rigid_bodies.count; index++)
	{
		if (bodies[index].node_index < NONE || bodies[index].node_index >= model->nodes.count)
			return false;
	}

	s_physics_model_node_constraint_edge const *edges = (s_physics_model_node_constraint_edge const *)model->node_constraint_edges.address;
	for (long index = 0; index < model->node_constraint_edges.count; index++)
	{
		s_physics_model_node_constraint_edge const &edge = edges[index];
		if (edge.node_index_a < NONE || edge.node_index_a >= model->nodes.count ||
			edge.node_index_b < NONE || edge.node_index_b >= model->nodes.count || edge.node_index_a == edge.node_index_b ||
			!cache_file_tag_block_valid<s_physics_model_node_constraint_edge_constraint>(edge.constraint_references))
			return false;
	}
	return true;
}
#endif

void physics_model_fixup(long physics_model_definition_index, bool vtables_only)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);
#ifdef OPENH2_NATIVE
	/* port: reject invalid mappings before any caller observes a partially fixed model. */
	if (global_tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(physics_model_definition_index)].size < (long)sizeof(*physics_model) ||
		(unsigned long)physics_model % alignof(s_physics_model_definition) || !physics_model_bodies_valid(physics_model))
		throw std::runtime_error("invalid physics model bodies");
	/* port: check inline storage and shared arrays before constructing the shapes. */
	if (!physics_model_shapes_valid(physics_model, vtables_only))
		throw std::runtime_error("invalid physics model shapes");
#endif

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
			new (&sphere->sphere_shape) c_sphere_shape(true);
			new (&sphere->transform_shape) c_transform_shape(true);
		}
		else
		{
			new (&sphere->sphere_shape) c_sphere_shape(true, sphere);
			new (&sphere->transform_shape) c_transform_shape(true, NULL, &sphere->sphere_shape);
		}
	}

	for (long multi_sphere_index = 0; multi_sphere_index < physics_model->multi_spheres.count; multi_sphere_index++)
	{
		s_physics_model_multi_sphere *multi_sphere = TAG_BLOCK_GET_ELEMENT(&physics_model->multi_spheres, multi_sphere_index, s_physics_model_multi_sphere);

		if (vtables_only)
		{
			new (&multi_sphere->multi_sphere_shape) c_multi_sphere_shape(true);
		}
		else
		{
			new (&multi_sphere->multi_sphere_shape) c_multi_sphere_shape(true, multi_sphere);
		}
	}

	for (long pill_index = 0; pill_index < physics_model->pills.count; pill_index++)
	{
		s_physics_model_pill *pill = TAG_BLOCK_GET_ELEMENT(&physics_model->pills, pill_index, s_physics_model_pill);

		if (vtables_only)
		{
			new (&pill->pill_shape) c_capsule_shape(true);
		}
		else
		{
			new (&pill->pill_shape) c_capsule_shape(true, pill);
		}
	}

	for (long box_index = 0; box_index < physics_model->boxes.count; box_index++)
	{
		s_physics_model_box *box = TAG_BLOCK_GET_ELEMENT(&physics_model->boxes, box_index, s_physics_model_box);

		if (vtables_only)
		{
			new (&box->box_shape) c_box_shape(true);
			new (&box->transform_shape) c_transform_shape(true);
		}
		else
		{
			new (&box->box_shape) c_box_shape(true, box);
			new (&box->transform_shape) c_transform_shape(true, NULL, &box->box_shape);
		}
	}

	for (long triangle_index = 0; triangle_index < physics_model->triangles.count; triangle_index++)
	{
		s_physics_model_triangle *triangle = TAG_BLOCK_GET_ELEMENT(&physics_model->triangles, triangle_index, s_physics_model_triangle);

		if (vtables_only)
		{
			new (&triangle->triangle_shape) c_triangle_shape(true);
		}
		else
		{
			new (&triangle->triangle_shape) c_triangle_shape(true, triangle);
		}
	}

	{
		long polyhedron_index;
		long vertices_index = 0;
		long planes_index = 0;

		for (polyhedron_index = 0; polyhedron_index < physics_model->polyhedra.count; polyhedron_index++)
		{
			s_physics_model_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedra, polyhedron_index, s_physics_model_polyhedron);
			c_convex_vertices_shape *polyhedron_shape = &polyhedron->polyhedron_shape;

			if (vtables_only)
			{
				new (polyhedron_shape) c_convex_vertices_shape(true);
			}
			else
			{
				bool uses_internal_storage = polyhedron_shape->m_rotatedVertices.usesInternalStorage();
				hkConvexVerticesShape::FourVectors *vertices = uses_internal_storage ? polyhedron_shape->m_rotatedVertices.getInternalStorage() : TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedron_vertices, vertices_index, hkConvexVerticesShape::FourVectors);
				hkVector4 *planes = TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedron_planes, planes_index, hkVector4);

				new (polyhedron_shape) c_convex_vertices_shape(true, polyhedron, vertices, planes);

				vertices_index += uses_internal_storage ? 0 : polyhedron_shape->m_rotatedVertices.getSize();
				planes_index += polyhedron_shape->m_planeEquations.getSize();
			}
		}

		if (!vtables_only)
		{
			match_assert(THIS_FILE, 2022, vertices_index==physics_model->polyhedron_vertices.count);
			match_assert(THIS_FILE, 2023, planes_index==physics_model->polyhedron_planes.count);
		}
	}

	{
		long list_index;
		long shapes_index = 0;

		for (list_index = 0; list_index < physics_model->lists.count; list_index++)
		{
			c_list_shape *list_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, list_index, c_list_shape);

			if (vtables_only)
			{
				new (list_shape) c_list_shape(true);
			}
			else
			{
				bool uses_internal_storage = list_shape->m_childInfo.usesInternalStorage();
				hkListShape::ChildInfo *shapes = uses_internal_storage ? list_shape->m_childInfo.getInternalStorage() : TAG_BLOCK_GET_ELEMENT(&physics_model->list_shapes, shapes_index, hkListShape::ChildInfo);

				new (list_shape) c_list_shape(true, NULL, shapes);

				for (long child_shape_index = 0; child_shape_index < list_shape->getNumChildShapes(); child_shape_index++)
				{
					shapes[child_shape_index].m_shape = physics_model_fixup_shape_pointer(physics_model, shapes[child_shape_index].m_shape);
					shapes[child_shape_index].m_collisionFilterInfo = 0;
				}

				shapes_index += uses_internal_storage ? 0 : list_shape->m_childInfo.getSize();
			}
		}

		if (!vtables_only)
		{
			match_assert(THIS_FILE, 2060, shapes_index==physics_model->list_shapes.count);
		}
	}

	{
		long mopp_index;
		long mopp_code_offset = 0;

		for (mopp_index = 0; mopp_index < physics_model->mopps.count; mopp_index++)
		{
			c_mopp_bv_tree_shape *mopp_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, mopp_index, c_mopp_bv_tree_shape);

			if (vtables_only)
			{
				new (mopp_shape) c_mopp_bv_tree_shape(true);
			}
			else
			{
				hkShapeCollection *shape_collection = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, shape_index_from_pointer(mopp_shape->getShapeCollection()), c_list_shape);
				hkMoppCode *code = mopp_code_data_get_mopp_code(&physics_model->mopp_codes, mopp_code_offset);

				new (mopp_shape) c_mopp_bv_tree_shape(true, NULL, shape_collection, code);

				mopp_code_offset += align_address(code->getSize(), 4);
			}
		}

		if (!vtables_only)
		{
			match_assert(THIS_FILE, 2093, mopp_code_offset==physics_model->mopp_codes.size);
		}
	}

	for (long phantom_shape_index = 0; phantom_shape_index < physics_model->phantoms.count; phantom_shape_index++)
	{
		s_physics_model_phantom *phantom = TAG_BLOCK_GET_ELEMENT(&physics_model->phantoms, phantom_shape_index, s_physics_model_phantom);
		c_bv_shape *bv_shape = &phantom->bv_shape;
		c_phantom_shape *phantom_shape = &phantom->phantom_shape;

		if (vtables_only)
		{
			new (bv_shape) c_bv_shape(true);
			new (phantom_shape) c_phantom_shape(true);
		}
		else
		{
			long phantom_material_index = phantom_shape->get_phantom_material_index();
			hkShape *bounding_volume_shape = physics_model_fixup_shape_pointer(physics_model, bv_shape->m_boundingVolumeShape);

			new (bv_shape) c_bv_shape(true, NULL, bounding_volume_shape, phantom_shape);
			new (phantom_shape) c_phantom_shape(true, (void *)phantom_material_index);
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

	match_assert(THIS_FILE, 2142, VALID_PHYSICS_SHAPE_TYPE(shape_type));

	switch (shape_type)
	{
	case _physics_shape_type_sphere:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->spheres, shape_index, s_physics_model_sphere)->transform_shape;
		break;
	case _physics_shape_type_multi_sphere:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->multi_spheres, shape_index, s_physics_model_multi_sphere)->multi_sphere_shape;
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
		shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, shape_index, c_list_shape);
		break;
	case _physics_shape_type_mopp:
		shape = TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, shape_index, c_mopp_bv_tree_shape);
		break;
	case _physics_shape_type_phantom:
		shape = &TAG_BLOCK_GET_ELEMENT(&physics_model->phantoms, shape_index, s_physics_model_phantom)->bv_shape;
		break;
	}

	match_assert(THIS_FILE, 2157, shape!=NULL);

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
#ifdef OPENH2_NATIVE
	/* port: reject unknown encoded references before the TU diagnostic. */
	if (!VALID_PHYSICS_SHAPE_TYPE(shape_type) || shape_index < 0 || shape_index >= k_maximum_shapes_per_physics_model)
		throw std::runtime_error("invalid physics shape reference");
#endif
	match_assert(THIS_FILE, 2170, VALID_PHYSICS_SHAPE_TYPE(shape_type));
	match_assert(THIS_FILE, 2170, shape_index>=0 && shape_index<k_maximum_shapes_per_physics_model);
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

string_id physics_model_compute_best_material_rigid_body(long physics_model_index, long rigid_body_index, c_global_material_type *global_material_type)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_index);
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
	s_physics_model_primitive const *physics_model_primitive = NULL;
	hkShape const *shape = rigid_body->shape;
	string_id material_name = _string_id_empty_string;

	if (shape->getType() == HK_SHAPE_MOPP)
	{
		shape = static_cast<hkBvTreeShape const *>(shape)->getShapeCollection();
	}

	if (is_havok_shape_collection(shape))
	{
		hkShapeCollection const *shape_collection = static_cast<hkShapeCollection const *>(shape);
		hkShapeCollection::AllocBuffer alloc_buffer;
		hkShape const *first_child = shape_collection->getChildShape(shape_collection->getFirstKey(), alloc_buffer);

		if (first_child->getType() == HK_SHAPE_BV)
		{
			first_child = static_cast<hkBvShape const *>(first_child)->getBoundingVolumeShape();
		}

		if (first_child->getType() == HK_SHAPE_TRANSFORM)
		{
			first_child = static_cast<hkTransformShape const *>(first_child)->getChildShape();
		}

		physics_model_primitive = hkShape_get_primitive(first_child);
	}
	else
	{
		if (shape->getType() == HK_SHAPE_BV)
		{
			shape = static_cast<hkBvShape const *>(shape)->getBoundingVolumeShape();
		}

		if (shape->getType() == HK_SHAPE_TRANSFORM)
		{
			shape = static_cast<hkTransformShape const *>(shape)->getChildShape();
		}

		physics_model_primitive = hkShape_get_primitive(shape);
	}

	match_assert(THIS_FILE, 2494, physics_model_primitive!=NULL);

	if (physics_model_primitive->material_index != NONE)
	{
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_primitive->material_index, s_physics_model_material);

		material_name = material->global_name;
		if (global_name_get_material(material_name) == NULL)
		{
			material_name = material->local_name;
		}
	}

	*global_material_type = physics_model_primitive->material_type;

	return material_name;
}

c_physics_model_constraint_bodies_iterator::c_physics_model_constraint_bodies_iterator(s_physics_model_definition *physics_model)
{
	m_physics_model_definition = physics_model;

	init();
}

c_physics_model_constraint_bodies_iterator::c_physics_model_constraint_bodies_iterator(long physics_model_index)
{
	m_physics_model_definition = physics_model_definition_get(physics_model_index);

	init();
}

void c_physics_model_constraint_bodies_iterator::init()
{
	m_constraint_reference.constraint_type = _physics_model_constraint_type_hinge;
	m_constraint_reference.constraint_type_index = 0;

	while (get() == NULL && m_constraint_reference.constraint_type < k_constaint_type_count - 1)
	{
		m_constraint_reference.constraint_type = m_constraint_reference.constraint_type + 1;
		m_constraint_reference.constraint_type_index = 0;
	}
}

s_physics_model_constraint_bodies *c_physics_model_constraint_bodies_iterator::get()
{
	return physics_model_constraint_reference_get_constraint_bodies(m_physics_model_definition, &m_constraint_reference);
}

tag_block *c_physics_model_constraint_bodies_iterator::get_tag_block(long *element_size)
{
	return physics_model_constraint_reference_get_tag_block(m_physics_model_definition, &m_constraint_reference, element_size);
}

e_physics_model_constraint_type c_physics_model_constraint_bodies_iterator::get_constraint_type() const
{
	return (e_physics_model_constraint_type)m_constraint_reference.constraint_type;
}

long c_physics_model_constraint_bodies_iterator::get_constraint_type_index() const
{
	return m_constraint_reference.constraint_type_index;
}

s_physics_model_constraint_reference const *c_physics_model_constraint_bodies_iterator::get_physics_model_constraint_reference() const
{
	return &m_constraint_reference;
}

void c_physics_model_constraint_bodies_iterator::next()
{
	m_constraint_reference.constraint_type_index++;

	while (get() == NULL && m_constraint_reference.constraint_type < k_constaint_type_count - 1)
	{
		m_constraint_reference.constraint_type = m_constraint_reference.constraint_type + 1;
		m_constraint_reference.constraint_type_index = 0;
	}
}

tag_block *physics_model_constraint_reference_get_tag_block(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference, long *tag_block_element_size)
{
	tag_block *block = NULL;

	match_assert(THIS_FILE, 2599, physics_model_definition!=NULL);
	match_assert(THIS_FILE, 2600, tag_block_element_size!=NULL);

	switch (reference->constraint_type)
	{
	case _physics_model_constraint_type_hinge:
		block = &physics_model_definition->hinge_constraints;
		*tag_block_element_size = sizeof(s_physics_model_hinge_constraint);
		break;
	case _physics_model_constraint_type_limited_hinge:
		block = &physics_model_definition->limited_hinge_constraints;
		*tag_block_element_size = sizeof(s_physics_model_limited_hinge_constraint);
		break;
	case _physics_model_constraint_type_ragdoll:
		block = &physics_model_definition->ragdoll_constraints;
		*tag_block_element_size = sizeof(s_physics_model_ragdoll_constraint);
		break;
	case _physics_model_constraint_type_stiff_spring:
		block = &physics_model_definition->stiff_spring_constraints;
		*tag_block_element_size = sizeof(s_physics_model_stiff_spring_constraint);
		break;
	case _physics_model_constraint_type_ball_and_socket:
		block = &physics_model_definition->ball_and_socket_constraints;
		*tag_block_element_size = sizeof(s_physics_model_ball_and_socket_constraint);
		break;
	case _physics_model_constraint_type_prismatic:
		block = &physics_model_definition->prismatic_constraints;
		*tag_block_element_size = sizeof(s_physics_model_prismatic_constraint);
		break;
	default:
		match_unreachable(THIS_FILE, 2635);
	}

	match_assert(THIS_FILE, 2639, block!=NULL);

	return block;
}

s_physics_model_constraint_bodies *physics_model_constraint_reference_get_constraint_bodies(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference)
{
	s_physics_model_constraint_bodies *bodies = NULL;

	match_assert(THIS_FILE, 2651, physics_model_definition!=NULL);
	match_assert(THIS_FILE, 2652, reference!=NULL);
	match_assert(THIS_FILE, 2653, reference->constraint_type_index>=0);

	long size;
	tag_block *block = physics_model_constraint_reference_get_tag_block(physics_model_definition, reference, &size);
	if (reference->constraint_type_index < block->count)
	{
		bodies = (s_physics_model_constraint_bodies *)tag_block_get_element_with_size(block, reference->constraint_type_index, size);
	}

	return bodies;
}

void c_phantom_shape::phantomEnterEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable, hkCollisionInput const &collision_input)
{
	match_assert(THIS_FILE, 2673, phantom_collidable!=NULL);
	match_assert(THIS_FILE, 2674, other_collidable!=NULL);

	long material_index = get_phantom_material_index();
	hkRigidBody *phantom_rigid_body = hkGetRigidBody(phantom_collidable);
	hkRigidBody *other_rigid_body = hkGetRigidBody(other_collidable);

	if (phantom_rigid_body != NULL && other_rigid_body != NULL)
	{
		long havok_component_index = havok_entity_get_havok_component_index(phantom_rigid_body);
		if (havok_component_index != NONE)
		{
			long rigid_body_index = havok_entity_get_havok_component_rigid_body_index(phantom_rigid_body);
			c_havok_component *havok_component = havok_component_get(havok_component_index);

			havok_component->notify_entity_entered_phantom_material(havok_component_index, rigid_body_index, phantom_rigid_body, other_rigid_body, material_index);
		}
	}
}

void c_phantom_shape::phantomLeaveEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable)
{
	long material_index = get_phantom_material_index();
	hkRigidBody *phantom_rigid_body = hkGetRigidBody(phantom_collidable);
	hkRigidBody *other_rigid_body = hkGetRigidBody(other_collidable);

	if (phantom_rigid_body != NULL && other_rigid_body != NULL)
	{
		long havok_component_index = havok_entity_get_havok_component_index(phantom_rigid_body);
		if (havok_component_index != NONE)
		{
			long rigid_body_index = havok_entity_get_havok_component_rigid_body_index(phantom_rigid_body);
			c_havok_component *havok_component = havok_component_get(havok_component_index);

			havok_component->notify_entity_left_phantom_material(havok_component_index, rigid_body_index, phantom_rigid_body, other_rigid_body, material_index);
		}
	}
}

void physics_model_flag_deterministic_nodes(long physics_model_definition_index, c_static_flags<255> *deterministic_nodes)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);

	for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

		if (physics_model_rigid_body->node_index >= 0)
		{
			deterministic_nodes->set(physics_model_rigid_body->node_index, true);
		}
	}

	for (long constraint_edge_index = 0; constraint_edge_index < physics_model->node_constraint_edges.count; constraint_edge_index++)
	{
		s_physics_model_node_constraint_edge *node_constraint_edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, constraint_edge_index, s_physics_model_node_constraint_edge);

		if (node_constraint_edge->node_index_a >= 0)
		{
			deterministic_nodes->set(node_constraint_edge->node_index_a, true);
		}

		if (node_constraint_edge->node_index_b >= 0)
		{
			deterministic_nodes->set(node_constraint_edge->node_index_b, true);
		}
	}

	s_physics_model_constraint_bodies *bodies = NULL;
	for (c_physics_model_constraint_bodies_iterator iterator(physics_model_definition_index); (bodies = iterator.get()) != NULL; iterator.next())
	{
		if (bodies->node_index_a >= 0)
		{
			deterministic_nodes->set(bodies->node_index_a, true);
		}

		if (bodies->node_index_b >= 0)
		{
			deterministic_nodes->set(bodies->node_index_b, true);
		}
	}

	for (long point_to_path_curve_index = 0; point_to_path_curve_index < physics_model->point_to_path_curves.count; point_to_path_curve_index++)
	{
		s_physics_model_point_to_path_curve *point_to_path_curve = TAG_BLOCK_GET_ELEMENT(&physics_model->point_to_path_curves, point_to_path_curve_index, s_physics_model_point_to_path_curve);

		if (point_to_path_curve->node_index >= 0)
		{
			deterministic_nodes->set(point_to_path_curve->node_index, true);
		}
	}
}
