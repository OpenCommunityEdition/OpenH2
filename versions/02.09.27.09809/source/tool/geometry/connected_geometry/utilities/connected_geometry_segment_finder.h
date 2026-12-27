#ifndef __CONNECTED_GEOMETRY_SEGMENT_FINDER_H__
#define __CONNECTED_GEOMETRY_SEGMENT_FINDER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"

/* ---------- constants */

/* connected_segment_finder.find_flags */
enum
{
	_connected_segment_finder_separate_planes_bit = 0,
	_connected_segment_finder_separate_plane_sides_bit,
	_connected_segment_finder_convex_bit, /* needs the edge loop */
	_connected_segment_finder_separate_materials_bit,
	_connected_segment_finder_separate_at_meeting_edge_bit,
	_connected_segment_finder_build_triangle_list_bit,
	_connected_segment_finder_build_edge_loop_bit,
	NUMBER_OF_CONNECTED_SEGMENT_FINDER_FLAGS
};

/* ---------- forward declarations */

class connected_geometry;

/* ---------- types */

typedef void (*connected_segment_proc)(long segment_index, array_template<long> const *triangle_indices, array_template<long> const *edge_designators, void const *data);

/* Divides the triangles of a connected geometry into segments that are connected by edges. */
class connected_segment_finder
{
public:
	connected_segment_finder();
	~connected_segment_finder();

	void setup(connected_geometry const *geometry);
	void find_connected_segments(unsigned long find_flags, long section_index, long material_index, long material_type, unsigned long material_flags, char const *description, connected_segment_proc segment_proc, void const *data);

	array_template<long> triangle_segment_indices;
	long segment_count;

private:
	bool triangle_is_in_segment(long triangle_index) const;
	bool edges_are_convex_at_point(long plane_designator, long edge0_designator, long edge1_designator) const;
	long add_geometry_to_segment_recursive(long segment_material_index, long triangle_index, long segment_index, long segment_plane_designator, array_template<long> *segment_triangle_indices, array_template<long> *segment_edge_indices);

	connected_geometry const *geometry;
	unsigned long find_flags;
	long section_index;
	long material_index;
	long material_type;
	unsigned long material_flags;
};

#endif // __CONNECTED_GEOMETRY_SEGMENT_FINDER_H__
