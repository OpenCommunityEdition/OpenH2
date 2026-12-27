/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/rasterizer_decals.h"

/* ---------- code */

void rasterizer_decals_initialize(void)
{
}

void rasterizer_decals_dispose(void)
{
}

void rasterizer_decals_initialize_for_new_map(void)
{
}

void rasterizer_decals_dispose_from_old_map(void)
{
}

void rasterizer_decals_flush(void)
{
}

void rasterizer_decals_update_function_pointers(void)
{
}

void rasterizer_decal_vertices_begin_update(void)
{
}

void rasterizer_decal_vertices_end_update(void)
{
}

long rasterizer_decal_vertices_new(long cache_size)
{
	return NONE;
}

void rasterizer_decal_vertices_delete(long cache_index)
{
}

void *rasterizer_decal_vertices_lock(long cache_index, long cache_size)
{
	return NULL;
}

void rasterizer_decal_vertices_unlock(void)
{
}

void rasterizer_decals_begin(long layer)
{
}

void rasterizer_decals_draw(long cluster_index)
{
}

void rasterizer_decals_end(void)
{
}
