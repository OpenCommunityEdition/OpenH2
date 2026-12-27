#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer_dx11_context.h"

#define global_d3d_device (*rasterizer_get_device_address())
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_widgets.cpp"

bool rasterizer_uses_reverse_z(void);
bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer);

enum
{
	_widget_shader_additive_simple,
	_widget_shader_opaque_flatshaded,
	_widget_shader_multiply,
	_widget_shader_light_volume,
	k_widget_shader_count
};

extern void const *rasterizer_widget[k_widget_shader_count];
extern size_t const rasterizer_widget_length[k_widget_shader_count];
extern char const *rasterizer_widget_name[k_widget_shader_count];
static ID3D11PixelShader *widget_pixel_shaders[k_widget_shader_count];
static ID3D11Buffer *widget_vertices_buffer;

void rasterizer_set_debug_object_name(ID3D11DeviceChild *object, char const *name);

enum e_rasterizer_widget_alpha_test
{
	_rasterizer_widget_alpha_test_none = 0,
	_rasterizer_widget_alpha_test_less,
	_rasterizer_widget_alpha_test_equal,
	_rasterizer_widget_alpha_test_less_equal,
	_rasterizer_widget_alpha_test_greater,
	_rasterizer_widget_alpha_test_not_equal,
	_rasterizer_widget_alpha_test_greater_equal,
	k_rasterizer_widget_alpha_test_count
};

/* ---------- structures */

struct s_widget_vertex
{
	real_point3d position;
	real_point2d texcoord;
	pixel32 color;
};

enum
{
	D3DTADDRESS_BORDER = 4,
	D3DCMP_LESS = 2,
	D3DCMP_EQUAL = 3,
	D3DCMP_GREATER = 5,
	D3DCMP_NOTEQUAL = 6
};

typedef void (*widget_render_proc)(long object_index, long widget_index);

struct s_widget_node_data
{
	long object_index;
	long widget_index;
	widget_render_proc render_proc;
};

__declspec(noinline) void rasterizer_widget_set_texture_stage(
	short stage,
	long texture_flags)
{
	if (TEST_FLAG(texture_flags, _rasterizer_widget_texture_clamp_bit))
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
	}
	else
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	}

	if (TEST_FLAG(texture_flags, _rasterizer_widget_texture_point_sample_bit))
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
	}
	else
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	}

	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, 0);
}

bool rasterizer_widget_set_texture_direct(
	short stage,
	bitmap_data *bitmap,
	long texture_flags)
{
	bool texture_missing= false;

	if (texture_cache_bitmap_precache(bitmap, 0.0f))
	{
		rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
	}
	else
	{
		texture_missing= true;
	}

	if (!texture_missing)
	{
		rasterizer_widget_set_texture_stage(stage, texture_flags);
	}

	return texture_missing;
}

void rasterizer_widget_set_texture_border_color(
	short stage,
	unsigned long color)
{
	rasterizer_submit_sampler_state(stage, D3DSAMP_BORDERCOLOR, color);
}

void widget_node_draw(byte *data)
{
	s_widget_node_data *node_data= (s_widget_node_data *)data;

	rasterizer_shader_submit_reset();
	node_data->render_proc(node_data->object_index, node_data->widget_index);
}

bool rasterizer_widget_set_texture(
	short stage,
	long bitmap_group_index,
	short bitmap_index,
	long texture_flags)
{
	bool texture_missing;

	match_assert(THIS_FILE, 340, global_d3d_device);

	if (bitmap_group_index != NONE)
	{
		texture_missing= rasterizer_set_texture_non_blocking(stage, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, bitmap_index);
	}
	else
	{
		texture_missing= rasterizer_set_texture_direct_non_blocking(stage, global_rasterizer_data->glow.index, bitmap_index);
	}

	if (!texture_missing)
	{
		rasterizer_widget_set_texture_stage(stage, texture_flags);
	}

	return texture_missing;
}

void rasterizer_widget_set_color(
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 395, global_d3d_device);
	match_assert(THIS_FILE, 396, color);
}

void rasterizer_widget_set_tint_factor(
	real tint_factor)
{
	match_assert(THIS_FILE, 415, global_d3d_device);
}

