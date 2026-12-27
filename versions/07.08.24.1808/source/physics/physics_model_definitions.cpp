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
#include "cseries/cseries_errors.h"
#include "game/materials.h"
#include "models/model_definitions.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "architect/h2alang/h2alang.h"

#include "physics/havok_rigid_body.h"
#ifdef TAG_BUILD
#include <hkutilities2/inertia/hkInertiaTensorComputer.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\physics\\physics_model_definitions.cpp"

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

#ifdef TAG_BUILD
/* The versions before the current ones, for old tags. */

enum
{
	_physics_shape_type_list_V1 = _physics_shape_type_multi_sphere,
	_physics_shape_type_mopp_V1,

	k_physics_shape_type_count_V1
};

struct s_physics_model_rigid_body_v1
{
	short node_index;
	short region_index;
	short permutation_index;
	short pad;
	word flags;
	short motion_type;
	long pad2;
	real linear_damping;
	real angular_damping;
	hkShape const *shape;
	real mass;
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
	real_vector3d center_of_mass_offset;
	long pad3;
};

struct s_physics_model_phantom_type_v0
{
	word flags;
	char minimum_physics_size;
	char maximum_physics_size;
	string_id marker_name;
	string_id alignment_marker_name;
	long pad[4];
	real linear_acceleration_dead_radius;
	real acceleration_towards_center;
	real maximum_velocity_towards_center;
	real acceleration_towards_axis;
	real maximum_velocity_towards_axis;
	real acceleration_towards_direction;
	real maximum_velocity_towards_direction;
	long pad2[8];
	real alignment_angular_acceleration;
	real maximum_alignment_angular_velocity;
	real spin_angular_acceleration;
	real maximum_spin_angular_velocity;
};

struct s_physics_model_definition_v1
{
	unsigned long flags;
	real mass;
	byte pad[56];
	tag_block rigid_bodies;                       /* s_physics_model_rigid_body */
	tag_block materials;                          /* s_physics_model_material */
	tag_block spheres;                            /* s_physics_model_sphere */
	tag_block pills;                              /* s_physics_model_pill */
	tag_block boxes;                              /* s_physics_model_box */
	tag_block triangles;                          /* s_physics_model_triangle */
	tag_block polyhedra;                          /* s_physics_model_polyhedron */
	tag_block polyhedron_vertices;                /* hkConvexVerticesShape::FourVectors */
	tag_block polyhedron_planes;                  /* hkVector4 */
	tag_block mass_distributions;                 /* s_physics_model_mass_distribution */
	tag_block lists;                              /* s_physics_model_list */
	tag_block list_shapes;                        /* hkListShape::ChildInfo */
	tag_block mopps;                              /* s_physics_model_mopp */
	tag_data mopp_codes;
	tag_block hinge_constraints;                  /* s_physics_model_hinge_constraint */
	tag_block ragdoll_constraints;                /* s_physics_model_ragdoll_constraint */
	tag_block regions;                            /* s_physics_model_region */
	tag_block nodes;                              /* s_physics_model_node */
	tag_block import_info;
	tag_block errors;
};
#endif // TAG_BUILD

/* ---------- prototypes */

hkShape *physics_model_fixup_shape_pointer(s_physics_model_definition const *physics_model, hkShape const *shape);
hkShape *physics_model_get_shape_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short shape_index);
hkShape const *shape_pointer_from_type_and_index(short shape_type, short shape_index);
short shape_type_from_pointer(hkShape const *shape);
short shape_index_from_pointer(hkShape const *shape);
tag_block *physics_model_constraint_reference_get_tag_block(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference, long *tag_block_element_size);
void physics_model_flag_deterministic_nodes(long physics_model_definition_index, c_static_flags<255> *deterministic_nodes);

#ifdef TAG_BUILD
void mopp_code_data_byte_swap(void *block_element, void *address, long size);
static bool physics_model_postprocess(long tag_index, bool for_editing);
static void physics_model_compute_physics_properties(long physics_model_definition_index);
static void physics_model_compute_mass_distribution(s_physics_model_definition *physics_model, hkShape const *shape, hkReal &mass, hkVector4 &center_of_mass, hkMatrix3 &inertia_tensor, bool *has_phantom);
static void physics_model_postprocess_phantoms(long physics_model_definition_index);
static void physics_model_postprocess_primitive_flags(long physics_model_definition_index);
static void physics_model_postprocess_node_constraint_edges(long physics_model_definition_index, bool for_editing);
static void physics_model_postprocess_node_constraint_edge_materials(long physics_model_definition_index);
static string_id physics_model_get_node_material_name(long physics_model_definition_index, long node_index);
static long tag_block_get_shape_index_hack(tag_block const *block, hkShape const *shape);
static bool rigid_body_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool phantom_type_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void polyhedron_delete_element(tag_block *block, long element_index);
static bool physics_model_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool physics_model_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static wchar_t *rigid_body_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static wchar_t *material_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static wchar_t *node_constraint_edge_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static tag_block *constraint_resolve_block_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
static bool constraint_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition);
static tag_block *permutation_resolve_block_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
static bool permutation_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition);
static tag_block *shape_resolve_block_reference(long tag_index, tag_field const *shape_index_field, void const *block_index_reference, void const *parent_element_address);
static bool shape_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition);

/* ---------- globals */

class c_material_string_editor;
extern c_material_string_editor g_material_string_editor;
extern tag_block_definition global_error_report_categories_block;
extern tag_block_definition global_tag_import_info_block;
extern tag_block_definition nodes_block;
extern tag_block_definition permutations_block;
extern tag_block_definition regions_block;
extern tag_block_definition rigid_bodies_block;

static real const k_rigid_body_small_minimum_radius = 0.3f;
static real const k_rigid_body_medium_minimum_radius = 0.5f;
static real const k_rigid_body_large_minimum_radius = 0.7f;
static real const k_rigid_body_huge_minimum_radius = 1.3f;
static real const k_rigid_body_extra_huge_minimum_radius = 2.0f;

/* ---------- tag definitions */

TAG_ENUM(physics_shape_type_enum, k_physics_shape_type_count)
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

s_block_index_custom_search_definition shape_search = { shape_resolve_block_reference, shape_block_definition_can_match_field };

TAG_FLAGS(primitive_flags, NUMBER_OF_PHYSICS_MODEL_PRIMITIVE_FLAGS)
{
	"unused"
};

TAG_FLAGS(physics_model_flags, 1)
{
	"unused"
};

TAG_ENUM(rigid_body_size_enum, k_rigid_body_size_count)
{
	"default",
	"tiny",
	"small",
	"medium",
	"large",
	"huge",
	"extra huge"
};

TAG_ENUM(constraint_type_enum, k_constaint_type_count)
{
	"hinge",
	"limited hinge",
	"ragdoll",
	"stiff spring",
	"ball and socket",
	"prismatic"
};

static s_block_index_custom_search_definition constraint_search = { constraint_resolve_block_reference, constraint_block_definition_can_match_field };

TAG_FLAGS(node_constraint_edge_constraint_flags, k_physics_model_rigid_body_constraint_edge_constraint_flag_count)
{
	"is rigid#this constraint makes the edge rigid until it is loosened by damage",
	"disable effects#this constraint will not generate impact effects"
};

TAG_BLOCK(physics_model_constraint_edge_constraint_block, k_maximum_constraints_per_physics_model, sizeof(s_physics_model_node_constraint_edge_constraint), NULL, NULL, NULL)
{
	{ _field_enum, "type*", &constraint_type_enum },
	{ _field_short_block_index_custom_search, "index*", &constraint_search },
	{ _field_long_flags, "flags", &node_constraint_edge_constraint_flags },
	{ _field_real, "friction#0 is the default (takes what it was set in max) anything else overrides that value" },
	FIELD_TERMINATOR
};

TAG_FLAGS(node_flags, s_physics_model_node::k_physics_model_node_flag_count)
{
	"does not animate"
};

