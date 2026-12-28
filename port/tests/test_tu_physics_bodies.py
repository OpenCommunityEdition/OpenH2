"""Check TU rigid body mappings and staged construction on x86."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUBodies(unittest.TestCase):
    def test_bodies(self):
        component = "physics/havok_component.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define match_assert(...) ((void)0)
#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define TAG_BLOCK_GET_ELEMENT(b, i, t) ((t *)(b)->address + (i))
#define DATUM_GET(...) (&object)
#define FLAG(n) (1 << (n))
#define TEST_BIT(...) true
#define SET_BIT(...) ((void)0)
#define MAX(a, b) ((a) > (b) ? (a) : (b))
enum { NONE = -1, _object_mask_machine = 1, _rigid_body_size_default = 0 };
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("models/render_model_definitions.h", "enum\n{\n\tMAXIMUM_NODES_PER_MODEL", "\n};"),
            section("physics/physics_model_definitions.h", "enum\n{\n\tk_maximum_rigid_bodies_per_physics_model", "\n};"),
            section(component, "enum\n{\n\tk_maximum_rigid_body_construction_templates", "\n};"),
            r"""
struct s_physics_model_node
{
	enum { _does_not_animate_bit };
	struct { bool test(int) { return false; } } flags;
};
struct s_physics_model_rigid_body { short node_index, no_phantom_power_version_rigid_body_index, motion_type; unsigned short flags; };
struct s_physics_model_node_constraint_edge_constraint {};
struct s_physics_model_node_constraint_edge { short node_index_a, node_index_b; tag_block constraint_references; };
struct s_physics_model_definition { tag_block nodes, rigid_bodies, node_constraint_edges; };
static struct
{
	s_physics_model_node nodes[MAXIMUM_NODES_PER_MODEL];
	s_physics_model_rigid_body bodies[k_maximum_rigid_bodies_per_physics_model];
	s_physics_model_node_constraint_edge edge;
} data;
static s_physics_model_definition model = {{MAXIMUM_NODES_PER_MODEL, data.nodes},
	{k_maximum_rigid_bodies_per_physics_model, data.bodies}, {1, &data.edge}};
static struct s_cache_file_header { long total_tags_size, tag_data_size; } header = {sizeof(data), sizeof(data)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &data; }
""",
            f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
            section("physics/physics_model_definitions.cpp", "static bool physics_model_bodies_valid("),
            r"""
typedef long e_rigid_body_size;
struct object_header_datum { long flags, type; } object;
struct hkRigidBodyCinfo { enum { MOTION_FIXED, MOTION_KEYFRAMED }; };
struct s_physics_model_instance { s_physics_model_definition *physics_model; };
static bool physics_model_instance_new(s_physics_model_instance *instance, long)
{
	instance->physics_model = &model;
	return physics_model_bodies_valid(&model);
}
static long get_object_index() { return 0; }
static long rigid_body_motion_type_to_havok_motion_type(long) { return 1; }
static void object_get_region_information(...) {}
static void postprocess_physics_model_havok_component(...) {}
static long released, added, mapped;
struct c_runtime_node_to_physics_model_rigid_body_index_mapping
{
	c_runtime_node_to_physics_model_rigid_body_index_mapping(long, bool) {}
	long get_rigid_body_count(long node) { return node >= 0 && node < mapped; }
};
template<long N> struct c_static_flags { void clear() {} bool test(long) { return false; } };
struct body { void removeReference() { released++; } } value;
struct s_rigid_body_construction_template
{
	body *rigid_body;
	long rigid_body_indexes, rigid_body_indexes_count, plays_impact_effects;
};
static bool build_physics_model_rigid_body_for_node(s_physics_model_instance *, bool, long node, long *,
	c_static_flags<MAXIMUM_NODES_PER_MODEL> *, char *, c_runtime_node_to_physics_model_rigid_body_index_mapping *mapping,
	s_rigid_body_construction_template *output)
{
	if (!mapping->get_rigid_body_count(node)) return false;
	output->rigid_body = &value;
	output->rigid_body_indexes = output->rigid_body_indexes_count = output->plays_impact_effects = 0;
	return true;
}
struct c_havok_component
{
	struct { void reserveExactly(long) {} } m_havok_rigid_bodies;
	void add_rigid_body(body *, long, long, long) { ++added; }
	e_rigid_body_size build_physics_model_component(bool, bool, bool);
};
""",
            section(component, "e_rigid_body_size c_havok_component::build_physics_model_component("),
            section("physics/physics_model_definitions.h", "enum e_rigid_body_flag\n{", "\n};"),
            r"""
#undef TEST_BIT
#define TEST_BIT(value, bit) (((value) & FLAG(bit)) != 0)
#define IN_RANGE(value, begin, end) ((value) >= (begin) && (value) <= (end))
""",
            section(component, "static long convert_rigid_body_index_to_alternate_no_phantom_version("
                    "s_physics_model_instance const *instance, bool phantom_power_was_off_last_update, long rigid_body_index, "
                    "bool *has_rigid_body_with_no_phantom_power_version, bool *using_rigid_body_no_phantom_power_version)\n{"),
            r"""
int main()
{
	auto &b = data.bodies[0];
	b.node_index = NONE;
	data.edge.node_index_b = model.nodes.count - 1;
	assert(physics_model_bodies_valid(&model));
	model.rigid_bodies.count++;
	assert(!physics_model_bodies_valid(&model));
	model.rigid_bodies.count--;
	b.node_index = model.nodes.count;
	assert(!physics_model_bodies_valid(&model));
	b.node_index--;
	s_physics_model_instance instance = {&model};
	bool has, used;
	auto alternate = [&] { return convert_rigid_body_index_to_alternate_no_phantom_version(&instance, true, 0, &has, &used); };
	b.no_phantom_power_version_rigid_body_index = 1;
	assert(physics_model_bodies_valid(&model) && alternate() == 0 && !has && !used);
	b.flags = FLAG(_rigid_body_flag_has_no_phantom_power_version_bit);
	b.no_phantom_power_version_rigid_body_index = model.rigid_bodies.count;
	assert(physics_model_bodies_valid(&model) && alternate() == 0 && !has && !used);
	b.no_phantom_power_version_rigid_body_index = 1;
	assert(alternate() == 1 && has && used);
	data.edge.node_index_b++;
	assert(!physics_model_bodies_valid(&model));
	data.edge.node_index_b--;
	c_havok_component component;
	mapped = k_maximum_rigid_body_construction_templates + 1;
	try { component.build_physics_model_component(false, true, false); assert(false); }
	catch (std::runtime_error const &) {}
	assert(!added && released == k_maximum_rigid_body_construction_templates);
	mapped--;
	component.build_physics_model_component(false, true, false);
	assert(added == mapped && released == mapped);
}
""",
        )))
