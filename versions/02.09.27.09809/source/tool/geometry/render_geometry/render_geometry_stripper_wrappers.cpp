/*
RENDER_GEOMETRY_STRIPPER_WRAPPERS.CPP

wrappers around the triangle strippers that the geometry importer uses.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/geometry/render_geometry/render_geometry_stripper_wrappers.h"
#include "tool/geometry/render_geometry/XBStrip.h"

/* ---------- code */

long XB_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **strip_indices, void *(__cdecl *allocate)(dword size))
{
	return Stripify(triangle_count, const_cast<word *>(triangle_indices), reinterpret_cast<dword *>(strip_index_count), strip_indices, allocate);
}
