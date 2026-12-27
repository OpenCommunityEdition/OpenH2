#ifdef _XBOX

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_stipple.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_shader_submit.cpp"

enum
{
	k_maximum_shader_submit_textures = 4
};

/* ---------- structures */

struct s_shader_submit_globals
{
	unsigned long render_states[D3DRS_MAX];
	real stipple_value;
	void *textures[k_maximum_shader_submit_textures];
};

/* ---------- globals */

static s_shader_submit_globals g_shader_submit_globals;

/* ---------- public code */

void rasterizer_submit_renderstate(
	unsigned long state,
	unsigned long value)
{
	match_assert(THIS_FILE, 115, state>=0 && state<D3DRS_MAX);
	match_assert(THIS_FILE, 122, !(state>=D3DRS_PS_MIN && state<D3DRS_PS_MAX));

	g_shader_submit_globals.render_states[state] = value;
	D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state, value);
}

void rasterizer_submit_stipple(
	real stipple_value)
{
	match_assert(THIS_FILE, 134, stipple_value>=0.0f && stipple_value<=1.0f);

	if (!realcmp(g_shader_submit_globals.stipple_value, stipple_value))
	{
		unsigned long const *stipple_pattern = rasterizer_get_stipple_pattern(stipple_value);
		match_assert(THIS_FILE, 139, stipple_pattern);

		D3DDevice::SetStipple(stipple_pattern);
		g_shader_submit_globals.stipple_value = stipple_value;
	}
}

void rasterizer_submit_texture_stage_state(
	unsigned long texture_stage,
	unsigned long state,
	unsigned long value)
{
	match_assert(THIS_FILE, 150, state>=0 && state<D3DTSS_MAX);
	match_assert(THIS_FILE, 151, texture_stage>=0 && texture_stage<NUMBEROF(g_shader_submit_globals.textures));

	if (state == D3DTSS_MIPMAPLODBIAS && rasterizer_screenshot_in_progress())
	{
		*(real *)&value += rasterizer_screenshot_mipmap_lod_bias();
	}

	D3DDevice::SetTextureStageState(texture_stage, (D3DTEXTURESTAGESTATETYPE)state, value);
}

#else

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"

/* ---------- code */

void rasterizer_submit_renderstate(unsigned long state, unsigned long value)
{
}

void rasterizer_submit_stipple(real stipple_value)
{
}

#endif // _XBOX
