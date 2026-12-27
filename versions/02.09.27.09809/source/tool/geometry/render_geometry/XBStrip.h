/*
XBSTRIP.H

triangle strip generation for the vertex cache of the Xbox.
*/

#ifndef __XBSTRIP_H__
#define __XBSTRIP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries_platform.h"

/* ---------- types */

typedef void *(__cdecl *stripify_allocate_proc)(DWORD size);

/* ---------- prototypes/XBSTRIP.CPP */

// converts a list of 'triangle_count' triangles to one long triangle strip.
// the strip's indices are allocated with 'allocate'; their count is returned.
DWORD Stripify(DWORD triangle_count, WORD *triangle_indices, DWORD *strip_index_count, WORD **strip_indices, stripify_allocate_proc allocate);

#endif // __XBSTRIP_H__