void rasterizer_widget_set_zbuffer_enable(
	bool zbuffer_enable)
{
	match_assert(THIS_FILE, 433, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_ZENABLE, zbuffer_enable ? D3DZB_TRUE : D3DZB_FALSE);
}

void rasterizer_widget_set_alpha_test(
	long alpha_test_type,
	real alpha_reference)
{
	match_assert(THIS_FILE, 449, alpha_test_type>=0 && alpha_test_type<k_rasterizer_widget_alpha_test_count);

	if (alpha_test_type == _rasterizer_widget_alpha_test_none)
	{
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	}
	else
	{
		long alpha_reference_value= real_to_long_round(alpha_reference * 255.0f);

		alpha_reference_value= PIN(alpha_reference_value, 0, 255);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, alpha_reference_value);

		switch (alpha_test_type)
		{
		case _rasterizer_widget_alpha_test_less:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_LESS);
			break;
		case _rasterizer_widget_alpha_test_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_EQUAL);
			break;
		case _rasterizer_widget_alpha_test_less_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_LESSEQUAL);
			break;
		case _rasterizer_widget_alpha_test_greater:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
			break;
		case _rasterizer_widget_alpha_test_not_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_NOTEQUAL);
			break;
		case _rasterizer_widget_alpha_test_greater_equal:
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
			break;
		default:
			match_unreachable(THIS_FILE, 490);
		}
	}
}

void rasterizer_widget_set_sample_alpha(
	long sample_alpha_type)
{
	switch (sample_alpha_type)
	{
	case _rasterizer_widget_sample_alpha_none:
		break;
	case _rasterizer_widget_sample_alpha_to_coverage:
		break;
	case _rasterizer_widget_sample_alpha_to_coverage_and_one:
		break;
	default:
		match_unreachable(THIS_FILE, 523);
	}
}

void rasterizer_widget_set_stipple(
	real stipple_value)
{
	rasterizer_submit_stipple(stipple_value);
}

void rasterizer_widget_draw_sprite3d(
	real_point3d const *point,
	real radius,
	real scale,
	unsigned long color)
{
	real_vector4d center;
	real_vector2d axes;

	match_assert(THIS_FILE, 623, point);
	match_assert(THIS_FILE, 624, global_d3d_device);

	if (radius > 0.0f)
		rasterizer_widget_project_billboard(point, radius, &center, &axes);
}

void rasterizer_widget_draw_sprite3d_rotated(
	real_point3d const *point,
	real radius_x,
	real radius_y,
	real cos_theta,
	real sin_theta,
	unsigned long color)
{
	real_vector4d center;
	real_vector2d scale;

	match_assert(THIS_FILE, 664, point);
	match_assert(THIS_FILE, 665, global_d3d_device);

	if (radius_x > 0.0f && radius_y > 0.0f && rasterizer_widget_project_billboard(point, 1.0f, &center, &scale))
	{
		match_display_assert(THIS_FILE, 669, (real)fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon, "fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon", true);

		s_widget_vertex vertices[4];

		vertices[0].color= vertices[1].color= vertices[2].color= vertices[3].color= color;
		vertices[0].texcoord.x= 1.0f;
		vertices[0].texcoord.y= 0.0f;
		vertices[0].position.x= center.i + (radius_x*cos_theta - radius_y*sin_theta)*scale.i;
		vertices[0].position.y= center.j - (radius_x*sin_theta + radius_y*cos_theta)*scale.j;
		vertices[0].position.z= center.k;
		vertices[2].texcoord.x= 1.0f;
		vertices[2].texcoord.y= 1.0f;
		vertices[2].position.x= center.i + (radius_x*cos_theta + radius_y*sin_theta)*scale.i;
		vertices[2].position.y= center.j - (radius_x*sin_theta - radius_y*cos_theta)*scale.j;
		vertices[2].position.z= center.k;
		vertices[3].texcoord.x= 0.0f;
		vertices[3].texcoord.y= 1.0f;
		vertices[3].position.x= center.i - (radius_x*cos_theta - radius_y*sin_theta)*scale.i;
		vertices[3].position.y= center.j + (radius_x*sin_theta + radius_y*cos_theta)*scale.j;
		vertices[3].position.z= center.k;
		vertices[1].texcoord.x= 0.0f;
		vertices[1].texcoord.y= 0.0f;
		vertices[1].position.x= center.i - (radius_x*cos_theta + radius_y*sin_theta)*scale.i;
		vertices[1].position.y= center.j + (radius_x*sin_theta - radius_y*cos_theta)*scale.j;
		vertices[1].position.z= center.k;
		rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(s_widget_vertex), widget_vertices_buffer);

	}
}

