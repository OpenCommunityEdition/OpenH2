/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_fog.cpp"

/* ---------- globals */

/* the compiled shaders are not in the source */
extern DWORD const *const rasterizer_dx9_fog_shaders[_NUM_rasterizer_dx9_fog_shaders];

static IDirect3DPixelShader9 *local_fog_pixel_shaders[_NUM_rasterizer_dx9_fog_shaders];

/* ---------- public code */

/* Nobody calls it, so the names of the parameters are those of the Xbox version. Six of the eight are not used. */
bool rasterizer_fog_amazing_incredible_shit(void const *data, real zmin, real zmax, long mode, bool centered_adjustment, bool zmin_adjustment_allowed, bool zmax_adjustment_allowed, real *distance)
{
	*distance = zmin;

	match_assert(THIS_FILE, 46, global_window_parameters.camera.z_far>0.0f);

	zmin /= global_window_parameters.camera.z_far;
	zmax /= global_window_parameters.camera.z_far;

	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

	rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_set_texture_direct(2, global_rasterizer_data->gradients.index, 0, 0.0f);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);
	rasterizer_submit_stream_and_declaration_flush();

	real_vector4d zinfo;

	zinfo.i = zmin;
	zinfo.j = zmax;
	zinfo.k = zmax - zmin;
	zinfo.l = 0.0f;
	rasterizer_submit_pixel_shader_constants(0, &zinfo, 1, true);

	return true;
}

bool rasterizer_fog_initialize(void)
{
	if (!global_d3d_device)
	{
		return false;
	}

	bool success = true;

	for (long shader = 0; shader < _NUM_rasterizer_dx9_fog_shaders; shader++)
	{
		RASTERIZER_DX9_CALL(global_d3d_device->CreatePixelShader(rasterizer_dx9_fog_shaders[shader], &local_fog_pixel_shaders[shader]));
	}

	return success;
}

bool rasterizer_fog_dispose(void)
{
	bool success = true;

	for (long shader = 0; shader < _NUM_rasterizer_dx9_fog_shaders; shader++)
	{
		if (local_fog_pixel_shaders[shader])
		{
			/* an original bug: `Release` returns the references that are left, not whether it worked */
			success = success && local_fog_pixel_shaders[shader]->Release();
			local_fog_pixel_shaders[shader] = NULL;
		}
	}

	return success;
}

bool rasterizer_fog_set_pixel_shader(long shader)
{
	bool success = true;

	match_assert(THIS_FILE, 227, shader >= 0 && shader < _NUM_rasterizer_dx9_fog_shaders);
	RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_fog_pixel_shaders[shader]));

	return success;
}
