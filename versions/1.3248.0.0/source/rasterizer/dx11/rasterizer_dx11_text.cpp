#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/integer_math.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer_dx11_context.h"
#include "text/host_font.h"
#undef memcpy

#define global_d3d_device (*rasterizer_get_device_address())
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_text.cpp"

enum
{
	k_rasterizer_text_vertices_per_character= 6,
	k_rasterizer_text_vertex_count= 256 * k_rasterizer_text_vertices_per_character
};

enum
{
	_shader_text_default_text= 0,
	_shader_text_box,
	NUMBER_OF_TEXT_SHADERS
};

struct s_rasterizer_dx11_text_globals
{
	bool restart_debug_rendering;
	bool software_rasterize_valid;
	byte unknown2[0x26];
	long font_texture_index;
	byte unknown2c[0x1c];
	dynamic_screen_vertex string_vertices[k_rasterizer_text_vertex_count];
	long string_vertex_index;
	ID3D11Buffer *string_vertices_buffer;
	ID3D11Buffer *quad_vertices_buffer;
};

static s_rasterizer_dx11_text_globals rasterizer_dx11_text_globals;
static ID3D11PixelShader *text_pixel_shaders[NUMBER_OF_TEXT_SHADERS];
extern void const *rasterizer_text[NUMBER_OF_TEXT_SHADERS];
extern size_t const rasterizer_text_length[NUMBER_OF_TEXT_SHADERS];

bool rasterizer_submit_texture(unsigned long stage, ID3D11ShaderResourceView *texture);
void rasterizer_set_texture_resolution(long stage, long width, long height);
bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer);
void rasterizer_restore_screen_projection(void);

void rasterizer_text_initialize(void)
{
	bool success = true;
	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(THIS_FILE, 72);

	for (long i = 0; i < NUMBER_OF_TEXT_SHADERS && success; i++)
	{
		HRESULT result = global_d3d->CreatePixelShader(rasterizer_text[i], rasterizer_text_length[i], NULL, &text_pixel_shaders[i]);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreatePixelShader(rasterizer_text[i], rasterizer_text_length[i], NULL, &local_pixel_shaders[i])");
	}

	if (success)
	{
		D3D11_BUFFER_DESC desc;
		desc.ByteWidth = k_rasterizer_text_vertex_count * sizeof(dynamic_screen_vertex);
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;
		HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.string_vertices_buffer);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.string_vertices_buffer)");
	}

	if (success)
	{
		D3D11_BUFFER_DESC desc;
		desc.ByteWidth = k_vertices_per_quadrilateral_count * sizeof(dynamic_screen_vertex);
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;
		HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.quad_vertices_buffer);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.quad_vertices_buffer)");
	}

	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();
	match_assert(THIS_FILE, 106, success);
}

void rasterizer_text_dispose(void)
{
	for (long i= 0; i<NUMBER_OF_TEXT_SHADERS; i++)
	{
		if (text_pixel_shaders[i])
		{
			text_pixel_shaders[i]->Release();
			text_pixel_shaders[i]= NULL;
		}
	}

	if (rasterizer_dx11_text_globals.string_vertices_buffer)
	{
		rasterizer_dx11_text_globals.string_vertices_buffer->Release();
		rasterizer_dx11_text_globals.string_vertices_buffer = NULL;
	}

	if (rasterizer_dx11_text_globals.quad_vertices_buffer)
	{
		rasterizer_dx11_text_globals.quad_vertices_buffer->Release();
		rasterizer_dx11_text_globals.quad_vertices_buffer = NULL;
	}
}

void rasterizer_text_draw_and_flush(void)
{
	if (rasterizer_dx11_text_globals.string_vertex_index>0)
	{
		s_text_game_engine *host = static_cast<s_text_game_engine *>(shell_get_game_engine());
		if (host && rasterizer_dx11_text_globals.font_texture_index >= 0)
		{
			rasterizer_submit_texture(0, host->get_font_texture(rasterizer_dx11_text_globals.font_texture_index));
			rasterizer_set_texture_resolution(0, 1024, 1024);
		}

		match_assert(THIS_FILE, 135, global_d3d_device);

		rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, rasterizer_dx11_text_globals.string_vertex_index / 3, rasterizer_dx11_text_globals.string_vertices, sizeof(dynamic_screen_vertex), rasterizer_dx11_text_globals.string_vertices_buffer);
		rasterizer_dx11_text_globals.string_vertex_index= 0;
	}
}

void rasterizer_text_draw_character(dynamic_screen_vertex const *vertices, long font_texture_index)
{
	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
	{
		if (rasterizer_dx11_text_globals.string_vertex_index + k_rasterizer_text_vertices_per_character>_countof(rasterizer_dx11_text_globals.string_vertices) || rasterizer_dx11_text_globals.font_texture_index != font_texture_index)
		{
			rasterizer_text_draw_and_flush();
		}

		rasterizer_dx11_text_globals.font_texture_index = font_texture_index;
		match_assert(THIS_FILE, 286, rasterizer_dx11_text_globals.string_vertex_index + k_rasterizer_text_vertices_per_character <= _countof(rasterizer_dx11_text_globals.string_vertices));

		memcpy(&rasterizer_dx11_text_globals.string_vertices[rasterizer_dx11_text_globals.string_vertex_index], vertices, k_rasterizer_text_vertices_per_character * sizeof(dynamic_screen_vertex));
		rasterizer_dx11_text_globals.string_vertex_index+= k_rasterizer_text_vertices_per_character;
	}
}

void rasterizer_text_end(void)
{
	rasterizer_text_draw_and_flush();

	if (rasterizer_dx11_text_globals.restart_debug_rendering)
	{
		rasterizer_debug_begin(true);
		rasterizer_dx11_text_globals.restart_debug_rendering= false;
	}
	rasterizer_restore_screen_projection();
}

void rasterizer_screen_box_draw(rectangle2d const *box, real_argb_color const *color)
{
	short vertex_index;
	dynamic_screen_vertex quad[k_vertices_per_quadrilateral_count];
	pixel32 pixel_color;

	match_assert(THIS_FILE, 387, global_d3d_device);

	pixel_color= real_argb_color_to_pixel32(color);

	for (vertex_index= 0; vertex_index<k_vertices_per_quadrilateral_count; vertex_index++)
	{
		bool top= vertex_index<2;
		bool right= (vertex_index & 1) != 0;

		quad[vertex_index].position.x= right ? box->x1 : box->x0;
		quad[vertex_index].position.y= top ? box->y0 : box->y1;
		quad[vertex_index].color= pixel_color;
		quad[vertex_index].texcoord.x= right ? 1.0f : 0.0f;
		quad[vertex_index].texcoord.y= top ? 0.0f : 1.0f;
	}

	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(dynamic_screen_vertex), rasterizer_dx11_text_globals.quad_vertices_buffer);
}

void rasterizer_screen_box_end(void)
{
}
