#pragma once

#include "rasterizer_dx11_context.h"

template<unsigned int size>
class c_shader_constants
{
public:
	void initialize(void);
	bool set(unsigned int index, void const *values, unsigned int count);
	bool update(void);
	ID3D11Buffer **get_buffer_address(void) { return &buffer; }

private:
	struct s_register
	{
		unsigned int data[4];
	};
	s_register registers[size];
	ID3D11Buffer *buffer;
	bool up_to_date;
};

extern c_shader_constants<256> g_vertex_shader_constants;
extern c_shader_constants<32> g_pixel_shader_constants;
