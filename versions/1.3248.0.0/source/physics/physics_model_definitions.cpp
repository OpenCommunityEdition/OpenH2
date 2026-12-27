#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/static_arrays.h"
#include "physics/physics_model_definitions.h"
#include "physics_model_layout.h"
#include "havok_shape_layout.h"
#include "havok_entity_layout.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\physics_model_definitions.cpp"

#define VALID_PHYSICS_SHAPE_TYPE(shape_type) ((shape_type)==_physics_shape_type_phantom || IN_RANGE(shape_type, _physics_shape_type_sphere, _physics_shape_type_multi_sphere) || IN_RANGE(shape_type, _physics_shape_type_list, _physics_shape_type_mopp))

enum
{
	k_maximum_shapes_per_physics_model = 1024,
	k_minimum_physics_model_shape_reference_count = 128
};

enum e_physics_shape_type
{
	_physics_shape_type_sphere = 0,
	_physics_shape_type_pill,
	_physics_shape_type_box,
	_physics_shape_type_triangle,
	_physics_shape_type_polyhedron,
	_physics_shape_type_multi_sphere,
	k_physics_primitive_shape_type_count,

	_physics_shape_type_phantom = k_physics_primitive_shape_type_count,
	_physics_shape_type_list = 14,
	_physics_shape_type_mopp,

	k_physics_shape_type_count
};

enum e_physics_model_constraint_type
{
	_physics_model_constraint_type_hinge = 0,
	_physics_model_constraint_type_limited_hinge,
	_physics_model_constraint_type_ragdoll,
	_physics_model_constraint_type_stiff_spring,
	_physics_model_constraint_type_ball_and_socket,
	_physics_model_constraint_type_prismatic,
	k_constaint_type_count
};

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

struct s_physics_model_constraint_bodies
{
	string_id name;
	short node_index_a;
	short node_index_b;
	real_matrix4x3 transform_a;
	real_matrix4x3 transform_b;
	short node_edge_index;
	short pad;
};

struct s_physics_model_hinge_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
};

struct s_physics_model_limited_hinge_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real limit_friction;
	real limit_min_angle;
	real limit_max_angle;
};

struct s_physics_model_ragdoll_constraint
{
	s_physics_model_constraint_bodies bodies;
	c_flags_no_init<long, unsigned long, 32> pad; // padding in the tag, but a class: only its clear() is used
	real min_twist;
	real max_twist;
	real min_cone;
	real max_cone;
	real min_plane;
	real max_plane;
	real max_friction_torque;
};

struct s_physics_model_stiff_spring_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real spring_length;
};

struct s_physics_model_ball_and_socket_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
};

struct s_physics_model_prismatic_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real min_limit;
	real max_limit;
	real max_friction_force;
};

struct s_physics_model_node_constraint_edge
{
	c_global_material_type runtime_material_type_a;
	c_global_material_type runtime_material_type_b;
	short node_index_a;
	short node_index_b;
	tag_block constraint_references;              /* s_physics_model_node_constraint_edge_constraint */
	string_id material_name_a;
	string_id material_name_b;
};

struct s_physics_model_point_to_path_curve
{
	string_id name;
	short node_index;
	short pad;
	tag_block points;                             /* s_physics_model_point_to_path_curve_point */
};

/* ---------- classes */

class c_physics_model_constraint_bodies_iterator
{
public:
	c_physics_model_constraint_bodies_iterator(s_physics_model_definition *physics_model_definition);
	c_physics_model_constraint_bodies_iterator(long physics_model_index);
	s_physics_model_constraint_bodies *get();
	tag_block *get_tag_block(long *element_size);
	e_physics_model_constraint_type get_constraint_type() const;
	long get_constraint_type_index() const;
	s_physics_model_constraint_reference const *get_physics_model_constraint_reference() const;
	void next();

private:
	void init();

	s_physics_model_definition *m_physics_model_definition;
	s_physics_model_constraint_reference m_constraint_reference;
};

/* ---------- prototypes */

