#ifndef __RASTERIZER_XBOX_DETAIL_OBJECTS_H__
#define __RASTERIZER_XBOX_DETAIL_OBJECTS_H__
#pragma once

/* ---------- types */

struct detail_object_view_data;

/* ---------- prototypes */

bool rasterizer_detail_objects_initialize(void);
void rasterizer_detail_objects_dispose(void);
void rasterizer_detail_objects_begin(void);
void rasterizer_detail_objects_rebuild_vertices(detail_object_view_data const *detail_object_view_data);
void rasterizer_detail_objects_draw(detail_object_view_data const *detail_object_view_data);
void rasterizer_detail_objects_end(void);

#endif // __RASTERIZER_XBOX_DETAIL_OBJECTS_H__
