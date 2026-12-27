#ifndef __RASTERIZER_XBOX_PUSHBUFFER_H__
#define __RASTERIZER_XBOX_PUSHBUFFER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#include <xtl.h>

/* ---------- constants */

#define RASTERIZER_XBOX_PUSHBUFFER_H "e:\\h2v\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_pushbuffer.h"

/* The vertex attribute methods of the push-buffer. */
enum
{
	PUSHBUFFER_SET_VERTEX_DATA2F_M = 0x1880,
	PUSHBUFFER_SET_VERTEX_DATA4UB = 0x1940,
	PUSHBUFFER_SET_VERTEX_DATA4F_M = 0x1A00
};

/* ---------- types */

struct s_pushbuffer_handle
{
	unsigned long *data_pointer;
};

/* ---------- inline code */

inline long rasterizer_set_vertex_data_color_size(void)
{
	return 2;
}

inline void rasterizer_set_vertex_data_color(s_pushbuffer_handle *handle, long register_index, unsigned long const *color)
{
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 37, handle!=NULL && handle->data_pointer!=NULL);
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 38, register_index>=0 && register_index<16);

	handle->data_pointer[0]= D3DPUSH_ENCODE(PUSHBUFFER_SET_VERTEX_DATA4UB + register_index * 4, 1);
	handle->data_pointer[1]= *color;
	handle->data_pointer+= rasterizer_set_vertex_data_color_size();
}

inline long rasterizer_set_vertex_data_4f_size(void)
{
	return 5;
}

inline void rasterizer_set_vertex_data_4f(s_pushbuffer_handle *handle, long register_index, real x, real y, real z, real w)
{
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 56, handle!=NULL && handle->data_pointer!=NULL);
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 57, register_index>=0 && register_index<16);

	handle->data_pointer[0]= D3DPUSH_ENCODE(PUSHBUFFER_SET_VERTEX_DATA4F_M + register_index * 16, 4);
	((real *)handle->data_pointer)[1]= x;
	((real *)handle->data_pointer)[2]= y;
	((real *)handle->data_pointer)[3]= z;
	((real *)handle->data_pointer)[4]= w;
	handle->data_pointer+= rasterizer_set_vertex_data_4f_size();
}

inline long rasterizer_set_vertex_data_2f_size(void)
{
	return 3;
}

inline void rasterizer_set_vertex_data_2f(s_pushbuffer_handle *handle, long register_index, real x, real y)
{
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 78, handle!=NULL && handle->data_pointer!=NULL);
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 79, register_index>=0 && register_index<16);

	handle->data_pointer[0]= D3DPUSH_ENCODE(PUSHBUFFER_SET_VERTEX_DATA2F_M + register_index * 8, 2);
	((real *)handle->data_pointer)[1]= x;
	((real *)handle->data_pointer)[2]= y;
	handle->data_pointer+= rasterizer_set_vertex_data_2f_size();
}

inline long rasterizer_draw_prim_up_header_size(void)
{
	return 3;
}

inline void rasterizer_draw_prim_up_header(s_pushbuffer_handle *handle, long primitive_type, long dword_count)
{
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 99, handle!=NULL && handle->data_pointer!=NULL);

	handle->data_pointer[0]= D3DPUSH_ENCODE(D3DPUSH_SET_BEGIN_END, 1);
	handle->data_pointer[1]= primitive_type;
	handle->data_pointer[2]= D3DPUSH_ENCODE(D3DPUSH_NOINCREMENT_FLAG | D3DPUSH_INLINE_ARRAY, dword_count);
	handle->data_pointer+= rasterizer_draw_prim_up_header_size();
}

inline long rasterizer_draw_prim_up_footer_size(void)
{
	return 2;
}

inline void rasterizer_draw_prim_up_footer(s_pushbuffer_handle *handle)
{
	match_assert(RASTERIZER_XBOX_PUSHBUFFER_H, 117, handle!=NULL && handle->data_pointer!=NULL);

	handle->data_pointer[0]= D3DPUSH_ENCODE(D3DPUSH_SET_BEGIN_END, 1);
	handle->data_pointer[1]= 0;
	handle->data_pointer+= rasterizer_draw_prim_up_footer_size();
}

#endif // __RASTERIZER_XBOX_PUSHBUFFER_H__