GLOBAL_TAG_BLOCK(nodes_block, MAXIMUM_NODES_PER_MODEL, sizeof(s_physics_model_node), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_word_flags, "flags", &node_flags },
	{ _field_short_block_index, "parent*", &nodes_block },
	{ _field_short_block_index, "sibling*", &nodes_block },
	{ _field_short_block_index, "child*", &nodes_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(physics_model_node_constraint_edge_block, k_maximum_node_constraint_edges_per_physics_model, sizeof(s_physics_model_node_constraint_edge), NULL, node_constraint_edge_format, NULL)
{
	FIELD_PAD(4),
	{ _field_short_block_index, "node a*", &nodes_block },
	{ _field_short_block_index, "node b*", &nodes_block },
	{ _field_block, "constraints*", &physics_model_constraint_edge_constraint_block },
	{ _field_string_id, "node a material#if you don't fill this out we will pluck the material from the first primitive, of the first rigid body attached to node a", &g_material_string_editor, 'sted' },
	{ _field_string_id, "node b material#if you don't fill this out we will pluck the material from the first primitive, of the first rigid body attached to node b, if node b is none we use whatever material a has", &g_material_string_editor, 'sted' },
	FIELD_TERMINATOR
};

s_block_index_custom_search_definition permutation_search = { permutation_resolve_block_reference, permutation_block_definition_can_match_field };

TAG_FLAGS(rigid_body_flags, k_rigid_body_flags_count)
{
	"no collisions w/self",
	"only collide w/env",
	"disable effects#this rigid body will not generate impact effects unless it hits another dynamic rigid body that does",
	"does not interact w/environment#set this flag if this rigid bodies won't touch the environment, this allows us to open up some optimizations",
	"best early mover body# if you have either of the early mover flags set in the object definitoin this body will be choosen as the one to make every thing local to, otherwise I pick :-)",
	"has no phantom power version#don't check this flag without talking to eamon"
};

TAG_ENUM(rigid_body_motion_type_enum, k_rigid_body_motion_type_count)
{
	"sphere",
	"stabilized sphere",
	"box",
	"stabilized box",
	"keyframed",
	"fixed"
};

static tag_field rigid_bodies_block_fields_v1[] =
{
	{ _field_short_block_index, "node*", &nodes_block },
	{ _field_short_block_index, "region*", &regions_block },
	{ _field_short_block_index_custom_search, "permutation*", &permutation_search },
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &rigid_body_flags },
	{ _field_enum, "motion type", &rigid_body_motion_type_enum },
	FIELD_PAD(4),
	{ _field_real, "linear damping#this goes from 0-10 (10 is really, really high)" },
	{ _field_real, "angular damping#this goes from 0-10 (10 is really, really high)" },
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
	{ _field_real_vector3d, "center off mass offset" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field rigid_bodies_block_fields_v2[] =
{
	{ _field_short_block_index, "node*", &nodes_block },
	{ _field_short_block_index, "region*", &regions_block },
	{ _field_short_block_index_custom_search, "permutattion*", &permutation_search },
	FIELD_PAD(2),
	{ _field_real_point3d, "bouding sphere offset*" },
	{ _field_real, "bounding sphere radius*" },
	{ _field_word_flags, "flags", &rigid_body_flags },
	{ _field_enum, "motion type", &rigid_body_motion_type_enum },
	{ _field_short_block_index, "no phantom power alt", &rigid_bodies_block },
	{ _field_enum, "size", &rigid_body_size_enum },
	{ _field_real, "inertia tensor scale#0.0 defaults to 1.0" },
	{ _field_real, "linear damping#this goes from 0-10 (10 is really, really high)" },
	{ _field_real, "angular damping#this goes from 0-10 (10 is really, really high)" },
	{ _field_real_vector3d, "center off mass offset" },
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
	{ _field_real, "bounding sphere pad#the bounding sphere for this rigid body will be outset by this much" },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field_set rigid_bodies_block_field_sets[] =
{
	TAG_FIELD_SET_FULL(rigid_bodies_block_fields_v1, 0, rigid_body_convert_v1, NONE, sizeof(s_physics_model_rigid_body_v1), 4, NONE),
	TAG_FIELD_SET_FULL(rigid_bodies_block_fields_v2, 0, NULL, NONE, sizeof(s_physics_model_rigid_body), 4, NONE)
};

TAG_BLOCK_WITH_FIELD_SETS(rigid_bodies_block, "rigid_bodies_block", k_maximum_rigid_bodies_per_physics_model, rigid_bodies_block_field_sets, NULL, rigid_body_format, NULL, NULL);

TAG_BLOCK(rigid_body_indices_block, k_maximum_rigid_bodies_per_physics_model, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_block_index, "rigid body^*", &rigid_bodies_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(permutations_block, MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(s_physics_model_permutation), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_block, "rigid bodies", &rigid_body_indices_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(regions_block, MAXIMUM_REGIONS_PER_MODEL, sizeof(s_physics_model_region), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_block, "permutations", &permutations_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(phantom_type_flags_v0, 5)
{
	"generates effects",
	"use acc as force",
	"negates gravity",
	"ignores players",
	"ignores bipeds"
};

TAG_FLAGS(phantom_type_flags, k_physics_model_phantom_flags_count)
{
	"generates effects",
	"use acc as force",
	"negates gravity",
	"ignores players",
	"ignores nonplayers",
	"ignores bipeds",
	"ignores vehicles",
	"ignores weapons",
	"ignores equipment",
	"ignores garbage",
	"ignores projectiles",
	"ignores scenery",
	"ignores machines",
	"ignores controls",
	"ignores light fixtures",
	"ignores sound scenery",
	"ignores crates",
	"ignores creatures",
	"",
	"",
	"",
	"",
	"",
	"",
	"localizes physics",
	"disable linear damping",
	"disable angular damping",
	"ignores dead bipeds"
};

static tag_field phantom_type_fields_v0[] =
{
	{ _field_word_flags, "flags", &phantom_type_flags_v0 },
	{ _field_char_enum, "minimum size", &rigid_body_size_enum },
	{ _field_char_enum, "maximum size", &rigid_body_size_enum },
	{ _field_string_id, "marker name#you don't need this if you're just generating effects.  If empty it defaults to the up of the object" },
	{ _field_string_id, "alignment marker name#you don't need this if you're just generating effects.  If empty it defaults to \"marker name\"" },
	FIELD_PAD(16),
	{ _field_real, "linear dead radius#radius from linear motion origin in which acceleration is dead." },
	FIELD_EXPLANATION("Linear Motion", 
		"0 - means do nothing\n"
		"CENTER: motion towards marker position \n"
		"AXIS: motion towards marker axis, such that object is on the axis\n"
		"DIRECTION: motion along marker direction"),
	{ _field_real, "center acc" },
	{ _field_real, "center max vel" },
	{ _field_real, "axis acc" },
	{ _field_real, "axis max vel" },
	{ _field_real, "direction acc" },
	{ _field_real, "direction max vel" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("Angular Motion", 
		"0 - means do nothing\n"
		"ALIGNMENT: algin objects in the phantom with the marker\n"
		"SPIN: spin the object about the marker axis"),
	FIELD_EXPLANATION("ANGULAR ACC NOT YET IMPLEMENTED", ""),
	{ _field_real, "alignment acc" },
	{ _field_real, "alignment max vel" },
	{ _field_real, "spin acc" },
	{ _field_real, "spin max vel" },
	FIELD_TERMINATOR
};

static tag_field phantom_type_fields[] =
{
	{ _field_long_flags, "flags", &phantom_type_flags },
	{ _field_char_enum, "minimum size", &rigid_body_size_enum },
	{ _field_char_enum, "maximum size", &rigid_body_size_enum },
	FIELD_PAD(2),
	{ _field_string_id, "marker name#you don't need this if you're just generating effects.  If empty it defaults to the up of the object" },
	{ _field_string_id, "alignment marker name#you don't need this if you're just generating effects.  If empty it defaults to \"marker name\"" },
	FIELD_EXPLANATION("Linear Motion", 
		"0 - means do nothing\n"
		"CENTER: motion towards marker position \n"
		"AXIS: motion towards marker axis, such that object is on the axis\n"
		"DIRECTION: motion along marker direction"),
	FIELD_PAD(8),
	{ _field_real, "hookes law e#0 if you don't want this to behave like spring.  1 is a good starting point if you do." },
	{ _field_real, "linear dead radius#radius from linear motion origin in which acceleration is dead." },
	{ _field_real, "center acc" },
	{ _field_real, "center max vel" },
	{ _field_real, "axis acc" },
	{ _field_real, "axis max vel" },
	{ _field_real, "direction acc" },
	{ _field_real, "direction max vel" },
	FIELD_PAD(28),
	FIELD_EXPLANATION("Angular Motion", 
		"0 - means do nothing\n"
		"ALIGNMENT: algin objects in the phantom with the marker\n"
		"SPIN: spin the object about the marker axis"),
	{ _field_real, "alignment hookes law e#0 if you don't want this to behave like spring.  1 is a good starting point if you do." },
	{ _field_real, "alignment acc" },
	{ _field_real, "alignment max vel" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

static tag_field_set phantom_types_block_field_sets[] =
{
	TAG_FIELD_SET(phantom_type_fields_v0, 1, phantom_type_convert_v0, sizeof(s_physics_model_phantom_type_v0)),
	TAG_FIELD_SET(phantom_type_fields, 2, NULL, sizeof(s_physics_model_phantom_type))
};

static TAG_BLOCK_WITH_FIELD_SETS(phantom_types_block, "phantom_types_block", k_maximum_phantom_types_per_physics_model, phantom_types_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(phantoms_block, k_maximum_phantoms_per_physics_model, sizeof(s_physics_model_phantom), NULL, NULL, NULL)
{
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_FLAGS(material_flags, NUMBER_OF_PHYSICS_MODEL_MATERIAL_FLAGS)
{
	"does not collide with fixed bodies"
};

TAG_BLOCK(materials_block, k_maximum_materials_per_physics_model, sizeof(s_physics_model_material), NULL, material_format, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_string_id, "global material name", &g_material_string_editor, 'sted' },
	{ _field_short_block_index, "phantom type", &phantom_types_block },
	{ _field_word_flags, "flags", &material_flags },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_ALIGNED(spheres_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_sphere), 4, NULL, NULL, NULL)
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
	{ _field_short_block_index, "phantom*", &phantoms_block },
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

TAG_BLOCK_ALIGNED(multi_spheres_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_multi_sphere), 4, NULL, NULL, NULL)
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
	{ _field_short_block_index, "phantom*", &phantoms_block },
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	{ _field_long_integer, "num spheres*" },
	{ _field_array_start, "four vectors storage*", (void *)8 },
	{ _field_real_vector3d, "sphere*" },
	FIELD_SKIP(4),
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_ALIGNED(pills_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_pill), 4, NULL, NULL, NULL)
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
	{ _field_short_block_index, "phantom*", &phantoms_block },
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
	{ _field_short_block_index, "phantom*", &phantoms_block },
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
	{ _field_short_block_index, "phantom*", &phantoms_block },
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
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(polyhedra_block, k_maximum_shapes_per_physics_model, sizeof(s_physics_model_polyhedron), 4, NULL, NULL, polyhedron_delete_element)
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
	{ _field_short_block_index, "phantom*", &phantoms_block },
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
	{ _field_long_integer, "num vertices*" },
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
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_ALIGNED(polyhedron_four_vectors_block, k_maximum_four_vectors_per_physics_model, 3*sizeof(hkVector4), 4, NULL, NULL, NULL)
{
	{ _field_real_vector3d, "four vectors x*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "four vectors y*" },
	FIELD_SKIP(4),
	{ _field_real_vector3d, "four vectors z*" },
	FIELD_SKIP(4),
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

TAG_BLOCK(lists_block, k_maximum_rigid_bodies_per_physics_model, sizeof(s_physics_model_list), NULL, NULL, NULL)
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
	{ _field_long_integer, "collision filter*" },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_BLOCK(list_shapes_block, k_maximum_list_shapes_per_physics_model, sizeof(hkListShape::ChildInfo), NULL, NULL, NULL)
{
	{ _field_enum, "shape type*", &physics_shape_type_enum },
	{ _field_short_block_index_custom_search, "shape*", &shape_search },
	{ _field_long_integer, "collision filter*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(mopps_block, k_maximum_rigid_bodies_per_physics_model, sizeof(s_physics_model_mopp), NULL, NULL, NULL)
{
	FIELD_SKIP(4),
	{ _field_short_integer, "size*" },
	{ _field_short_integer, "count*" },
	FIELD_SKIP(4),
	FIELD_PAD(2),
	{ _field_short_block_index, "list*", &lists_block },
	{ _field_long_integer, "code offset" },
	FIELD_TERMINATOR
};

TAG_STRUCT_HEADERLESS(static, constraint_bodies_struct, 'csbs', "constraint bodies", sizeof(s_physics_model_constraint_bodies), sizeof(s_physics_model_constraint_bodies))
{
	{ _field_string_id, "name^*" },
	{ _field_short_block_index, "node a*", &nodes_block },
	{ _field_short_block_index, "node b*", &nodes_block },
	{ _field_real, "a scale*" },
	{ _field_real_vector3d, "a forward*" },
	{ _field_real_vector3d, "a left*" },
	{ _field_real_vector3d, "a up*" },
	{ _field_real_point3d, "a position*" },
	{ _field_real, "b scale*" },
	{ _field_real_vector3d, "b forward*" },
	{ _field_real_vector3d, "b left*" },
	{ _field_real_vector3d, "b up*" },
	{ _field_real_point3d, "b position*" },
	{ _field_short_block_index, "edge index*", &physics_model_node_constraint_edge_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(mopp_codes_data, 0, 4, k_maximum_mopp_codes_size, mopp_code_data_byte_swap, NULL);

TAG_BLOCK(hinge_constraints_block, k_maximum_constraints_per_physics_model, sizeof(s_physics_model_hinge_constraint), NULL, NULL, NULL)
{
	{ _field_struct, "constraint bodies*", &constraint_bodies_struct },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(limited_hinge_constraints_block, k_maximum_constraints_per_physics_model, sizeof(s_physics_model_limited_hinge_constraint), NULL, NULL, NULL)
{
	{ _field_struct, "constraint bodies*", &constraint_bodies_struct },
	FIELD_PAD(4),
	{ _field_real, "limit friction*" },
	{ _field_real, "limit min angle*" },
	{ _field_real, "limit max angle*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(ragdoll_constraints_block, k_maximum_constraints_per_physics_model, sizeof(s_physics_model_ragdoll_constraint), NULL, NULL, NULL)
{
	{ _field_struct, "constraint bodies*", &constraint_bodies_struct },
	FIELD_PAD(4),
	{ _field_real, "min twist*" },
	{ _field_real, "max twist*" },
	{ _field_real, "min cone*" },
	{ _field_real, "max cone*" },
	{ _field_real, "min plane*" },
	{ _field_real, "max plane*" },
	{ _field_real, "max friciton torque*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(ball_and_socket_constraints_block, k_maximum_constraints_per_physics_model, sizeof(s_physics_model_ball_and_socket_constraint), NULL, NULL, NULL)
{
	{ _field_struct, "constraint bodies*", &constraint_bodies_struct },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(stiff_spring_constraints_block, k_maximum_constraints_per_physics_model, sizeof(s_physics_model_stiff_spring_constraint), NULL, NULL, NULL)
{
	{ _field_struct, "constraint bodies*", &constraint_bodies_struct },
	FIELD_PAD(4),
	{ _field_real, "spring_length*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(prismatic_constraints_block, k_maximum_constraints_per_physics_model, sizeof(s_physics_model_prismatic_constraint), NULL, NULL, NULL)
{
	{ _field_struct, "constraint bodies*", &constraint_bodies_struct },
	FIELD_PAD(4),
	{ _field_real, "min_limit*" },
	{ _field_real, "max_limit*" },
	{ _field_real, "max_friction_force*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(point_to_path_curve_point_block, 1024, sizeof(s_physics_model_point_to_path_curve_point), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_real, "t value*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(point_to_path_curve_block, k_maximum_rigid_bodies_per_physics_model, sizeof(s_physics_model_point_to_path_curve), NULL, NULL, NULL)
{
	{ _field_string_id, "name^*" },
	{ _field_short_block_index, "node index*", &nodes_block },
	FIELD_PAD(2),
	{ _field_block, "points*", &point_to_path_curve_point_block },
	FIELD_TERMINATOR
};

static tag_field physics_model_tags_v1[] =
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

static tag_field physics_model_tags_v2[] =
{
	{ _field_long_flags, "flags", &physics_model_flags },
	{ _field_real, "mass" },
	{ _field_real, "low freq. deactivation scale#0 is default (1). LESS than 1 deactivates less aggressively. GREATER than 1 is more agressive." },
	{ _field_real, "high freq. deactivation scale#0 is default (1). LESS than 1 deactivates less aggressively. GREATER than 1 is more agressive." },
	FIELD_PAD(24),
	{ _field_block, "phantom types", &phantom_types_block },
	{ _field_block, "node edges*", &physics_model_node_constraint_edge_block },
	{ _field_block, "rigid bodies*", &rigid_bodies_block },
	{ _field_block, "materials*", &materials_block },
	{ _field_block, "spheres*", &spheres_block },
	{ _field_block, "multi spheres*", &multi_spheres_block },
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
	{ _field_block, "point to path curves*", &point_to_path_curve_block },
	{ _field_block, "limited hinge constraints*", &limited_hinge_constraints_block },
	{ _field_block, "ball and socket constraints*", &ball_and_socket_constraints_block },
	{ _field_block, "stiff spring constraints*", &stiff_spring_constraints_block },
	{ _field_block, "prismatic constraints*", &prismatic_constraints_block },
	{ _field_block, "phantoms*", &phantoms_block },
	FIELD_TERMINATOR
};

static tag_field_set physics_model_block_field_sets[] =
{
	TAG_FIELD_SET(physics_model_tags_v1, 0, physics_model_convert_v0, sizeof(struct s_physics_model_definition_v1)),
	TAG_FIELD_SET(physics_model_tags_v2, 1, physics_model_convert_v1, sizeof(struct s_physics_model_definition)),
	TAG_FIELD_SET(physics_model_tags_v2, 2, NULL, sizeof(struct s_physics_model_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(physics_model_block, "physics_model", 1, physics_model_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(physics_model, PHYSICS_MODEL_DEFINITION_TAG, 2, FLAG(_tag_group_can_be_reloaded_bit), NONE, physics_model_postprocess, physics_model_block);

static tag_block_definition const *constraint_block_definitions[k_constaint_type_count] =
{
	&hinge_constraints_block,
	&ragdoll_constraints_block,
	&limited_hinge_constraints_block,
	&ball_and_socket_constraints_block,
	&stiff_spring_constraints_block,
	&prismatic_constraints_block
};
#endif // TAG_BUILD

/* ---------- public code */

#ifdef TAG_BUILD
/* The star is for an edge that starts out rigid. */
static wchar_t *node_constraint_edge_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);
	s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, element_index, s_physics_model_node_constraint_edge);
	char node_a_name[1024] = "parent";
	char node_b_name[1024] = "parent";

	if (edge->node_index_a != NONE)
	{
		s_physics_model_node *node_a = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, edge->node_index_a, s_physics_model_node);

		csnzprintf(node_a_name, sizeof(node_a_name), sizeof(node_a_name), "%s", string_id_get_string_const(node_a->name));
	}
	if (edge->node_index_b != NONE)
	{
		s_physics_model_node *node_b = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, edge->node_index_b, s_physics_model_node);

		csnzprintf(node_b_name, sizeof(node_b_name), sizeof(node_b_name), "%s", string_id_get_string_const(node_b->name));
	}

	bool rigid = edge->constraint_references.count == 0;
	for (long constraint_index = 0; constraint_index < edge->constraint_references.count; constraint_index++)
	{
		s_physics_model_node_constraint_edge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, constraint_index, s_physics_model_node_constraint_edge_constraint);

		rigid |= TEST_BIT(constraint->flags, _physics_model_rigid_body_constraint_edge_constraint_is_rigid_bit);
	}

	csnzprintf(string, string_size, L"%s%s:%s", c_string_converter(rigid ? "*" : " ").get_wide(), c_string_converter(node_a_name).get_wide(), c_string_converter(node_b_name).get_wide());

	return string;
}

/* The field before the index is the type of the constraint: together they are a reference. */
static tag_block *constraint_resolve_block_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);
	s_physics_model_constraint_reference const *reference = (s_physics_model_constraint_reference const *)parent_element_address;
	long tag_block_element_size;

	return physics_model_constraint_reference_get_tag_block(physics_model, reference, &tag_block_element_size);
}

static bool constraint_block_definition_can_match_field(tag_field const *field, tag_block_definition const *block_definition)
{
	bool result = false;

	for (long constraint_type = 0; constraint_type < NUMBEROF(constraint_block_definitions); constraint_type++)
	{
		if (constraint_block_definitions[constraint_type] == block_definition)
		{
			result = true;
			break;
		}
	}

	return result;
}

static bool rigid_body_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 339, old_count==new_count);
	match_assert(THIS_FILE, 340, version == 0);
	match_assert(THIS_FILE, 341, old_element_size == sizeof(struct s_physics_model_rigid_body_v1));
	match_assert(THIS_FILE, 342, new_element_size == sizeof(struct s_physics_model_rigid_body));

	s_physics_model_rigid_body_v1 const *old_rigid_body = (s_physics_model_rigid_body_v1 const *)old_elements;
	s_physics_model_rigid_body *new_rigid_body = (s_physics_model_rigid_body *)new_elements;

	new_rigid_body->node_index = old_rigid_body->node_index;
	new_rigid_body->region_index = old_rigid_body->region_index;
	new_rigid_body->permutation_index = old_rigid_body->permutation_index;
	new_rigid_body->flags = old_rigid_body->flags;
	new_rigid_body->motion_type = old_rigid_body->motion_type;
	new_rigid_body->linear_damping = old_rigid_body->linear_damping;
	new_rigid_body->linear_damping = old_rigid_body->linear_damping;
	new_rigid_body->shape = old_rigid_body->shape;
	new_rigid_body->mass = old_rigid_body->mass;
	new_rigid_body->center_of_mass = old_rigid_body->center_of_mass;
	new_rigid_body->inertia_tensor = old_rigid_body->inertia_tensor;
	new_rigid_body->center_of_mass_offset = old_rigid_body->center_of_mass_offset;

	return true;
}

static bool phantom_type_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_physics_model_phantom_type_v0 const *old_phantom_type = (s_physics_model_phantom_type_v0 const *)old_elements;
	s_physics_model_phantom_type *new_phantom_type = (s_physics_model_phantom_type *)new_elements;

	match_assert(THIS_FILE, 550, version==0);
	match_assert(THIS_FILE, 551, old_fields==phantom_type_fields_v0);
	match_assert(THIS_FILE, 552, old_element_size==sizeof(s_physics_model_phantom_type_v0));
	match_assert(THIS_FILE, 553, new_fields==phantom_type_fields);
	match_assert(THIS_FILE, 554, new_element_size==sizeof(s_physics_model_phantom_type));
	match_assert(THIS_FILE, 555, old_count==new_count);

	SET_BIT(new_phantom_type->flags, _physics_model_phantom_flag_generates_effects_bit, TEST_BIT(old_phantom_type->flags, 0));
	SET_BIT(new_phantom_type->flags, _physics_model_phantom_flag_treat_accelerations_as_forces_bit, TEST_BIT(old_phantom_type->flags, 1));
	SET_BIT(new_phantom_type->flags, _physics_model_phantom_flag_negates_gravity_bit, TEST_BIT(old_phantom_type->flags, 2));
	SET_BIT(new_phantom_type->flags, _physics_model_phantom_flag_ignores_players_bit, TEST_BIT(old_phantom_type->flags, 3));
	SET_BIT(new_phantom_type->flags, _physics_model_phantom_flag_ignores_first_object_type_bit, TEST_BIT(old_phantom_type->flags, 4));
	new_phantom_type->minimum_physics_size = old_phantom_type->minimum_physics_size;
	new_phantom_type->maximum_physics_size = old_phantom_type->maximum_physics_size;
	new_phantom_type->marker_name = old_phantom_type->marker_name;
	new_phantom_type->alignment_marker_name = old_phantom_type->alignment_marker_name;
	new_phantom_type->linear_acceleration_dead_radius = old_phantom_type->linear_acceleration_dead_radius;
	new_phantom_type->acceleration_towards_center = old_phantom_type->acceleration_towards_center;
	new_phantom_type->maximum_velocity_towards_center = old_phantom_type->maximum_velocity_towards_center;
	new_phantom_type->acceleration_towards_axis = old_phantom_type->acceleration_towards_axis;
	new_phantom_type->maximum_velocity_towards_axis = old_phantom_type->maximum_velocity_towards_axis;
	new_phantom_type->acceleration_towards_direction = old_phantom_type->acceleration_towards_direction;
	new_phantom_type->maximum_velocity_towards_direction = old_phantom_type->maximum_velocity_towards_direction;
	new_phantom_type->alignment_angular_acceleration = old_phantom_type->alignment_angular_acceleration;
	new_phantom_type->maximum_alignment_angular_velocity = old_phantom_type->maximum_alignment_angular_velocity;

	return true;
}

static void polyhedron_delete_element(tag_block *block, long element_index)
{
}

static bool physics_model_convert_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 1009, old_count==new_count);
	match_vassert(THIS_FILE, 1010, old_count==1, "tag_groups can't have more than one instance");
	match_assert(THIS_FILE, 1011, version == 0);
	match_assert(THIS_FILE, 1012, old_element_size == sizeof(struct s_physics_model_definition_v1));
	match_assert(THIS_FILE, 1013, new_element_size == sizeof(struct s_physics_model_definition));

	s_physics_model_definition_v1 *old_definition = (s_physics_model_definition_v1 *)old_elements;
	s_physics_model_definition *new_definition = (s_physics_model_definition *)new_elements;

	new_definition->flags = old_definition->flags;
	new_definition->mass = old_definition->mass;
	csmemcpy(&new_definition->rigid_bodies, &old_definition->rigid_bodies, sizeof(tag_block));
	csmemcpy(&new_definition->materials, &old_definition->materials, sizeof(tag_block));
	csmemcpy(&new_definition->spheres, &old_definition->spheres, sizeof(tag_block));
	csmemcpy(&new_definition->pills, &old_definition->pills, sizeof(tag_block));
	csmemcpy(&new_definition->boxes, &old_definition->boxes, sizeof(tag_block));
	csmemcpy(&new_definition->triangles, &old_definition->triangles, sizeof(tag_block));
	csmemcpy(&new_definition->polyhedra, &old_definition->polyhedra, sizeof(tag_block));
	csmemcpy(&new_definition->polyhedron_vertices, &old_definition->polyhedron_vertices, sizeof(tag_block));
	csmemcpy(&new_definition->polyhedron_planes, &old_definition->polyhedron_planes, sizeof(tag_block));
	csmemcpy(&new_definition->mass_distributions, &old_definition->mass_distributions, sizeof(tag_block));
	csmemcpy(&new_definition->lists, &old_definition->lists, sizeof(tag_block));
	csmemcpy(&new_definition->list_shapes, &old_definition->list_shapes, sizeof(tag_block));
	csmemcpy(&new_definition->mopps, &old_definition->mopps, sizeof(tag_block));
	reassign_tag_data_and_memory(&new_definition->mopp_codes, &old_definition->mopp_codes);
	csmemcpy(&new_definition->hinge_constraints, &old_definition->hinge_constraints, sizeof(tag_block));
	csmemcpy(&new_definition->ragdoll_constraints, &old_definition->ragdoll_constraints, sizeof(tag_block));
	csmemcpy(&new_definition->regions, &old_definition->regions, sizeof(tag_block));
	csmemcpy(&new_definition->nodes, &old_definition->nodes, sizeof(tag_block));
	csmemcpy(&new_definition->import_info, &old_definition->import_info, sizeof(tag_block));
	csmemcpy(&new_definition->errors, &old_definition->errors, sizeof(tag_block));

	for (long rigid_body_index = 0; rigid_body_index < new_definition->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&new_definition->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
		short shape_type = (short)(long)rigid_body->shape;
		short shape_index = (short)((long)rigid_body->shape >> SHORT_BITS);

		match_assert(THIS_FILE, 1052, IN_RANGE(shape_type, 0, k_physics_shape_type_count_V1 - 1));
		if (shape_type >= _physics_shape_type_list_V1)
		{
			shape_type = shape_type - _physics_shape_type_list_V1;
			shape_type = shape_type + _physics_shape_type_list;
		}
		rigid_body->shape = shape_pointer_from_type_and_index(shape_type, shape_index);
	}

	return true;
}

/* The constraints and edges of version 1 had indices of rigid bodies where the current ones have nodes. */
static bool physics_model_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 1077, old_count==new_count);
	match_vassert(THIS_FILE, 1078, old_count==1, "tag_groups can't have more than one instance");
	match_assert(THIS_FILE, 1079, version == 1);
	match_assert(THIS_FILE, 1080, old_element_size == sizeof(struct s_physics_model_definition));
	match_assert(THIS_FILE, 1081, new_element_size == sizeof(struct s_physics_model_definition));

	s_physics_model_definition *old_definition = (s_physics_model_definition *)old_elements;
	s_physics_model_definition *new_definition = (s_physics_model_definition *)new_elements;

	csmemcpy(new_definition, old_definition, sizeof(struct s_physics_model_definition));

	s_physics_model_constraint_bodies *constraint_bodies = NULL;

	for (c_physics_model_constraint_bodies_iterator iterator(new_definition); (constraint_bodies = iterator.get()) != NULL; iterator.next())
	{
		long rigid_body_index_a = constraint_bodies->node_index_a;
		long rigid_body_index_b = constraint_bodies->node_index_b;

		if (rigid_body_index_a != NONE && IN_RANGE(rigid_body_index_a, 0, new_definition->rigid_bodies.count - 1))
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&new_definition->rigid_bodies, rigid_body_index_a, s_physics_model_rigid_body);

			constraint_bodies->node_index_a = rigid_body->node_index;
			constraint_bodies->node_index_a = new_definition->nodes.count == 0 ? NONE : PIN(constraint_bodies->node_index_a, 0, new_definition->nodes.count - 1);
		}
		else
		{
			constraint_bodies->node_index_a = NONE;
		}

		if (rigid_body_index_b != NONE && IN_RANGE(rigid_body_index_b, 0, new_definition->rigid_bodies.count - 1))
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&new_definition->rigid_bodies, rigid_body_index_b, s_physics_model_rigid_body);

			constraint_bodies->node_index_b = rigid_body->node_index;
			constraint_bodies->node_index_b = new_definition->nodes.count == 0 ? NONE : PIN(constraint_bodies->node_index_b, 0, new_definition->nodes.count - 1);
		}
		else
		{
			constraint_bodies->node_index_b = NONE;
		}
	}

	for (long edge_index = 0; edge_index < new_definition->node_constraint_edges.count; edge_index++)
	{
		s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&new_definition->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);
		long rigid_body_index_a = edge->node_index_a;
		long rigid_body_index_b = edge->node_index_b;

		if (rigid_body_index_a != NONE && IN_RANGE(rigid_body_index_a, 0, new_definition->rigid_bodies.count - 1))
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&new_definition->rigid_bodies, rigid_body_index_a, s_physics_model_rigid_body);

			edge->node_index_a = rigid_body->node_index;
			edge->node_index_a = new_definition->nodes.count == 0 ? NONE : PIN(edge->node_index_a, 0, new_definition->nodes.count - 1);
		}
		else
		{
			edge->node_index_a = NONE;
		}

		if (rigid_body_index_b != NONE && IN_RANGE(rigid_body_index_b, 0, new_definition->rigid_bodies.count - 1))
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&new_definition->rigid_bodies, rigid_body_index_b, s_physics_model_rigid_body);

			edge->node_index_b = rigid_body->node_index;
			edge->node_index_b = new_definition->nodes.count == 0 ? NONE : PIN(edge->node_index_b, 0, new_definition->nodes.count - 1);
		}
		else
		{
			edge->node_index_b = NONE;
		}
	}

	return true;
}

static bool physics_model_postprocess(long tag_index, bool for_editing)
{
	bool result = true;
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);

	physics_model->high_frequency_deactivator_scale = !valid_real(physics_model->high_frequency_deactivator_scale) || physics_model->high_frequency_deactivator_scale < 0.0001f ? 0.0f : physics_model->high_frequency_deactivator_scale;
	physics_model->low_frequency_deactivator_scale = !valid_real(physics_model->low_frequency_deactivator_scale) || physics_model->low_frequency_deactivator_scale < 0.0001f ? 0.0f : physics_model->low_frequency_deactivator_scale;

	if (!for_editing)
	{
		physics_model_fixup(tag_index, false);
		physics_model_compute_physics_properties(tag_index);
		physics_model_postprocess_phantoms(tag_index);
		physics_model_postprocess_primitive_flags(tag_index);

		physics_model->high_frequency_deactivator_scale = physics_model->high_frequency_deactivator_scale <= 0.0f ? 1.0f : physics_model->high_frequency_deactivator_scale;
		physics_model->low_frequency_deactivator_scale = physics_model->low_frequency_deactivator_scale <= 0.0f ? 1.0f : physics_model->low_frequency_deactivator_scale;

		tag_block_resize(&physics_model->mass_distributions, 0);
		tag_block_resize(&physics_model->import_info, 0);

		for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

			if (rigid_body->rigid_body_size == _rigid_body_size_default)
			{
				rigid_body->rigid_body_size = _rigid_body_size_tiny;
				if (rigid_body->bounding_sphere_radius >= k_rigid_body_small_minimum_radius)
				{
					rigid_body->rigid_body_size = _rigid_body_size_small;
				}
				if (rigid_body->bounding_sphere_radius >= k_rigid_body_medium_minimum_radius)
				{
					rigid_body->rigid_body_size = _rigid_body_size_medium;
				}
				if (rigid_body->bounding_sphere_radius >= k_rigid_body_large_minimum_radius)
				{
					rigid_body->rigid_body_size = _rigid_body_size_large;
				}
				if (rigid_body->bounding_sphere_radius >= k_rigid_body_huge_minimum_radius)
				{
					rigid_body->rigid_body_size = _rigid_body_size_huge;
				}
				if (rigid_body->bounding_sphere_radius >= k_rigid_body_extra_huge_minimum_radius)
				{
					rigid_body->rigid_body_size = _rigid_body_size_extra_huge;
				}
			}

			rigid_body->linear_damping = rigid_body->linear_damping == 0.0f ? 0.0f : PIN(rigid_body->linear_damping, 0.0f, 10.0f);
			rigid_body->angular_damping = rigid_body->angular_damping == 0.0f ? 0.05f : PIN(rigid_body->angular_damping, 0.0f, 10.0f);
			rigid_body->bounding_sphere_pad = FLOOR(rigid_body->bounding_sphere_pad, 0.0f);
		}
	}

	if (result)
	{
		physics_model_postprocess_node_constraint_edges(tag_index, for_editing);
	}

	return result;
}

static void physics_model_postprocess_primitive_flags(long physics_model_definition_index)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);

	for (long shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
	{
		tag_block *primitives = physics_model_get_primitives(physics_model, (short)shape_type);

		for (long primitive_index = 0; primitive_index < primitives->count; primitive_index++)
		{
			s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);

			primitive->flags = 0;
			if (primitive->material_index != NONE)
			{
				s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, primitive->material_index, s_physics_model_material);

				primitive->flags = material->flags;
			}
		}
	}
}

