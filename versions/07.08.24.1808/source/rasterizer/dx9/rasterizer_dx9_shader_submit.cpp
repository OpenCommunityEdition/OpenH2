/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_stipple.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_shader_submit.cpp"

enum
{
	k_maximum_render_states = 256,
	k_maximum_samplers = 8,
	k_maximum_sampler_states = 12
};

/* ---------- types */

struct s_shader_submit_globals
{
	unsigned long cached_render_states[k_maximum_render_states];
	unsigned long cached_sampler_states[k_maximum_samplers][k_maximum_sampler_states];
	real stipple_value;
	long submitted_sampler_state_count;
	long requested_sampler_state_count;
};

/* ---------- globals */

/* The states that the device is asked for: all of Direct3D 9 up to D3DRS_BLENDOPALPHA. */
static D3DRENDERSTATETYPE k_render_states[]=
{
	D3DRS_ZENABLE,
	D3DRS_FILLMODE,
	D3DRS_SHADEMODE,
	D3DRS_ZWRITEENABLE,
	D3DRS_ALPHATESTENABLE,
	D3DRS_LASTPIXEL,
	D3DRS_SRCBLEND,
	D3DRS_DESTBLEND,
	D3DRS_CULLMODE,
	D3DRS_ZFUNC,
	D3DRS_ALPHAREF,
	D3DRS_ALPHAFUNC,
	D3DRS_DITHERENABLE,
	D3DRS_ALPHABLENDENABLE,
	D3DRS_FOGENABLE,
	D3DRS_SPECULARENABLE,
	D3DRS_FOGCOLOR,
	D3DRS_FOGTABLEMODE,
	D3DRS_FOGSTART,
	D3DRS_FOGEND,
	D3DRS_FOGDENSITY,
	D3DRS_RANGEFOGENABLE,
	D3DRS_STENCILENABLE,
	D3DRS_STENCILFAIL,
	D3DRS_STENCILZFAIL,
	D3DRS_STENCILPASS,
	D3DRS_STENCILFUNC,
	D3DRS_STENCILREF,
	D3DRS_STENCILMASK,
	D3DRS_STENCILWRITEMASK,
	D3DRS_TEXTUREFACTOR,
	D3DRS_WRAP0,
	D3DRS_WRAP1,
	D3DRS_WRAP2,
	D3DRS_WRAP3,
	D3DRS_WRAP4,
	D3DRS_WRAP5,
	D3DRS_WRAP6,
	D3DRS_WRAP7,
	D3DRS_CLIPPING,
	D3DRS_LIGHTING,
	D3DRS_AMBIENT,
	D3DRS_FOGVERTEXMODE,
	D3DRS_COLORVERTEX,
	D3DRS_LOCALVIEWER,
	D3DRS_NORMALIZENORMALS,
	D3DRS_DIFFUSEMATERIALSOURCE,
	D3DRS_SPECULARMATERIALSOURCE,
	D3DRS_AMBIENTMATERIALSOURCE,
	D3DRS_EMISSIVEMATERIALSOURCE,
	D3DRS_VERTEXBLEND,
	D3DRS_CLIPPLANEENABLE,
	D3DRS_POINTSIZE,
	D3DRS_POINTSIZE_MIN,
	D3DRS_POINTSPRITEENABLE,
	D3DRS_POINTSCALEENABLE,
	D3DRS_POINTSCALE_A,
	D3DRS_POINTSCALE_B,
	D3DRS_POINTSCALE_C,
	D3DRS_MULTISAMPLEANTIALIAS,
	D3DRS_MULTISAMPLEMASK,
	D3DRS_PATCHEDGESTYLE,
	D3DRS_DEBUGMONITORTOKEN,
	D3DRS_POINTSIZE_MAX,
	D3DRS_INDEXEDVERTEXBLENDENABLE,
	D3DRS_COLORWRITEENABLE,
	D3DRS_TWEENFACTOR,
	D3DRS_BLENDOP,
	D3DRS_POSITIONDEGREE,
	D3DRS_NORMALDEGREE,
	D3DRS_SCISSORTESTENABLE,
	D3DRS_SLOPESCALEDEPTHBIAS,
	D3DRS_ANTIALIASEDLINEENABLE,
	D3DRS_MINTESSELLATIONLEVEL,
	D3DRS_MAXTESSELLATIONLEVEL,
	D3DRS_ADAPTIVETESS_X,
	D3DRS_ADAPTIVETESS_Y,
	D3DRS_ADAPTIVETESS_Z,
	D3DRS_ADAPTIVETESS_W,
	D3DRS_ENABLEADAPTIVETESSELLATION,
	D3DRS_TWOSIDEDSTENCILMODE,
	D3DRS_CCW_STENCILFAIL,
	D3DRS_CCW_STENCILZFAIL,
	D3DRS_CCW_STENCILPASS,
	D3DRS_CCW_STENCILFUNC,
	D3DRS_COLORWRITEENABLE1,
	D3DRS_COLORWRITEENABLE2,
	D3DRS_COLORWRITEENABLE3,
	D3DRS_BLENDFACTOR,
	D3DRS_SRGBWRITEENABLE,
	D3DRS_DEPTHBIAS,
	D3DRS_WRAP8,
	D3DRS_WRAP9,
	D3DRS_WRAP10,
	D3DRS_WRAP11,
	D3DRS_WRAP12,
	D3DRS_WRAP13,
	D3DRS_WRAP14,
	D3DRS_WRAP15,
	D3DRS_SEPARATEALPHABLENDENABLE,
	D3DRS_SRCBLENDALPHA,
	D3DRS_DESTBLENDALPHA,
	D3DRS_BLENDOPALPHA,
};