hkShape *physics_model_fixup_shape_pointer(s_physics_model_definition const *physics_model, hkShape const *shape);
hkShape *physics_model_get_shape_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short shape_index);
hkShape const *shape_pointer_from_type_and_index(short shape_type, short shape_index);
short shape_type_from_pointer(hkShape const *shape);
short shape_index_from_pointer(hkShape const *shape);
tag_block *physics_model_constraint_reference_get_tag_block(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference, long *tag_block_element_size);
void physics_model_flag_deterministic_nodes(long physics_model_definition_index, c_static_flags<255> *deterministic_nodes);

s_physics_model_constraint_bodies *physics_model_constraint_reference_get_constraint_bodies(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference);

// Inferred tag element sizes and offsets of the shape inside each entry.
struct s_physics_model_sphere_tag_layout { byte opaque[0xA0]; };
struct s_physics_model_multi_sphere { byte opaque[0xC0]; };
struct s_physics_model_pill_tag_layout { byte opaque[0x60]; };
struct s_physics_model_box { byte opaque[0xB0]; };
struct s_physics_model_triangle { byte opaque[0x70]; };
struct s_physics_model_polyhedron { byte opaque[0x120]; };
struct s_physics_model_list { byte opaque[0x68]; };
struct s_physics_model_mopp { byte opaque[0x28]; };
struct s_physics_model_phantom { byte opaque[0x40]; };

void update_physics_referenced_object_to_minimum_reference_count(hkReferencedObject const *object)
{
	match_assert(THIS_FILE, 1903, object!=NULL);

	const_cast<hkReferencedObject *>(object)->reference_count = k_minimum_physics_model_shape_reference_count;

	match_assert(THIS_FILE, 1907, halo_managed_memory_address(object));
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

	match_assert(THIS_FILE, 2181, VALID_PHYSICS_SHAPE_TYPE(shape_type));

	switch (shape_type)
	{
	case _physics_shape_type_sphere:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->spheres, shape_index, s_physics_model_sphere_tag_layout)->opaque + 0x40);
		break;
	case _physics_shape_type_multi_sphere:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->multi_spheres, shape_index, s_physics_model_multi_sphere)->opaque + 0x20);
		break;
	case _physics_shape_type_pill:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->pills, shape_index, s_physics_model_pill_tag_layout)->opaque + 0x20);
		break;
	case _physics_shape_type_box:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->boxes, shape_index, s_physics_model_box)->opaque + 0x50);
		break;
	case _physics_shape_type_triangle:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->triangles, shape_index, s_physics_model_triangle)->opaque + 0x20);
		break;
	case _physics_shape_type_polyhedron:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->polyhedra, shape_index, s_physics_model_polyhedron)->opaque + 0x20);
		break;
	case _physics_shape_type_list:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->lists, shape_index, s_physics_model_list));
		break;
	case _physics_shape_type_mopp:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, shape_index, s_physics_model_mopp));
		break;
	case _physics_shape_type_phantom:
		shape = reinterpret_cast<hkShape *>(TAG_BLOCK_GET_ELEMENT(&physics_model->phantoms, shape_index, s_physics_model_phantom));
		break;
	}

	match_assert(THIS_FILE, 2196, shape!=NULL);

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
	match_assert(THIS_FILE, 2209, VALID_PHYSICS_SHAPE_TYPE(shape_type));
	match_assert(THIS_FILE, 2209, shape_index>=0 && shape_index<k_maximum_shapes_per_physics_model);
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

	match_assert(THIS_FILE, 2648, physics_model_definition!=NULL);
	match_assert(THIS_FILE, 2649, tag_block_element_size!=NULL);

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
		match_unreachable(THIS_FILE, 2684);
	}

	match_assert(THIS_FILE, 2688, block!=NULL);

	return block;
}

s_physics_model_constraint_bodies *physics_model_constraint_reference_get_constraint_bodies(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference)
{
	s_physics_model_constraint_bodies *bodies = NULL;

	match_assert(THIS_FILE, 2700, physics_model_definition!=NULL);
	match_assert(THIS_FILE, 2701, reference!=NULL);
	match_assert(THIS_FILE, 2702, reference->constraint_type_index>=0);

	long size;
	tag_block *block = physics_model_constraint_reference_get_tag_block(physics_model_definition, reference, &size);
	if (reference->constraint_type_index < block->count)
	{
		bodies = (s_physics_model_constraint_bodies *)tag_block_get_element_with_size(block, reference->constraint_type_index, size);
	}

	return bodies;
}