static void physics_model_postprocess_node_constraint_edges(long physics_model_definition_index, bool for_editing)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);
	s_physics_model_constraint_bodies *constraint_bodies = NULL;

	for (c_physics_model_constraint_bodies_iterator iterator(physics_model_definition_index); (constraint_bodies = iterator.get()) != NULL; iterator.next())
	{
		constraint_bodies->node_edge_index = NONE;

		for (long edge_index = 0; edge_index < physics_model->node_constraint_edges.count; edge_index++)
		{
			s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);

			for (long constraint_index = 0; constraint_index < edge->constraint_references.count; constraint_index++)
			{
				s_physics_model_node_constraint_edge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, constraint_index, s_physics_model_node_constraint_edge_constraint);

				if (constraint->constraint_reference.constraint_type == iterator.get_constraint_type() &&
					constraint->constraint_reference.constraint_type_index == iterator.get_constraint_type_index())
				{
					constraint_bodies->node_edge_index = (short)edge_index;
				}
			}
		}
	}

	if (!for_editing)
	{
		physics_model_postprocess_node_constraint_edge_materials(physics_model_definition_index);
	}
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
			global_material = global_name_get_material(material->local_name);
		}
		if (!global_material)
		{
			global_material = global_get_material(k_global_material_type_default);
			error(_error_category_objects, _error_silent, "### WARNING physics model '%s' couldn't resolve material '%s' ('%s'), using default material", tag_get_name(physics_model_definition_index), string_id_get_string_const(material->local_name), string_id_get_string_const(material->global_name));
		}
		match_assert(THIS_FILE, 1290, global_material);

		material_physics_properties[material_index] = &global_material->physics_properties;
	}

	for (long shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
	{
		tag_block *primitives = physics_model_get_primitives(physics_model, (short)shape_type);

		for (long primitive_index = 0; primitive_index < primitives->count; primitive_index++)
		{
			s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);
			s_material_physics_properties const *properties = material_physics_properties[primitive->material_index];

			primitive->material_type = k_global_material_type_default;
			if (primitive->material_index != NONE)
			{
				s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, primitive->material_index, s_physics_model_material);
				c_global_material_type global_material_type = k_global_material_type_invalid;

				if (material->global_name != _string_id_empty_string)
				{
					global_material_type = global_material_name_resolve(material->global_name);
				}
				if (!global_material_type.valid())
				{
					global_material_type = global_material_name_resolve(material->local_name);
				}
				if (global_material_type.valid())
				{
					primitive->material_type = global_material_type;
				}
			}

			match_assert(THIS_FILE, 1330, primitive->material_index>=0 && primitive->material_index<physics_model->materials.count);
			match_assert(THIS_FILE, 1331, properties->density>0.0f);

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

			match_assert(THIS_FILE, 1348, primitive->relative_mass_scale>0.0f);
			match_assert(THIS_FILE, 1349, primitive->friction>0.0f);
			match_assert(THIS_FILE, 1350, primitive->restitution>0.0f);
			match_assert(THIS_FILE, 1351, primitive->volume>0.0f);

			primitive->mass = properties->density * primitive->volume * primitive->relative_mass_scale;
			match_assert(THIS_FILE, 1354, primitive->mass>0.0f);

			total_mass += primitive->mass;
		}
	}

	if (physics_model->mass <= 0.0f)
	{
		physics_model->mass = total_mass;
	}
	physics_model->mass = havok_compute_runtime_mass_from_definition_mass(physics_model->mass);

	if (total_mass > 0.0f)
	{
		real mass_scale = physics_model->mass / total_mass;

		for (long shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
		{
			tag_block *primitives = physics_model_get_primitives(physics_model, (short)shape_type);

			for (long primitive_index = 0; primitive_index < primitives->count; primitive_index++)
			{
				s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);

				primitive->mass = primitive->mass * mass_scale;
			}
		}
	}

	for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
		bool has_phantom = false;
		hkVector4 center_of_mass_offset;

		if (rigid_body->inertia_tensor_scale <= 0.0f)
		{
			rigid_body->inertia_tensor_scale = 1.0f;
		}

		physics_model_compute_mass_distribution(physics_model, rigid_body->shape, rigid_body->mass, rigid_body->center_of_mass, rigid_body->inertia_tensor, &has_phantom);
		hkVector4_from_real_vector3d(&center_of_mass_offset, &rigid_body->center_of_mass_offset);
		rigid_body->center_of_mass.add4(center_of_mass_offset);
		SET_BIT(rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit, has_phantom);

		for (long row = 0; row < 3; row++)
		{
			for (long column = 0; column < 3; column++)
			{
				rigid_body->inertia_tensor(row, column) *= rigid_body->inertia_tensor_scale;
			}
		}
	}
}

