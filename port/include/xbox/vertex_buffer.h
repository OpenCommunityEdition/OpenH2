#ifndef OPENH2_XBOX_VERTEX_BUFFER_H
#define OPENH2_XBOX_VERTEX_BUFFER_H
#pragma once

#include <stdint.h>

/* TU rasterizer_vertex_buffer_register writes three words in the map's
   embedded resource. Data holds an Xbox address. */
struct D3DResource
{
	uint32_t Common;
	uint32_t Data;
	uint32_t Lock;
};

struct D3DVertexBuffer : D3DResource
{
};

static_assert(sizeof(D3DVertexBuffer) == 12);

#endif