void physics_model_flag_deterministic_nodes(long physics_model_definition_index, c_static_flags<255> *deterministic_nodes)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);
	match_assert(THIS_FILE, 2775, physics_model);

	for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

		if (physics_model_rigid_body->node_index >= 0)
		{
			// Only this first call to set remains out of line.
			auto set = &c_static_flags<255>::set;
			(deterministic_nodes->*set)(physics_model_rigid_body->node_index, true);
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

string_id physics_model_compute_best_material_rigid_body(long physics_model_index, long rigid_body_index, c_global_material_type *global_material_type)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_index);
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
	match_assert(THIS_FILE, 2492, rigid_body);
	s_physics_model_primitive const *physics_model_primitive = NULL;
	hkShape const *shape = rigid_body->shape;
	string_id material_name = _string_id_empty_string;
	match_assert(THIS_FILE, 2498, global_material_type);

	if (shape->getType() == HK_SHAPE_MOPP)
	{
		shape = static_cast<s_havok_child_shape_layout const *>(shape)->child;
	}

	if (is_havok_shape_collection(shape))
	{
		hkShapeCollection const *shape_collection = static_cast<hkShapeCollection const *>(shape);
		hkShapeCollection::AllocBuffer alloc_buffer;
		hkShape const *first_child = shape_collection->getChildShape(shape_collection->getFirstKey(), alloc_buffer);
		match_assert(THIS_FILE, 2512, first_child);

		if (first_child->getType() == HK_SHAPE_BV)
		{
			first_child = static_cast<s_havok_child_shape_layout const *>(first_child)->child;
		}

		if (first_child->getType() == HK_SHAPE_TRANSFORM)
		{
			first_child = static_cast<s_havok_child_shape_layout const *>(first_child)->child;
		}

		physics_model_primitive = hkShape_get_primitive(first_child);
	}
	else
	{
		if (shape->getType() == HK_SHAPE_BV)
		{
			shape = static_cast<s_havok_child_shape_layout const *>(shape)->child;
		}

		if (shape->getType() == HK_SHAPE_TRANSFORM)
		{
			shape = static_cast<s_havok_child_shape_layout const *>(shape)->child;
		}

		physics_model_primitive = hkShape_get_primitive(shape);
	}

	match_assert(THIS_FILE, 2541, physics_model_primitive!=NULL);

	if (physics_model_primitive->material_index != NONE)
	{
		s_physics_model_material *physics_model_material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_primitive->material_index, s_physics_model_material);
		match_assert(THIS_FILE, 2547, physics_model_material);

		material_name = physics_model_material->global_name;
		if (global_name_get_material(material_name) == NULL)
		{
			material_name = physics_model_material->local_name;
		}
	}

	*global_material_type = physics_model_primitive->material_type;

	return material_name;
}

struct hkCollisionInput;
long havok_entity_get_havok_component_index(hkEntity const *entity);
long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity);

// The phantom material index is stored at offset 0x10. Other inherited
// fields and slots of the external shape are omitted.
class c_phantom_shape
{
public:
	virtual void phantomEnterEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable, hkCollisionInput const &collision_input);
	virtual void phantomLeaveEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable);

private:
	byte unknown08[8];
	long m_phantom_material_index;
};

void c_phantom_shape::phantomEnterEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable, hkCollisionInput const &collision_input)
{
	match_assert(THIS_FILE, 2722, phantom_collidable!=NULL);
	match_assert(THIS_FILE, 2723, other_collidable!=NULL);

	long material_index = m_phantom_material_index;
	hkRigidBody *phantom_rigid_body = phantom_collidable->type == 1 ? phantom_collidable->rigid_body : NULL;
	hkRigidBody *other_rigid_body = other_collidable->type == 1 ? other_collidable->rigid_body : NULL;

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
	long material_index = m_phantom_material_index;
	hkRigidBody *phantom_rigid_body = phantom_collidable->type == 1 ? phantom_collidable->rigid_body : NULL;
	hkRigidBody *other_rigid_body = other_collidable->type == 1 ? other_collidable->rigid_body : NULL;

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