static void physics_model_compute_mass_distribution(s_physics_model_definition *physics_model, hkShape const *shape, hkReal &mass, hkVector4 &center_of_mass, hkMatrix3 &inertia_tensor, bool *has_phantom)
{
	switch (shape->getType())
	{
	case HK_SHAPE_SPHERE:
	case HK_SHAPE_CAPSULE:
	case HK_SHAPE_BOX:
	case HK_SHAPE_TRIANGLE:
	case HK_SHAPE_CONVEX_VERTICES:
	case HK_SHAPE_MULTI_SPHERE:
		{
			s_physics_model_primitive const *primitive = hkShape_get_primitive(shape);
			s_physics_model_material const *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, primitive->material_index, s_physics_model_material);
			s_physics_model_mass_distribution const *mass_distribution = TAG_BLOCK_GET_ELEMENT(&physics_model->mass_distributions, primitive->mass_distribution_index, s_physics_model_mass_distribution);

			mass = primitive->mass;
			center_of_mass = mass_distribution->center_of_mass;
			inertia_tensor.getColumn(0).setMul4(mass, mass_distribution->inertia_tensor.getColumn(0));
			inertia_tensor.getColumn(1).setMul4(mass, mass_distribution->inertia_tensor.getColumn(1));
			inertia_tensor.getColumn(2).setMul4(mass, mass_distribution->inertia_tensor.getColumn(2));

			if (physics_model->phantom_types.count > 0 && IN_RANGE(material->phantom_type_block_index, 0, physics_model->phantom_types.count - 1))
			{
				*has_phantom = true;
			}
		}
		break;
	case HK_SHAPE_TRANSFORM:
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);

			physics_model_compute_mass_distribution(physics_model, transform_shape->getChildShape(), mass, center_of_mass, inertia_tensor, has_phantom);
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
				hkReal new_mass;
				hkVector4 new_center_of_mass;
				hkVector4 shift;
				hkVector4 child_shift;

				physics_model_compute_mass_distribution(physics_model, list_shape->getChildShape(child_shape_index), child_mass, child_center_of_mass, child_inertia_tensor, has_phantom);

				new_mass = mass + child_mass;

				if (child_mass > 0.0f)
				{
					new_center_of_mass.setMul4(mass / new_mass, center_of_mass);
					new_center_of_mass.addMul4(child_mass / new_mass, child_center_of_mass);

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
	case HK_SHAPE_MOPP:
		{
			hkBvTreeShape const *bv_tree_shape = static_cast<hkBvTreeShape const *>(shape);

			physics_model_compute_mass_distribution(physics_model, bv_tree_shape->getShapeCollection(), mass, center_of_mass, inertia_tensor, has_phantom);
		}
		break;
	default:
		match_halt(THIS_FILE, 1518);
		break;
	}
}

