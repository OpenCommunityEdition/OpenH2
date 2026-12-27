/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#endif
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_cameras.h"
#include "tag_files/string_ids.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\rasterizer_dynamic_reflect.cpp"

enum
{
	k_default_face_size = 128,
	k_dynamic_reflect_texture_stage_count = 4,
	k_dynamic_reflect_vertex_count = 4,
	k_dynamic_reflect_texcoord_register = 1
};

/* ---------- types */

struct s_dynamic_reflect_vertex
{
	real_vector4d position;
	real_point2d texcoords[k_dynamic_reflect_texture_stage_count];
};

/* ---------- prototypes */

bool rasterizer_dynamic_reflect_rendering_enabled(void);
bool rasterizer_dynamic_reflect_filtering_enabled(void);
void rasterizer_dynamic_reflect_find_camera_position(void);
void rasterizer_dynamic_reflect_clear_camera_position(void);
void rasterizer_dynamic_reflect_end_face(long face);
static void rasterizer_dynamic_reflect_copy_face(long face);

/* ---------- globals */

static bool dynamic_reflect_rendering_enabled;
static bool dynamic_reflect_filtering_enabled;
static real_point3d dynamic_reflect_camera_position;
static long dynamic_reflect_camera_object_index;

/* ---------- public code */

void rasterizer_dynamic_reflect_set_state(bool rendering_enabled, bool filtering_enabled)
{
	dynamic_reflect_rendering_enabled = rendering_enabled;
	dynamic_reflect_filtering_enabled = filtering_enabled;
}

bool rasterizer_dynamic_reflect_rendering_enabled(void)
{
	return dynamic_reflect_rendering_enabled;
}

bool rasterizer_dynamic_reflect_filtering_enabled(void)
{
	return dynamic_reflect_filtering_enabled;
}

void rasterizer_dynamic_reflect_find_camera_position(void)
{
	c_object_iterator<object_datum> iterator;

	rasterizer_dynamic_reflect_clear_camera_position();

	iterator.begin(NONE, 0);
	while (iterator.next())
	{
		object_marker marker;
		short marker_count = object_get_markers_by_string_id(iterator.get_index(), _string_id_dynamic_source, &marker, 1);
		if (marker_count)
		{
			dynamic_reflect_camera_position = marker.matrix.position;
			dynamic_reflect_camera_object_index = iterator.get_index();
		}
	}

	if (dynamic_reflect_camera_object_index == NONE)
	{
		set_real_point3d(&dynamic_reflect_camera_position, 12.24f, 11.38f, 15.81f);
	}
}

void rasterizer_dynamic_reflect_clear_camera_position(void)
{
	dynamic_reflect_camera_position = *global_origin3d;
	dynamic_reflect_camera_object_index = NONE;
}

long rasterizer_dynamic_reflect_get_camera_object(void)
{
	return dynamic_reflect_camera_object_index;
}

bool rasterizer_dynamic_reflect_initialize(void)
{
	rasterizer_dynamic_reflect_clear_camera_position();

	return true;
}

void rasterizer_dynamic_reflect_begin_face(long face, long face_size, real_point3d const *position, render_camera *camera)
{
	match_assert(THIS_FILE, 117, camera);

	csmemset(camera, 0, sizeof(render_camera));

	real_point3d const *camera_position = position ? position : &dynamic_reflect_camera_position;
	camera->position = *camera_position;

	if (face_size == 0)
	{
		face_size = k_default_face_size;
	}
	match_assert(THIS_FILE, 126, face_size<=rasterizer_globals.screen_bounds.y1-rasterizer_globals.screen_bounds.y0);
	match_assert(THIS_FILE, 127, face_size<=rasterizer_globals.screen_bounds.x1-rasterizer_globals.screen_bounds.x0);

	camera->vertical_field_of_view = 0.5f * _pi;
	camera->viewport_bounds.x0 = 0;
	camera->viewport_bounds.y0 = 0;
	camera->viewport_bounds.x1 = (short)face_size;
	camera->viewport_bounds.y1 = (short)face_size;
	camera->window_bounds = camera->viewport_bounds;
	camera->z_near = rasterizer_clip_defaults.z_near;
	camera->z_far = rasterizer_clip_defaults.z_far;

	switch (face)
	{
	case _cube_map_positive_x:
		camera->forward.i = 1.0f;
		camera->up.j = 1.0f;
		break;
	case _cube_map_negative_x:
		camera->forward.i = -1.0f;
		camera->up.j = 1.0f;
		break;
	case _cube_map_positive_y:
		camera->forward.j = 1.0f;
		camera->up.k = 1.0f;
		break;
	case _cube_map_negative_y:
		camera->forward.j = -1.0f;
		camera->up.k = 1.0f;
		break;
	case _cube_map_positive_z:
		camera->forward.k = 1.0f;
		camera->up.j = 1.0f;
		break;
	case _cube_map_negative_z:
		camera->forward.k = -1.0f;
		camera->up.j = 1.0f;
		break;
	default:
		match_unreachable(THIS_FILE, 166);
	}
}

void rasterizer_dynamic_reflect_end_face(long face)
{
	rasterizer_dynamic_reflect_copy_face(face);
}

/* ---------- private code */

static void rasterizer_dynamic_reflect_copy_face(long face)
{
#ifdef _XBOX
	match_assert(THIS_FILE, 207, (face >= 0) && (face < k_faces_per_cube_count));

	rasterizer_set_target((short)(face + _rasterizer_target_dynamic_environment_map_face0), 0, true);

	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);

	rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_dynamic_reflect_copy);
	rasterizer_submit_stream_and_declaration_flush();

	real const x_offset = -1.0f / 640.0f;
	real const y_offset = -1.0f / 480.0f;
	real x0 = -1.0f + x_offset;
	real y0 = -1.0f + y_offset;
	real x1 = 1.0f + x_offset;
	real y1 = 1.0f + y_offset;

	s_dynamic_reflect_vertex texture_vertices[k_dynamic_reflect_vertex_count] =
	{
		{ { x0, y0, 1.0f, 1.0f } },
		{ { x1, y0, 1.0f, 1.0f } },
		{ { x0, y1, 1.0f, 1.0f } },
		{ { x1, y1, 1.0f, 1.0f } }
	};

	real u0 = (real)k_default_face_size;
	real v0 = 0.0f;
	real u1 = 0.0f;
	real v1 = (real)k_default_face_size;

	texture_vertices[0].texcoords[0].x = u0;
	texture_vertices[0].texcoords[0].y = v1;
	texture_vertices[1].texcoords[0].x = u1;
	texture_vertices[1].texcoords[0].y = v1;
	texture_vertices[2].texcoords[0].x = u0;
	texture_vertices[2].texcoords[0].y = v0;
	texture_vertices[3].texcoords[0].x = u1;
	texture_vertices[3].texcoords[0].y = v0;

	rasterizer_synchronize_textures();

	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLESTRIP);
	for (long vertex_index = 0; vertex_index < k_dynamic_reflect_vertex_count; vertex_index++)
	{
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, k_dynamic_reflect_texcoord_register, texture_vertices[vertex_index].texcoords[0].x, texture_vertices[vertex_index].texcoords[0].y, 0.0f, 1.0f);
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, texture_vertices[vertex_index].position.i, texture_vertices[vertex_index].position.j, 0.5f, 1.0f);
	}
	IDirect3DDevice8_End(global_d3d_device);

	rasterizer_submit_texture(0, NULL);
	rasterizer_set_vertex_shader(0);
#endif
}
