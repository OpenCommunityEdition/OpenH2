#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/rasterizer_stipple.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_shader_submit.cpp"

enum
{
	k_maximum_render_states = 256,
	k_maximum_samplers = 8,
	k_maximum_sampler_states = 12,
	k_render_state_count = 32
};

struct s_shader_submit_globals
{
	unsigned long cached_render_states[k_maximum_render_states];
	unsigned long cached_sampler_states[k_maximum_samplers][k_maximum_sampler_states];
	real stipple_value;
	long unknown584;
	long requested_sampler_state_count;
	long submitted_sampler_state_count;
};

struct s_render_state
{
	unsigned long state;
	void *storage;
	void (*set)(unsigned long value, void *storage);
	void *unknown18;
	bool *dirty;
};

struct D3D11_SAMPLER_DESC
{
	unsigned long Filter;
	unsigned long AddressU;
	unsigned long AddressV;
	unsigned long AddressW;
	real MipLODBias;
	unsigned long MaxAnisotropy;
	unsigned long ComparisonFunc;
	real BorderColor[4];
	real MinLOD;
	real MaxLOD;
};

static s_shader_submit_globals g_shader_submit_globals;
extern s_render_state g_render_states[k_render_state_count];
extern bool g_reversed_depth;
extern unsigned long g_max_anisotropy;
extern unsigned long g_sampler_count;
extern D3D11_SAMPLER_DESC g_sampler_descriptions[k_maximum_samplers];

void rasterizer_submit_renderstate(unsigned long state, unsigned long value)
{
	if ((state == D3DRS_DEPTHBIAS || state == D3DRS_SLOPESCALEDEPTHBIAS) && g_reversed_depth)
	{
		*(real *)&value = -*(real *)&value;
	}
	if (state == D3DRS_ZFUNC && g_reversed_depth && value == D3DCMP_LESSEQUAL)
	{
		value = D3DCMP_GREATEREQUAL;
	}

	if (g_shader_submit_globals.cached_render_states[state] != value)
	{
		g_shader_submit_globals.cached_render_states[state] = value;
		for (size_t i = 0; i < NUMBEROF(g_render_states); i++)
		{
			s_render_state *entry = &g_render_states[i];
			if (entry->state == state)
			{
				entry->set(value, entry->storage);
				*entry->dirty = true;
				break;
			}
		}
	}
}

enum
{
	D3D11_FILTER_MIN_MAG_MIP_LINEAR = 0x15,
	D3D11_FILTER_ANISOTROPIC = 0x55,
	D3DTEXF_ANISOTROPIC = 3
};

static long const k_filter_shifts[] = { 2, 4, 0 };

void rasterizer_set_sampler_state(unsigned long sampler_stage, D3DSAMPLERSTATETYPE state, unsigned long value)
{
	g_sampler_count = MAX(g_sampler_count, sampler_stage + 1);
	D3D11_SAMPLER_DESC *desc = &g_sampler_descriptions[sampler_stage];

	switch (state)
	{
	case D3DSAMP_ADDRESSU:
		desc->AddressU = value;
		break;
	case D3DSAMP_ADDRESSV:
		desc->AddressV = value;
		break;
	case D3DSAMP_ADDRESSW:
		desc->AddressW = value;
		break;
	case D3DSAMP_BORDERCOLOR:
		desc->BorderColor[0] = ((value >> 16) & 255) / 255.0f;
		desc->BorderColor[1] = ((value >> 8) & 255) / 255.0f;
		desc->BorderColor[2] = (value & 255) / 255.0f;
		desc->BorderColor[3] = (value >> 24) / 255.0f;
		break;
	case D3DSAMP_MAGFILTER:
	case D3DSAMP_MINFILTER:
	case D3DSAMP_MIPFILTER:
		if (value >= D3DTEXF_ANISOTROPIC)
		{
			desc->Filter = D3D11_FILTER_ANISOTROPIC;
		}
		else
		{
			if (desc->Filter == D3D11_FILTER_ANISOTROPIC)
			{
				desc->Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
			}
			long shift = k_filter_shifts[state - D3DSAMP_MAGFILTER];
			desc->Filter = (desc->Filter & ~(3 << shift)) | ((MAX(value, 1u) - 1) << shift);
		}
		break;
	case D3DSAMP_MIPMAPLODBIAS:
		desc->MipLODBias = *(real *)&value;
		break;
	case D3DSAMP_MAXMIPLEVEL:
		desc->MaxLOD = (real)value;
		break;
	case D3DSAMP_MAXANISOTROPY:
		desc->MaxAnisotropy = value;
		break;
	default:
		match_unreachable(THIS_FILE, 777);
	}

	if (g_max_anisotropy)
	{
		desc->MaxAnisotropy = g_max_anisotropy;
	}
}

void rasterizer_submit_stipple(
	real stipple_value)
{
	match_assert(THIS_FILE, 687, stipple_value>=0.0f && stipple_value<=1.0f);

	if (!((real)fabs(g_shader_submit_globals.stipple_value - stipple_value) < k_real_epsilon))
	{
		unsigned long const *stipple_pattern= rasterizer_get_stipple_pattern(stipple_value);
		match_assert(THIS_FILE, 694, stipple_pattern);

		g_shader_submit_globals.stipple_value= stipple_value;
	}
}

void rasterizer_submit_sampler_state(
	unsigned long sampler_stage,
	unsigned long state,
	unsigned long value)
{
	match_assert(THIS_FILE, 789, sampler_stage >= 0 && sampler_stage < NUMBEROF(g_shader_submit_globals.cached_sampler_states));
	match_assert(THIS_FILE, 791, state > 0 && state < NUMBEROF(g_shader_submit_globals.cached_sampler_states[0]));

	g_shader_submit_globals.requested_sampler_state_count++;
	if (g_shader_submit_globals.cached_sampler_states[sampler_stage][state] != value)
	{
		g_shader_submit_globals.cached_sampler_states[sampler_stage][state]= value;
		rasterizer_set_sampler_state(sampler_stage, (D3DSAMPLERSTATETYPE)state, value);
		g_shader_submit_globals.submitted_sampler_state_count++;
	}
}

bool rasterizer_uses_reverse_z(void)
{
	return g_reversed_depth;
}