/* The material of an end of an edge is the best one of the first rigid body of its node. */
static string_id physics_model_get_node_material_name(long physics_model_definition_index, long node_index)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);
	string_id material_name = _string_id_empty_string;

	for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

		if (rigid_body->node_index == node_index)
		{
			c_global_material_type material_type;

			material_name = physics_model_compute_best_material_rigid_body(physics_model_definition_index, rigid_body_index, &material_type);
			break;
		}
	}

	return material_name;
}

static void physics_model_postprocess_node_constraint_edge_materials(long physics_model_definition_index)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);

	for (long edge_index = 0; edge_index < physics_model->node_constraint_edges.count; edge_index++)
	{
		s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);

		if (edge->constraint_references.count > 0)
		{
			s_physics_model_node_constraint_edge_constraint *constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, 0, s_physics_model_node_constraint_edge_constraint);
			s_physics_model_constraint_reference *constraint_reference = &constraint->constraint_reference;
			s_physics_model_constraint_bodies *constraint_bodies = physics_model_constraint_reference_get_constraint_bodies(physics_model, constraint_reference);

			if (constraint_bodies->node_index_a != NONE && edge->material_name_a == _string_id_empty_string)
			{
				edge->material_name_a = physics_model_get_node_material_name(physics_model_definition_index, constraint_bodies->node_index_a);
			}
			if (edge->node_index_b != NONE && edge->material_name_b == _string_id_empty_string)
			{
				edge->material_name_b = physics_model_get_node_material_name(physics_model_definition_index, constraint_bodies->node_index_b);
			}

			edge->runtime_material_type_a = c_global_material_type(edge->material_name_a);
			if (edge->runtime_material_type_a == k_global_material_type_invalid)
			{
				edge->runtime_material_type_a = k_global_material_type_default;
			}

			if (edge->node_index_b == NONE)
			{
				if (edge->material_name_b == _string_id_empty_string)
				{
					edge->runtime_material_type_b = edge->runtime_material_type_a;
				}
				else
				{
					edge->runtime_material_type_b = c_global_material_type(edge->material_name_b);
				}
			}
			else
			{
				edge->runtime_material_type_b = c_global_material_type(edge->material_name_b);
			}
			if (edge->runtime_material_type_b == k_global_material_type_invalid)
			{
				edge->runtime_material_type_b = k_global_material_type_default;
			}
		}
	}
}