void rasterizer_widget_draw_sprite3d_rotated2(
	real_point3d const *point,
	real depth,
	real radius_x,
	real radius_y,
	real cos_theta,
	real sin_theta,
	unsigned long color)
{
	real_vector4d center;
	real_vector2d scale;

	match_assert(THIS_FILE, 757, point);
	match_assert(THIS_FILE, 758, global_d3d_device);

	if (radius_x > 0.0f && radius_y > 0.0f && rasterizer_widget_project_billboard(point, 1.0f, &center, &scale))
	{
		center.k= rasterizer_distance_to_z_value(depth, _rasterizer_z_value_z_buffer);
		center.l= rasterizer_distance_to_z_value(depth, _rasterizer_z_value_w_buffer);

		match_display_assert(THIS_FILE, 765, (real)fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon, "fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon", true);

	}
}

void rasterizer_widget_draw_triangle(
	real_point3d const *points,
	real_vector2d const *texcoords,
	real_vector2d const *secondary_texcoords,
	unsigned long const *colors)
{
	match_assert(THIS_FILE, 805, points);
	match_assert(THIS_FILE, 806, texcoords);
	match_assert(THIS_FILE, 807, global_d3d_device);
}

void rasterizer_widget_end(void)
{
}

long rasterizer_widget_submit_occlusion_test(
	real_point3d const *point,
	real radius,
	long index)
{
	long occlusion_pixels;

	match_vassert(THIS_FILE, 894, false, "BAD PROGRAMMER!!");
	occlusion_pixels= 0;

	return occlusion_pixels;
}

long rasterizer_widget_get_occlusion_test_result(
	long index)
{
	long occlusion_test_result;

	match_vassert(THIS_FILE, 964, false, "BAD PROGRAMMER!!");
	occlusion_test_result= 0;

	return occlusion_test_result;
}

bool rasterizer_widget_project_billboard(
	real_point3d const *point,
	real radius,
	real_vector4d *projected_center,
	real_vector2d *projected_axes)
{
	bool result= false;

	if (radius > 0.0f)
	{
		real x;
		real y;
		real dx;
		real dy;
		real z;
		real w;

		{
			real_point3d p_view;

			matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, point, &p_view);
			x= global_window_parameters.projection.projection_matrix[0][0] * p_view.x + global_window_parameters.projection.projection_matrix[1][0] * p_view.y + global_window_parameters.projection.projection_matrix[2][0] * p_view.z + global_window_parameters.projection.projection_matrix[3][0];
			y= global_window_parameters.projection.projection_matrix[0][1] * p_view.x + global_window_parameters.projection.projection_matrix[1][1] * p_view.y + global_window_parameters.projection.projection_matrix[2][1] * p_view.z + global_window_parameters.projection.projection_matrix[3][1];
			z= global_window_parameters.projection.projection_matrix[0][2] * p_view.x + global_window_parameters.projection.projection_matrix[1][2] * p_view.y + global_window_parameters.projection.projection_matrix[2][2] * p_view.z + global_window_parameters.projection.projection_matrix[3][2];
			w= global_window_parameters.projection.projection_matrix[0][3] * p_view.x + global_window_parameters.projection.projection_matrix[1][3] * p_view.y + global_window_parameters.projection.projection_matrix[2][3] * p_view.z + global_window_parameters.projection.projection_matrix[3][3];

			dx= global_window_parameters.projection.projection_matrix[0][0] * radius;
			dy= global_window_parameters.projection.projection_matrix[1][1] * radius;
		}

		if (z > 0.0f)
		{
			projected_center->i= x / w;
			projected_center->j= y / w;
			real depth = z / w;
			if (rasterizer_uses_reverse_z())
			{
				real z_near = global_window_parameters.camera.z_near;
				real z_far = global_window_parameters.camera.z_far;
				depth = 1.0f - z_far / (z_far - z_near) + (z_far * z_near / (z_far - z_near)) / w;
			}
			projected_center->k = MIN(1.0f, depth);
			projected_center->l= 1.0f;
			projected_axes->i= dx / w;
			projected_axes->j= dy / w;
			result= true;
		}
	}

	return result;
}

