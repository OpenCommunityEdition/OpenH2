#include "mcc/vista.h"

#include "cseries/cseries.h"
#undef memcpy

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_dynamic_geometry.cpp"

bool rasterizer_dynamic_geometry_build_vertices_default(
	void *data,
	unsigned long size,
	void *context)
{
	match_assert(THIS_FILE, 578, data);
	match_assert(THIS_FILE, 579, context);

	memcpy(data, context, size);

	return true;
}

void rasterizer_dynamic_geometry_frame_begin(void)
{
	match_vassert(THIS_FILE, 143, false, "anyone using this? (rasterizer_dynamic_geometry_frame_begin)");
}

long rasterizer_dynamic_geometry_temporary_fastpath_new(
	long primitive_type,
	long vertex_declaration_index,
	long vertex_size,
	long vertex_count,
	long index_count)
{
	long geometry_index;

	match_vassert(THIS_FILE, 164, false, "anyone using this? (rasterizer_dynamic_geometry_temporary_fastpath_new)");
	geometry_index= NONE;

	return geometry_index;
}

void *rasterizer_dynamic_geometry_get_vertex_buffer_data(
	long geometry_index)
{
	match_vassert(THIS_FILE, 393, false, "anyone using this? (rasterizer_dynamic_geometry_get_vertex_buffer_data)");

	return NULL;
}

void rasterizer_dynamic_geometry_lock_vertex_buffer(
	long geometry_index)
{
	match_vassert(THIS_FILE, 407, false, "anyone using this? (rasterizer_dynamic_geometry_lock_vertex_buffer)");
}

void rasterizer_dynamic_geometry_unlock_vertex_buffer(
	long geometry_index)
{
	match_vassert(THIS_FILE, 424, false, "anyone using this? (rasterizer_dynamic_geometry_unlock_vertex_buffer)");
}

bool rasterizer_dynamic_geometry_draw(
	long geometry_index)
{
	bool result= false;

	match_vassert(THIS_FILE, 440, false, "anyone using this? (rasterizer_dynamic_geometry_draw)");

	return result;
}

bool rasterizer_dynamic_geometry_draw_subset(
	long geometry_index,
	long first_vertex_index,
	long vertex_count)
{
	bool result= false;

	match_vassert(THIS_FILE, 458, false, "anyone using this? (rasterizer_dynamic_geometry_draw_subset)");

	return result;
}

bool rasterizer_dynamic_geometry_draw_indexed(
	long geometry_index,
	unsigned short *indices,
	long first_index,
	long index_count,
	bool unused)
{
	bool result= false;

	match_vassert(THIS_FILE, 508, false, "anyone using this? (rasterizer_dynamic_geometry_draw_indexed)");

	return result;
}