/* Every primitive whose material has a phantom type gets a phantom, which takes the place of its shape. */
static void physics_model_postprocess_phantoms(long physics_model_definition_index)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);

	for (long phantom_type_index = 0; phantom_type_index < physics_model->phantom_types.count; phantom_type_index++)
	{
		s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, phantom_type_index, s_physics_model_phantom_type);

		phantom_type->acceleration_towards_center = ABS(phantom_type->acceleration_towards_center) < 0.001f ? 0.0f : phantom_type->acceleration_towards_center;
		phantom_type->maximum_velocity_towards_center = ABS(phantom_type->maximum_velocity_towards_center);
		phantom_type->acceleration_towards_axis = ABS(phantom_type->acceleration_towards_axis) < 0.001f ? 0.0f : phantom_type->acceleration_towards_axis;
		phantom_type->maximum_velocity_towards_axis = ABS(phantom_type->maximum_velocity_towards_axis);
		phantom_type->acceleration_towards_direction = ABS(phantom_type->acceleration_towards_direction) < 0.001f ? 0.0f : phantom_type->acceleration_towards_direction;
		phantom_type->maximum_velocity_towards_direction = ABS(phantom_type->maximum_velocity_towards_direction);
		phantom_type->alignment_angular_acceleration = phantom_type->alignment_angular_acceleration * k_degrees_to_radians;
		phantom_type->alignment_angular_acceleration = ABS(phantom_type->alignment_angular_acceleration) < 0.001f ? 0.0f : phantom_type->alignment_angular_acceleration;
		phantom_type->maximum_alignment_angular_velocity = ABS(phantom_type->maximum_alignment_angular_velocity) * k_degrees_to_radians;

		if (phantom_type->minimum_physics_size == _rigid_body_size_default)
		{
			phantom_type->minimum_physics_size = _rigid_body_size_tiny;
		}
		if (phantom_type->minimum_physics_size > phantom_type->maximum_physics_size)
		{
			phantom_type->minimum_physics_size = phantom_type->maximum_physics_size;
		}
		if (phantom_type->maximum_physics_size == _rigid_body_size_default)
		{
			phantom_type->maximum_physics_size = _rigid_body_size_extra_huge;
		}
	}

	long phantom_shape_count = 0;

	for (long shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
	{
		tag_block *primitives = physics_model_get_primitives(physics_model, (short)shape_type);

		for (long primitive_index = 0; primitive_index < primitives->count; primitive_index++)
		{
			s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);

			primitive->phantom_block_index = NONE;
			if (primitive->material_index != NONE)
			{
				s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, primitive->material_index, s_physics_model_material);

				if (IN_RANGE(material->phantom_type_block_index, 0, physics_model->phantom_types.count - 1))
				{
					primitive->phantom_block_index = (char)phantom_shape_count++;
				}
			}
		}
	}

	if (tag_block_resize(&physics_model->phantoms, phantom_shape_count))
	{
		long phantom_shape_index = 0;

		for (long shape_type = 0; shape_type < k_physics_primitive_shape_type_count; shape_type++)
		{
			tag_block *primitives = physics_model_get_primitives(physics_model, (short)shape_type);

			for (long primitive_index = 0; primitive_index < primitives->count; primitive_index++)
			{
				s_physics_model_primitive *primitive = physics_model_get_primitive(primitives, (short)primitive_index);

				if (primitive->material_index != NONE)
				{
					s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, primitive->material_index, s_physics_model_material);

					if (IN_RANGE(material->phantom_type_block_index, 0, physics_model->phantom_types.count - 1))
					{
						s_physics_model_phantom *phantom;
						c_bv_shape *bv_shape;
						c_phantom_shape *phantom_shape;
						hkShape *shape;

						match_assert(THIS_FILE, 1752, primitive->phantom_block_index==phantom_shape_index);

						phantom = TAG_BLOCK_GET_ELEMENT(&physics_model->phantoms, phantom_shape_index, s_physics_model_phantom);
						bv_shape = &phantom->bv_shape;
						phantom_shape = &phantom->phantom_shape;
						shape = physics_model_get_shape_from_type_and_index(physics_model, (short)shape_type, (short)primitive_index);

						new (phantom_shape) c_phantom_shape(true, (void *)primitive->material_index);
						new (bv_shape) c_bv_shape(true, NULL, shape, phantom_shape);

						for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
						{
							s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

							if (rigid_body->shape == shape)
							{
								rigid_body->shape = bv_shape;
							}
						}

						for (long list_index = 0; list_index < physics_model->lists.count; list_index++)
						{
							c_list_shape *list_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, list_index, c_list_shape);

							for (long child_shape_index = 0; child_shape_index < list_shape->m_childInfo.getSize(); child_shape_index++)
							{
								hkListShape::ChildInfo *child_info = &list_shape->m_childInfo[child_shape_index];

								if (child_info->m_shape == shape)
								{
									child_info->m_shape = bv_shape;
								}
							}
						}

						phantom_shape_index++;
					}
				}
			}
		}

		match_assert(THIS_FILE, 1793, phantom_shape_index==phantom_shape_count);
	}
	else
	{
		error(_error_category_objects, _error_silent, "ERROR ### could not add shape phantoms (exceeded maximum count) to physics_model tag %s", tag_get_name(physics_model_definition_index));
	}
}

