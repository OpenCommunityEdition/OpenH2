"""Validate TU physics model references with isolated x86 shape storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUShapes(unittest.TestCase):
    def test_shapes(self):
        cpp = "physics/physics_model_definitions.cpp"
        header = "physics/physics_model_definitions.h"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define IN_RANGE(i, a, b) ((i) >= (a) && (i) <= (b))
#define match_assert(...) ((void)0)
typedef unsigned char byte;
typedef float real;
struct hkShape {};
struct hkShapeCollection : hkShape {};
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_data\n", "\n};"),
            section("cseries/cseries.h", "inline unsigned int align_address(unsigned int address, long alignment_bits)\n{"),
            section(header, "enum\n{\n\tk_maximum_rigid_bodies_per_physics_model", "\n};"),
            section(header, "enum e_physics_shape_type\n", "\n};"),
            section(cpp, "#define VALID_PHYSICS_SHAPE_TYPE(", "\n"),
            section(cpp, "struct s_shape_reference\n", "\n};"),
            section(cpp, "inline void s_shape_reference::assert_valid("),
            section(cpp, "inline s_shape_reference::s_shape_reference(hkShape const *shape)"),
            section(cpp, "inline s_shape_reference::s_shape_reference(short shape_type, short shape_index)"),
            section(cpp, "short shape_type_from_pointer(hkShape const *shape)\n{"),
            r"""
struct hkListShape { struct ChildInfo { hkShape const *m_shape; }; };
struct hkConvexVerticesShape { struct FourVectors {}; };
struct hkVector4 {};
struct hkMoppCode { long length; long getSize() { return length; } };
struct c_mopp_bv_tree_shape
{
	hkShapeCollection const *collection;
	auto getShapeCollection() const { return collection; }
};
template<typename T, int N> struct storage
{
	long count, capacity;
	T array[N];
	long getSize() { return count; }
	long getCapacity() { return capacity; }
	bool usesInternalStorage() { return capacity <= N; }
	T *getInternalStorage() { return array; }
};
struct c_list_shape { storage<hkListShape::ChildInfo, 4> m_childInfo; };
struct c_convex_vertices_shape
{
	storage<hkConvexVerticesShape::FourVectors, 3> m_rotatedVertices;
	storage<hkVector4, 1> m_planeEquations;
	long m_numVertices;
};
struct s_physics_model_material {};
struct s_physics_model_rigid_body { hkShape const *shape; };
struct s_physics_model_phantom { struct { hkShape const *m_boundingVolumeShape; } bv_shape; };
struct primitive { short material_index; };
using s_physics_model_sphere = primitive;
using s_physics_model_box = primitive;
using s_physics_model_multi_sphere = primitive;
using s_physics_model_pill = primitive;
using s_physics_model_triangle = primitive;
struct s_physics_model_polyhedron : primitive { c_convex_vertices_shape polyhedron_shape; };
""",
            section(header, "struct s_physics_model_definition\n", "\n};"),
            r"""
static struct
{
	s_physics_model_rigid_body body;
	c_list_shape list;
	hkListShape::ChildInfo children[5];
	s_physics_model_polyhedron solid;
	hkVector4 planes[4];
	hkConvexVerticesShape::FourVectors vertices[4];
	c_mopp_bv_tree_shape mopp;
	alignas(16) hkMoppCode code;
} data;
static struct s_cache_file_header { long total_tags_size, tag_data_size; } header = {sizeof(data), sizeof(data)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &data; }
""",
            f'#include "{(Path(__file__).resolve().parents[1] / "include/cache/cache_file_tag_blocks.h").as_posix()}"',
            section(cpp, "static bool physics_model_shape_valid("),
            section(cpp, "template<typename primitive_type>\nstatic bool physics_model_primitives_valid("),
            section(cpp, "static bool physics_model_shapes_valid("),
            r"""
int main()
{
	s_physics_model_definition model = {};
	auto valid = [&]() { return physics_model_shapes_valid(&model, false); };
	assert(valid());
	model.rigid_bodies = {1, &data.body};
	model.lists = {1, &data.list};
	model.polyhedra = {1, &data.solid};
	model.polyhedron_planes = {4, data.planes};
	auto &shape = data.solid.polyhedron_shape;
	data.solid.material_index = NONE;
	shape.m_numVertices = 4;
	shape.m_rotatedVertices = {1, 3};
	shape.m_planeEquations = {4, 4};
	auto &children = data.list.m_childInfo;
	auto child = s_shape_reference(_physics_shape_type_polyhedron, 0).shape;
	data.body.shape = s_shape_reference(_physics_shape_type_list, 0).shape;
	children = {4, 4};
	for (auto &c : children.array) c.m_shape = child;
	assert(valid());
	children.count++;
	assert(!valid());
	children.capacity++;
	assert(!valid());
	for (auto &c : data.children) c.m_shape = child;
	model.list_shapes = {5, data.children};
	assert(valid());
	assert(physics_model_shapes_valid(&model, true));
	try { s_shape_reference invalid(_physics_shape_type_list, -1); assert(false); }
	catch (std::runtime_error const &) {}
	data.children[4].m_shape = data.body.shape;
	assert(!valid());
	data.children[4].m_shape = s_shape_reference(_physics_shape_type_polyhedron, 1).shape;
	assert(!valid());
	data.children[4].m_shape = child;
	data.solid.material_index = 0;
	assert(!valid());
	data.solid.material_index = NONE;
	shape.m_numVertices = 16;
	shape.m_rotatedVertices = {4, 4};
	assert(!valid());
	model.polyhedron_vertices = {4, data.vertices};
	assert(valid());
	model.mopps = {1, &data.mopp};
	data.mopp.collection = (hkShapeCollection const *)data.body.shape;
	data.code.length = 16;
	model.mopp_codes = {15, &data.code};
	assert(!valid());
	model.mopp_codes.size++;
	assert(valid());
}
""",
        )))