void rasterizer_widget_submit(
	long object_index,
	long widget_index,
	real_point3d const *centroid,
	widget_render_proc render_proc,
	char const *name)
{
	static bool warned= false;

	if (render_proc)
	{
		s_rasterizer_transparent_node *node= rasterizer_transparent_geometry_new_node();

		match_assert(THIS_FILE, 94, centroid);

		if (node)
		{
			s_widget_node_data *node_data= (s_widget_node_data *)node->render_func_data;
			real_vector3d forward;

			match_assert(THIS_FILE, 101, sizeof(s_widget_node_data)<=k_rasterizer_transparent_node_data_size);

			vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);
			node->sort_layer= _transparent_sort_layer_default;
			node->z_sort= -(forward.i * global_window_parameters.camera.forward.i + forward.j * global_window_parameters.camera.forward.j + forward.k * global_window_parameters.camera.forward.k);
			node->render_func= widget_node_draw;
			node->centroid= *centroid;
			if (global_rasterizer_state.transparent_node_names_enabled)
			{
				csstrnzcpy(node->name, name, sizeof(node->name));
			}

			node_data->object_index= object_index;
			node_data->widget_index= widget_index;
			node_data->render_proc= render_proc;
		}
		else if (!warned)
		{
			error(_error_silent, "### ERROR too many transparent geometry groups");
			warned= true;
		}
	}
}

void rasterizer_widget_set_light_volume_shader(void)
{
	rasterizer_get_context()->PSSetShader(widget_pixel_shaders[_widget_shader_light_volume], NULL, 0);
}

void rasterizer_widgets_dispose(void)
{
	if (widget_vertices_buffer)
	{
		widget_vertices_buffer->Release();
		widget_vertices_buffer = NULL;
	}

	for (long i = 0; i < k_widget_shader_count; i++)
	{
		if (widget_pixel_shaders[i])
		{
			widget_pixel_shaders[i]->Release();
			widget_pixel_shaders[i] = NULL;
		}
	}
}

void rasterizer_widgets_initialize(void)
{
	bool success = true;
	for (long i = 0; i < k_widget_shader_count; i++)
	{
		HRESULT result = global_d3d->CreatePixelShader(rasterizer_widget[i], rasterizer_widget_length[i], NULL, &widget_pixel_shaders[i]);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreatePixelShader(rasterizer_widget[i], rasterizer_widget_length[i], NULL, &local_pixel_shaders[i])");
		rasterizer_set_debug_object_name(widget_pixel_shaders[i], rasterizer_widget_name[i]);
	}

	D3D11_BUFFER_DESC desc;
	desc.ByteWidth = 4 * sizeof(s_widget_vertex);
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;
	HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &widget_vertices_buffer);
	success = success && result >= 0;
	if (!success)
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &vertices_buffer)");
}

void rasterizer_widget_draw_quad(
	real_point3d const *points,
	real_vector2d const *texcoords,
	real_vector2d const *secondary_texcoords,
	unsigned long const *colors)
{
	match_assert(THIS_FILE, 842, points);
	match_assert(THIS_FILE, 843, texcoords);
	match_assert(THIS_FILE, 844, global_d3d_device);

	s_widget_vertex vertices[4];
	for (long i = 0; i < 4; i++)
	{
		vertices[i].position = points[i];
		vertices[i].texcoord.x = texcoords[i].i;
		vertices[i].texcoord.y = texcoords[i].j;
		vertices[i].color = colors[i];
	}
	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(s_widget_vertex), widget_vertices_buffer);
}