tag_block *physics_model_get_primitives(s_physics_model_definition *physics_model, short shape_type)
{
	tag_block *primitives = NULL;

	match_assert(THIS_FILE, 1832, shape_type>=0 && shape_type<k_physics_primitive_shape_type_count);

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
	case _physics_shape_type_multi_sphere:
		primitives = &physics_model->multi_spheres;
		break;
	}

	match_assert(THIS_FILE, 1844, primitives);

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
	return physics_model_get_primitive((tag_block *)primitives, primitive_index);
}

s_physics_model_primitive const *physics_model_get_primitive_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short primitive_index)
{
	return physics_model_get_primitive(physics_model_get_primitives(physics_model, shape_type), primitive_index);
}

char const *physics_shape_type_string(short primitive_type)
{
	match_assert(THIS_FILE, 1867, primitive_type>=0 && primitive_type<k_physics_primitive_shape_type_count);

	return physics_shape_type_enum.strings[primitive_type];
}
#endif // TAG_BUILD

void update_physics_referenced_object_to_minimum_reference_count(hkReferencedObject const *object)
{
	match_assert(THIS_FILE, 1877, object!=NULL);

	object->m_referenceCount = k_minimum_physics_model_shape_reference_count;

#ifndef TAG_BUILD
	match_assert(THIS_FILE, 1881, halo_managed_memory_address(object));
#endif
}

