/*
RENDER_GEOMETRY_STRIPPER_WRAPPERS.H

wrappers around the triangle strippers that the geometry importer uses.
*/

#ifndef __RENDER_GEOMETRY_STRIPPER_WRAPPERS_H__
#define __RENDER_GEOMETRY_STRIPPER_WRAPPERS_H__
#pragma once

/* ---------- prototypes/RENDER_GEOMETRY_STRIPPER_WRAPPERS.CPP */

// 'allocate' allocates the indices of the strip.
long XB_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **strip_indices, void *(__cdecl *allocate)(dword size));
long PT_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **ppStripIndices, void *(__cdecl *allocate)(dword size));
long NV_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **ppStripIndices, void *(__cdecl *allocate)(dword size));
long null_stripify(long triangle_count, word const *triangle_indices, long *strip_index_count, word **ppStripIndices, void *(__cdecl *allocate)(dword size));

#endif // __RENDER_GEOMETRY_STRIPPER_WRAPPERS_H__
