/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cutscene/cinematics.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "saved_games/game_state.h"
#include "shaders/shader_definitions.h"

#ifndef TAG_BUILD
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_porn_dof.cpp"

enum
{
	k_supablur_texture_stage_count = 4
};

/* ---------- structures */

struct s_rasterizer_bloom_override
{
	bool enabled;
	bool reset;
	real blur_amount;
	real threshold;
	real brightness;
	real box_factor;
	real max_factor;
	bool silver_bullet;
	bool only;
	bool high_res;
	real brightness_alpha;
	real max_factor_alpha;
};

/* ---------- prototypes */

void rasterizer_bloom_override_globals_reset(void);
#ifndef TAG_BUILD
static void rasterizer_supablur_set_default_pixel_shader(real max_factor, real max_factor_alpha);
#endif

/* ---------- globals */

s_rasterizer_bloom_override *g_rasterizer_bloom_override;

/* ---------- code */

void rasterizer_bloom_override_globals_reset(void)
{
	match_assert(THIS_FILE, 53, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->enabled = false;
	g_rasterizer_bloom_override->reset = false;
	g_rasterizer_bloom_override->blur_amount = -1.0f;
	g_rasterizer_bloom_override->threshold = -1.0f;
	g_rasterizer_bloom_override->brightness = -1.0f;
	g_rasterizer_bloom_override->box_factor = -1.0f;
	g_rasterizer_bloom_override->max_factor = -1.0f;
	g_rasterizer_bloom_override->silver_bullet = true;
	g_rasterizer_bloom_override->only = false;
	g_rasterizer_bloom_override->brightness_alpha = -1.0f;
	g_rasterizer_bloom_override->max_factor_alpha = -1.0f;
	g_rasterizer_bloom_override->high_res = false;
}

void rasterizer_bloom_override_globals_initialize(void)
{
	g_rasterizer_bloom_override = (s_rasterizer_bloom_override *)game_state_malloc("bloom globals", NULL, sizeof(s_rasterizer_bloom_override));
	rasterizer_bloom_override_globals_reset();
}

void rasterizer_bloom_override_globals_initialize_for_new_map(void)
{
#ifdef TAG_BUILD
	if (!g_rasterizer_bloom_override)
	{
		g_rasterizer_bloom_override = (s_rasterizer_bloom_override *)match_malloc(THIS_FILE, 81, sizeof(s_rasterizer_bloom_override));
	}

#endif
	rasterizer_bloom_override_globals_reset();
}

void rasterizer_bloom_override_enabled(bool enabled)
{
	match_assert(THIS_FILE, 90, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->enabled = enabled;
}

void rasterizer_bloom_override_reset(bool reset)
{
	match_assert(THIS_FILE, 97, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->reset = reset;
}

void rasterizer_bloom_override_blur_amount(real blur_amount)
{
	match_assert(THIS_FILE, 104, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->blur_amount = blur_amount;
}

void rasterizer_bloom_override_threshold(real threshold)
{
	match_assert(THIS_FILE, 111, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->threshold = threshold;
}

void rasterizer_bloom_override_brightness(real brightness)
{
	match_assert(THIS_FILE, 118, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->brightness = brightness;
}

void rasterizer_bloom_override_box_factor(real box_factor)
{
	match_assert(THIS_FILE, 125, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->box_factor = box_factor;
}

void rasterizer_bloom_override_max_factor(real max_factor)
{
	match_assert(THIS_FILE, 132, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->max_factor = max_factor;
}

void rasterizer_bloom_override_silver_bullet(bool silver_bullet)
{
	match_assert(THIS_FILE, 139, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->silver_bullet = silver_bullet;
}

void rasterizer_bloom_override_only(bool only)
{
	match_assert(THIS_FILE, 146, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->only = only;
}

void rasterizer_bloom_override_high_res(bool high_res)
{
	match_assert(THIS_FILE, 153, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->high_res = high_res;
}

void rasterizer_bloom_override_brightness_alpha(real brightness_alpha)
{
	match_assert(THIS_FILE, 160, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->brightness_alpha = brightness_alpha;
}

void rasterizer_bloom_override_max_factor_alpha(real max_factor_alpha)
{
	match_assert(THIS_FILE, 167, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->max_factor_alpha = max_factor_alpha;
}

#ifndef TAG_BUILD

long rasterizer_supablur(
	real blur_amount,
	real intensity,
	real box_factor,
	long source_target,
	long scratch_target1,
	long scratch_target2,
	long destination_target,
	bool set_default_pixel_shader,
	bool full_target,
	real max_factor,
	real max_factor_alpha)
{
	real const scale = 2.0f;
	real blurred = 0.0f;
	long pass_index = 0;

	match_assert(THIS_FILE, 330, scratch_target1!=scratch_target2);

	if (scratch_target2 == NONE)
	{
		scratch_target2 = source_target;
	}

	if (set_default_pixel_shader)
	{
		rasterizer_supablur_set_default_pixel_shader(max_factor, max_factor_alpha);
	}

	while (blur_amount > blurred)
	{
		real amount = PIN(blur_amount - blurred, 0.0f, 1.0f);

		if (amount > 0.0f)
		{
			for (long stage = 0; stage < k_supablur_texture_stage_count; stage++)
			{
				rasterizer_set_target_as_texture((short)stage, (short)source_target, 0);
				rasterizer_set_texture_stage_usage(stage, _texture_stage_usage_target_linear);
			}
			rasterizer_fullscreen_quad_draw2(scratch_target1, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, intensity * amount, 1.0f, 4, full_target, false);

			source_target = scratch_target1;
			scratch_target1 = scratch_target2;
			scratch_target2 = source_target;
		}

		/* an original bug: this is never true, probably % 2 was meant; box_factor lowers the gain of every pass */
		if (pass_index % 1 == 1)
		{
			intensity = intensity * scale;
		}
		else
		{
			intensity *= scale * box_factor + (1.0f - box_factor);
		}

		blurred += 1.0f;
		pass_index++;
	}

	if (destination_target != NONE && destination_target != source_target)
	{
		rasterizer_fullscreen_quad_copy_rendertarget(source_target, destination_target);
		source_target = destination_target;
	}

	return source_target;
}

static void rasterizer_supablur_set_default_pixel_shader(real max_factor, real max_factor_alpha)
{
	long combiner_count = 1;

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);

	max_factor = PIN(max_factor, 0.0f, 1.0f);
	max_factor_alpha = PIN(max_factor_alpha, 0.0f, 1.0f);

	if (max_factor_alpha > 0.0f)
	{
		unsigned long factor = real_alpha_to_pixel32(PIN(0.5f * max_factor_alpha + 0.5f, 0.0f, 1.0f));

		pixel_shader.definition.PSConstant1[2] = factor;
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
		combiner_count = MAX(3, combiner_count);
	}
	else
	{
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
		combiner_count = MAX(3, combiner_count);
	}

	if (max_factor > 0.0f)
	{
		unsigned long factor = real_intensity_to_pixel32(max_factor);

		pixel_shader.definition.PSConstant0[1] = factor;
		pixel_shader.definition.PSConstant0[4] = factor;
		pixel_shader.definition.PSConstant0[7] = factor;
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_T2, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T3);
		pixel_shader.definition.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSRGBInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSRGBInputs[7] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_ZERO);
		combiner_count = MAX(8, combiner_count);
	}
	else
	{
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		combiner_count = MAX(3, combiner_count);
	}

	pixel_shader.definition.PSCombinerCount = combiner_count | PS_COMBINERCOUNT_UNIQUE_C0 << 8 | PS_COMBINERCOUNT_UNIQUE_C1 << 8;
	rasterizer_submit_pixel_shader(&pixel_shader);
}

long rasterizer_supazoom(
	long pass_count,
	real zoom,
	real constant0,
	real constant1,
	long source_target,
	long scratch_target1,
	long scratch_target2,
	long destination_target,
	bool set_default_pixel_shader,
	bool full_target,
	real max_factor)
{
	real const scale = 2.0f;
	real zoom_amount = 0.01666f * zoom;
	long pass_index;

	match_assert(THIS_FILE, 422, scratch_target1!=scratch_target2);

	if (scratch_target2 == NONE)
	{
		scratch_target2 = source_target;
	}

	if (set_default_pixel_shader)
	{
		rasterizer_supablur_set_default_pixel_shader(max_factor, 0.0f);
	}

	for (pass_index = 0; pass_index < pass_count; pass_index++)
	{
		long stage;
		real zoom_offsets[4] = { zoom_amount, 0.33f * zoom_amount, -0.33f * zoom_amount, -zoom_amount };

		for (stage = 0; stage < k_supablur_texture_stage_count; stage++)
		{
			rasterizer_set_target_as_texture((short)stage, (short)source_target, 0);
			rasterizer_set_texture_stage_usage(stage, _texture_stage_usage_target_linear);
		}
		rasterizer_fullscreen_quad_draw2_with_zoom(scratch_target1, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, zoom_offsets, constant0, constant1, full_target, NULL);

		source_target = scratch_target1;
		scratch_target1 = scratch_target2;
		scratch_target2 = source_target;

		zoom_amount = zoom_amount * scale;
	}

	if (destination_target != NONE && destination_target != source_target)
	{
		rasterizer_fullscreen_quad_copy_rendertarget(source_target, destination_target);
		source_target = destination_target;
	}

	return source_target;
}

void rasterizer_bloom(
	real blur_amount,
	real threshold,
	real brightness,
	real box_factor,
	real max_factor,
	bool silver_bullet,
	bool only)
{
	long downsample_target = _rasterizer_target_bloom_primary;
	long scratch_target = _rasterizer_target_bloom_secondary;
	real brightness_alpha = 1.0f;
	real max_factor_alpha = 0.4f;

	if (cinematic_in_progress())
	{
		match_assert(THIS_FILE, 501, g_rasterizer_bloom_override);

		if (g_rasterizer_bloom_override->reset)
		{
			rasterizer_bloom_override_globals_reset();
		}

		if (g_rasterizer_bloom_override->enabled)
		{
			if (g_rasterizer_bloom_override->blur_amount != -1.0f)
			{
				blur_amount = g_rasterizer_bloom_override->blur_amount;
			}
			if (g_rasterizer_bloom_override->threshold != -1.0f)
			{
				threshold = g_rasterizer_bloom_override->threshold;
			}
			if (g_rasterizer_bloom_override->brightness != -1.0f)
			{
				brightness = g_rasterizer_bloom_override->brightness;
			}
			if (g_rasterizer_bloom_override->box_factor != -1.0f)
			{
				box_factor = g_rasterizer_bloom_override->box_factor;
			}
			if (g_rasterizer_bloom_override->max_factor != -1.0f)
			{
				max_factor = g_rasterizer_bloom_override->max_factor;
			}
			silver_bullet = g_rasterizer_bloom_override->silver_bullet;
			only = g_rasterizer_bloom_override->only;
			if (g_rasterizer_bloom_override->brightness_alpha != -1.0f)
			{
				brightness_alpha = g_rasterizer_bloom_override->brightness_alpha;
			}
			if (g_rasterizer_bloom_override->max_factor_alpha != -1.0f)
			{
				max_factor_alpha = g_rasterizer_bloom_override->max_factor_alpha;
			}
		}
	}

	blur_amount = MAX(blur_amount, 0.0f);
	threshold = PIN(threshold, 0.0f, 1.0f);
	brightness = PIN(brightness, 0.0f, 1.0f);
	box_factor = PIN(box_factor, 0.0f, 1.0f);
	max_factor = PIN(max_factor, 0.0f, 1.0f);
	brightness_alpha = PIN(brightness_alpha, 0.0f, 1.0f);
	max_factor_alpha = PIN(max_factor_alpha, 0.0f, 1.0f);

	if (brightness > 0.0f || brightness_alpha > 0.0f)
	{
		long blurred_target = NONE;
		long stage;

		if (!rasterizer_is_fullscreen())
		{
			match_vwarn(THIS_FILE, 580, false, "no bloom in splitscreen for now!");
		}

		real const color_scale = 0.5f;
		for (stage = 0; stage < k_supablur_texture_stage_count; stage++)
		{
			rasterizer_set_target_as_texture((short)stage, (short)global_rasterizer_state.rasterizer_target, 0);
			rasterizer_set_texture_stage_usage(stage, _texture_stage_usage_target_linear);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSConstant0[3] = real_alpha_intensity_to_pixel32(PIN(rasterizer_debug_options.selfibloomination_scale * 0.5f, 0.0f, 1.0f), threshold);
		pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_C0, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSFinalCombinerConstant0 = real_alpha_to_pixel32(PIN(rasterizer_debug_options.selfibloomination_to_bloom_amount, 0.0f, 1.0f));
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(global_rasterizer_state.selfibloomination ? PS_REGISTER_R0 | PS_CHANNEL_ALPHA : PS_REGISTER_ZERO, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_R1);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, global_rasterizer_state.selfibloomination ? PS_REGISTER_R1 | PS_CHANNEL_ALPHA : PS_REGISTER_ZERO, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_fullscreen_quad_draw2(downsample_target, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, color_scale, 1.0f, 4, false, false);
		blurred_target = rasterizer_supablur(blur_amount, 1.0f, box_factor, downsample_target, scratch_target, NONE, NONE, true, false, max_factor, max_factor_alpha);

		rasterizer_set_target_as_texture(0, (short)blurred_target, 0);
		rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_linear);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, silver_bullet ? D3DBLEND_INVDESTCOLOR : D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, only ? D3DBLEND_ZERO : D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0] = real_alpha_intensity_to_pixel32(brightness_alpha, brightness);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, global_rasterizer_state.selfibloomination ? PS_REGISTER_C0 | PS_CHANNEL_ALPHA : PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_fullscreen_quad_draw2(global_rasterizer_state.rasterizer_target, NONE, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);

		if (global_rasterizer_state.layer_target != NONE)
		{
			rasterizer_set_target((short)global_rasterizer_state.layer_target, 0, true);
		}
		else
		{
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		}
	}
}

void rasterizer_depth_of_field(real near_blur, real far_blur, real depth)
{
	rasterizer_profile_begin(_rasterizer_profile_screen_effect);

	if (near_blur > 0.0f || far_blur > 0.0f)
	{
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
		rasterizer_fullscreen_quad_draw2(_rasterizer_target_render_secondary, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALPHA, true, false, -depth, 0.0f, 1.0f, 0, false, false);

		if (near_blur > 0.0f)
		{
			long blurred_target = NONE;

			rasterizer_set_target_as_texture(0, _rasterizer_target_render_secondary, 0);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_linear);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);
			rasterizer_fullscreen_quad_draw2(_rasterizer_target_depth_of_field_primary, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);

			blurred_target = rasterizer_supablur(near_blur, 1.0f, rasterizer_debug_options.depth_of_field_near_filter_box_factor, _rasterizer_target_depth_of_field_primary, _rasterizer_target_depth_of_field_secondary, NONE, NONE, true, false, rasterizer_debug_options.depth_of_field_near_filter_max_factor, 0.0f);

			real opacity = PIN(power(PIN(near_blur, 0.0f, 1.0f), 0.33f), 0.0f, 1.0f);

			rasterizer_set_target_as_texture(0, (short)blurred_target, 0);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_linear);

			if (opacity < 1.0f)
			{
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTALPHA);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTALPHA);
				rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, real_alpha_to_pixel32(opacity));
				rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			}
			else
			{
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);
			rasterizer_fullscreen_quad_draw2(_rasterizer_target_render_secondary, NONE, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);
		}

		if (far_blur > 0.0f)
		{
			long blurred_target = NONE;

			rasterizer_set_target_as_texture(0, (short)global_rasterizer_state.rasterizer_target, 0);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_linear);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);
			rasterizer_fullscreen_quad_draw2(_rasterizer_target_depth_of_field_primary, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);

			blurred_target = rasterizer_supablur(far_blur, 1.0f, rasterizer_debug_options.depth_of_field_far_filter_box_factor, _rasterizer_target_depth_of_field_primary, _rasterizer_target_depth_of_field_secondary, NONE, NONE, true, false, rasterizer_debug_options.depth_of_field_far_filter_max_factor, 0.0f);

			real opacity = PIN(power(PIN(far_blur, 0.0f, 1.0f), 0.33f), 0.0f, 1.0f);

			rasterizer_set_target_as_texture(0, (short)blurred_target, 0);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_linear);

			if (opacity < 1.0f)
			{
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTALPHA);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTALPHA);
				rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, real_alpha_to_pixel32(opacity));
				rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			}
			else
			{
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);
			rasterizer_fullscreen_quad_draw2(global_rasterizer_state.rasterizer_target, NONE, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);
		}

		rasterizer_set_target_as_texture(0, _rasterizer_target_render_secondary, 0);
		rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
		rasterizer_fullscreen_quad_draw2(_rasterizer_target_render_primary, _shader_framebuffer_blend_function_alpha_multiply_add, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);
	}

	rasterizer_profile_end(_rasterizer_profile_screen_effect);
}

void rasterizer_crossfade_capture(void)
{
	rasterizer_fullscreen_quad_copy_rendertarget(global_rasterizer_state.rasterizer_target, _rasterizer_target_render_secondary);
}

void rasterizer_crossfade(real alpha, real exponent)
{
	alpha = alpha > 0.0f ? PIN(power(PIN(alpha, 0.0f, 1.0f), MAX(exponent, 0.0f)), 0.0f, 1.0f) : 0.0f;

	if (alpha > 0.0f)
	{
		rasterizer_set_target_as_texture(0, _rasterizer_target_render_secondary, 0);
		rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSFinalCombinerConstant0 = real_alpha_to_pixel32(alpha);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_fullscreen_quad_draw2(global_rasterizer_state.rasterizer_target, _shader_framebuffer_blend_function_alpha_multiply_add, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);
	}
}

void rasterizer_shadow_blur(void)
{
	real blur_amount = 2.0f;
	real blur_intensity = 2.0f;
	real box_factor = 0.5f;

	rasterizer_supablur(blur_amount, blur_intensity, box_factor, _rasterizer_target_shadow_primary, _rasterizer_target_shadow_secondary, NONE, _rasterizer_target_shadow_primary, true, true, 0.0f, 0.0f);
}

#endif