void physics_model_fixup(long physics_model_definition_index, bool vtables_only)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_definition_index);
	match_assert(THIS_FILE, 1890, physics_model);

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
		long vertices_index = 0;
		long planes_index = 0;
		long polyhedron_index;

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
			match_assert(THIS_FILE, 2033, vertices_index==physics_model->polyhedron_vertices.count);
			match_assert(THIS_FILE, 2034, planes_index==physics_model->polyhedron_planes.count);
		}
	}

	{
		long shapes_index = 0;
		long list_index;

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
				match_assert(THIS_FILE, 2057, shapes);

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
			match_assert(THIS_FILE, 2073, shapes_index==physics_model->list_shapes.count);
		}
	}

	{
		long mopp_code_offset = 0;
		long mopp_index;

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
			match_assert(THIS_FILE, 2106, mopp_code_offset==physics_model->mopp_codes.size);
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

	match_assert(THIS_FILE, 2155, VALID_PHYSICS_SHAPE_TYPE(shape_type));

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

	match_assert(THIS_FILE, 2170, shape!=NULL);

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
	match_assert(THIS_FILE, 2183, VALID_PHYSICS_SHAPE_TYPE(shape_type));
	match_assert(THIS_FILE, 2183, shape_index>=0 && shape_index<k_maximum_shapes_per_physics_model);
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
	match_assert(THIS_FILE, 2213, physics_model);

	for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
	{
		s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

		rigid_body->shape = physics_model_breakdown_shape_pointer_hack(physics_model, rigid_body->shape);
	}

	for (long list_index = 0; list_index < physics_model->lists.count; list_index++)
	{
		hkListShape *list_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->lists, list_index, hkListShape);

		for (long child_shape_index = 0; child_shape_index < list_shape->m_childInfo.getSize(); child_shape_index++)
		{
			list_shape->m_childInfo[child_shape_index].m_shape = physics_model_breakdown_shape_pointer_hack(physics_model, list_shape->m_childInfo[child_shape_index].m_shape);
			list_shape->m_childInfo[child_shape_index].m_collisionFilterInfo = 0;
		}
	}

	for (long mopp_index = 0; mopp_index < physics_model->mopps.count; mopp_index++)
	{
		hkMoppBvTreeShape *mopp_shape = TAG_BLOCK_GET_ELEMENT(&physics_model->mopps, mopp_index, hkMoppBvTreeShape);

		mopp_shape->m_shapeCollection = static_cast<hkShapeCollection const *>(physics_model_breakdown_shape_pointer_hack(physics_model, mopp_shape->m_shapeCollection));
	}

	for (long phantom_index = 0; phantom_index < physics_model->phantoms.count; phantom_index++)
	{
		s_physics_model_phantom *phantom = TAG_BLOCK_GET_ELEMENT(&physics_model->phantoms, phantom_index, s_physics_model_phantom);

		c_bv_shape *bv_shape = &phantom->bv_shape;

		bv_shape->m_boundingVolumeShape = physics_model_breakdown_shape_pointer_hack(physics_model, bv_shape->m_boundingVolumeShape);
	}
}

static long tag_block_get_shape_index_hack(tag_block const *block, hkShape const *shape)
{
	unsigned long elements_address = address_from_pointer(tag_block_get_address(block));
	unsigned long element_address = address_from_pointer(shape);

	match_assert(THIS_FILE, 2291, elements_address<=element_address && element_address<elements_address+block->count*block->definition->current_field_set->element_size);

	return (element_address - elements_address) / block->definition->current_field_set->element_size;
}

void physics_model_get_type_and_index_from_shape_hack(s_physics_model_definition const *physics_model, hkShape const *shape, short &shape_type, short &shape_index)
{
	switch (shape->getType())
	{
	case HK_SHAPE_SPHERE:
		shape_type = _physics_shape_type_sphere;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->spheres, shape);
		break;
	case HK_SHAPE_CAPSULE:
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
	case HK_SHAPE_TRANSFORM:
		physics_model_get_type_and_index_from_shape_hack(physics_model, static_cast<hkTransformShape const *>(shape)->getChildShape(), shape_type, shape_index);
		break;
	case HK_SHAPE_LIST:
		shape_type = _physics_shape_type_list;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->lists, shape);
		break;
	case HK_SHAPE_MOPP:
		shape_type = _physics_shape_type_mopp;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->mopps, shape);
		break;
	case HK_SHAPE_BV:
		shape_type = _physics_shape_type_phantom;
		shape_index = (short)tag_block_get_shape_index_hack(&physics_model->phantoms, shape);
		break;
	default:
		match_vassert(THIS_FILE, 2316, false, "physics model references an unknown shape type");
		break;
	}
}

static wchar_t *rigid_body_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, element_index, s_physics_model_rigid_body);
	char const *node_name = "NONE";
	char const *region_name = "NONE";
	char const *permutation_name = "NONE";

	if (rigid_body->node_index >= 0 && rigid_body->node_index < physics_model->nodes.count)
	{
		s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, rigid_body->node_index, s_physics_model_node);

		node_name = string_id_get_string_const(node->name);
	}

	if (rigid_body->region_index >= 0 && rigid_body->region_index < physics_model->regions.count)
	{
		s_physics_model_region *region = TAG_BLOCK_GET_ELEMENT(&physics_model->regions, rigid_body->region_index, s_physics_model_region);

		region_name = string_id_get_string_const(region->name);
		if (rigid_body->permutation_index >= 0 && rigid_body->permutation_index < region->permutations.count)
		{
			s_physics_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, rigid_body->permutation_index, s_physics_model_permutation);

			permutation_name = string_id_get_string_const(permutation->name);
		}
	}

	csnzprintf(string, string_size, L"%s (%s %s)", c_string_converter(node_name).get_wide(), c_string_converter(region_name).get_wide(), c_string_converter(permutation_name).get_wide());

	return string;
}

static tag_block *permutation_resolve_block_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	tag_block *block = NULL;
	s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);
	short region_index = ((s_physics_model_rigid_body const *)parent_element_address)->region_index;

	if (region_index >= 0 && region_index < match_assert_return(THIS_FILE, 2379, physics_model)->regions.count)
	{
		block = &TAG_BLOCK_GET_ELEMENT(&physics_model->regions, region_index, s_physics_model_region)->permutations;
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

	match_assert(THIS_FILE, 2404, shape_index_field[-1].type==_field_enum);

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
	case _physics_shape_type_phantom:
		block = &physics_model->phantoms;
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

static wchar_t *material_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(block, element_index, s_physics_model_material);

	if (material->global_name != _string_id_empty_string)
	{
		csnzprintf(string, string_size, L"%s (%s)", c_string_converter(string_id_get_string_const(material->local_name)).get_wide(), c_string_converter(string_id_get_string_const(material->global_name)).get_wide());
	}
	else
	{
		csstrnzcpy(string, c_string_converter(string_id_get_string_const(material->local_name)).get_wide(), string_size);
	}

	return string;
}
#endif // TAG_BUILD

string_id physics_model_compute_best_material_rigid_body(long physics_model_index, long rigid_body_index, c_global_material_type *global_material_type)
{
	s_physics_model_definition *physics_model = physics_model_definition_get(physics_model_index);
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
	match_assert(THIS_FILE, 2466, rigid_body);
	s_physics_model_primitive const *physics_model_primitive = NULL;
	hkShape const *shape = rigid_body->shape;
	string_id material_name = _string_id_empty_string;
	match_assert(THIS_FILE, 2472, global_material_type);

	if (shape->getType() == HK_SHAPE_MOPP)
	{
		shape = static_cast<hkBvTreeShape const *>(shape)->getShapeCollection();
	}

	if (is_havok_shape_collection(shape))
	{
		hkShapeCollection const *shape_collection = static_cast<hkShapeCollection const *>(shape);
		hkShapeCollection::AllocBuffer alloc_buffer;
		hkShape const *first_child = shape_collection->getChildShape(shape_collection->getFirstKey(), alloc_buffer);
		match_assert(THIS_FILE, 2486, first_child);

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

	match_assert(THIS_FILE, 2515, physics_model_primitive!=NULL);

	if (physics_model_primitive->material_index != NONE)
	{
		s_physics_model_material *physics_model_material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_primitive->material_index, s_physics_model_material);
		match_assert(THIS_FILE, 2521, physics_model_material);

		material_name = physics_model_material->global_name;
		if (global_name_get_material(material_name) == NULL)
		{
			material_name = physics_model_material->local_name;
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

	match_assert(THIS_FILE, 2622, physics_model_definition!=NULL);
	match_assert(THIS_FILE, 2623, tag_block_element_size!=NULL);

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
		match_unreachable(THIS_FILE, 2658);
	}

	match_assert(THIS_FILE, 2662, block!=NULL);

	return block;
}

s_physics_model_constraint_bodies *physics_model_constraint_reference_get_constraint_bodies(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference)
{
	s_physics_model_constraint_bodies *bodies = NULL;

	match_assert(THIS_FILE, 2674, physics_model_definition!=NULL);
	match_assert(THIS_FILE, 2675, reference!=NULL);
	match_assert(THIS_FILE, 2676, reference->constraint_type_index>=0);

	long size;
	tag_block *block = physics_model_constraint_reference_get_tag_block(physics_model_definition, reference, &size);
	if (reference->constraint_type_index < block->count)
	{
#ifdef TAG_BUILD
		match_assert(THIS_FILE, 2683, size==block->definition->current_field_set->element_size);
#endif
		bodies = (s_physics_model_constraint_bodies *)tag_block_get_element_with_size(block, reference->constraint_type_index, size);
	}

	return bodies;
}

void c_phantom_shape::phantomEnterEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable, hkCollisionInput const &collision_input)
{
	match_assert(THIS_FILE, 2696, phantom_collidable!=NULL);
	match_assert(THIS_FILE, 2697, other_collidable!=NULL);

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
	match_assert(THIS_FILE, 2749, physics_model);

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
