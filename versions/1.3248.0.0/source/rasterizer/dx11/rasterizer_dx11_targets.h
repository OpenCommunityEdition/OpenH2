#pragma once

struct ID3D11ShaderResourceView;
struct ID3D11RenderTargetView;

extern ID3D11ShaderResourceView *global_d3d_texture_render_primary;

enum
{
	_rasterizer_target_render_primary = 0,
	_rasterizer_target_z = 3,
	_rasterizer_target_sun_glow_primary = 16,
	_rasterizer_target_sun_glow_secondary,
	_rasterizer_target_z_texture = 24,
	_rasterizer_target_render_resolved = 39,
	k_rasterizer_target_count
};

ID3D11RenderTargetView *rasterizer_target_get_d3d_surface(long rasterizer_target);
ID3D11RenderTargetView *rasterizer_target_get_d3d_surface_mipmap(long rasterizer_target, long mipmap_index);