static s_shader_submit_globals g_shader_submit_globals;

/* ---------- public code */

void rasterizer_submit_renderstate(
	unsigned long state,
	unsigned long value)
{
	if (g_shader_submit_globals.cached_render_states[state] != value)
	{
		g_shader_submit_globals.cached_render_states[state]= value;
		global_d3d_device->SetRenderState((D3DRENDERSTATETYPE)state, value);
	}
}

unsigned long rasterizer_get_renderstate(
	unsigned long state)
{
	return g_shader_submit_globals.cached_render_states[state];
}

void rasterizer_submit_stipple(
	real stipple_value)
{
	match_assert(THIS_FILE, 235, stipple_value>=0.0f && stipple_value<=1.0f);

	if (!realcmp(g_shader_submit_globals.stipple_value, stipple_value))
	{
		unsigned long const *stipple_pattern= rasterizer_get_stipple_pattern(stipple_value);
		match_assert(THIS_FILE, 242, stipple_pattern);

		g_shader_submit_globals.stipple_value= stipple_value;
	}
}

void rasterizer_submit_sampler_state(
	unsigned long sampler_stage,
	unsigned long state,
	unsigned long value)
{
	match_assert(THIS_FILE, 280, sampler_stage >= 0 && sampler_stage < NUMBEROF(g_shader_submit_globals.cached_sampler_states));
	match_assert(THIS_FILE, 282, state > 0 && state < NUMBEROF(g_shader_submit_globals.cached_sampler_states[0]));

	g_shader_submit_globals.requested_sampler_state_count++;
	if (g_shader_submit_globals.cached_sampler_states[sampler_stage][state] != value)
	{
		g_shader_submit_globals.cached_sampler_states[sampler_stage][state]= value;
		global_d3d_device->SetSamplerState(sampler_stage, (D3DSAMPLERSTATETYPE)state, value);
		g_shader_submit_globals.submitted_sampler_state_count++;
	}
}

/* After something else has used the device: takes the states that it has now. */
void rasterizer_shader_submit_refresh(void)
{
	for (long i= 0; i < NUMBEROF(k_render_states); i++)
	{
		global_d3d_device->GetRenderState(k_render_states[i], &g_shader_submit_globals.cached_render_states[k_render_states[i]]);
	}

	for (i= 0; i < k_maximum_samplers; i++)
	{
		for (long state= 1; state < k_maximum_sampler_states; state++)
		{
			global_d3d_device->GetSamplerState(i, (D3DSAMPLERSTATETYPE)state, &g_shader_submit_globals.cached_sampler_states[i][state]);
		}
	}

	rasterizer_submit_refresh();
	rasterizer_shader_constants_restore();
}

void rasterizer_shader_submit_initialize(void)
{
	for (long i= 0; i < NUMBEROF(k_render_states); i++)
	{
		global_d3d_device->GetRenderState(k_render_states[i], &g_shader_submit_globals.cached_render_states[k_render_states[i]]);
	}

	for (i= 0; i < k_maximum_samplers; i++)
	{
		for (long state= 1; state < k_maximum_sampler_states; state++)
		{
			global_d3d_device->GetSamplerState(i, (D3DSAMPLERSTATETYPE)state, &g_shader_submit_globals.cached_sampler_states[i][state]);
		}
	}

	rasterizer_submit_reset();
	rasterizer_shader_constants_restore();
}
