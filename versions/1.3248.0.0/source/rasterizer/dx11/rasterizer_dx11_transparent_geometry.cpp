#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"

/* ---------- public code */

void rasterizer_transparent_dynamic_node_render_func(
	byte *data)
{
	s_rasterizer_transparent_dynamic_node_func_data *node = (s_rasterizer_transparent_dynamic_node_func_data *)data;

	rasterizer_shader_submit_reset();

	if (node->begin_proc)
	{
		node->begin_proc(node->context_data);
	}

	rasterizer_submit_vertex_declaration(node->vertex_declaration_index);
	rasterizer_submit_stream_and_declaration_flush();
	rasterizer_dynamic_geometry_new(0, 0, node->primitive_type, node->vertex_declaration_index, node->vertex_size, node->vertex_count, node->build_vertices_proc, 0, NULL, node->context_data);

	if (node->end_proc)
	{
		node->end_proc(node->context_data);
	}
}
