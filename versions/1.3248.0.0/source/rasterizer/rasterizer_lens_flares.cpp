#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_lens_flares.cpp"

enum
{
	k_maximum_suns_per_scene = 1
};

enum
{
	k_lens_flare_outer_occlusion_attachment_types = FLAG(_rasterizer_occlusion_attachment_type_object) |
		FLAG(_rasterizer_occlusion_attachment_type_effect) |
		FLAG(_rasterizer_occlusion_attachment_type_light) |
		FLAG(_rasterizer_occlusion_attachment_type_sky),
	k_lens_flare_occlusion_attachment_types = k_lens_flare_outer_occlusion_attachment_types |
		FLAG(_rasterizer_occlusion_attachment_type_lens_flare_inner)
};

enum
{
	k_lens_flare_pixel_shader_constant = 16
};

static real const k_sqrt2 = 1.4142135f;

/* ---------- types */

/* What a lens flare keeps with its occlusion test. */
struct s_lens_flare_user_data
{
	long lens_flare_index;
	real_point3d position;
	byte forward_i;
	byte forward_j;
	byte forward_k;
	byte brightness;

	/* A scale for lens flares that are scaled by their marker. */
	unsigned long color;
};

struct s_rasterizer_lens_flare_sun
{
	long lens_flare_index;
	real_point3d position;
};

struct s_rasterizer_lens_flare_globals
{
	bool z_buffer_enabled;
	s_rasterizer_lens_flare_sun suns[k_maximum_suns_per_scene];
	long sun_count;
};

struct s_lens_flare_occlusion_vertex
{
	real_vector4d position;
	real_point2d texcoord;
	pixel32 color;
};

/* ---------- prototypes */

void rasterizer_lens_flares_clear_for_player_window(long player_window_index);
void rasterizer_lens_flares_clear_for_effect(long effect_index);
void rasterizer_lens_flares_clear_for_light(long light_index);
void rasterizer_lens_flare_set_user_data(long lens_flare_index, real_point3d const *position, real_vector3d const *forward, real_rgb_color const *external_color, real brightness_scale, real function_input, real marker_scale, void *out_data);
long rasterizer_lens_flare_submit_d3d_visibility_test_func(void const *occlusion_data, void *user_data);
static void rasterizer_lens_flare_get_user_data(long *lens_flare_index, real_point3d *position, real_vector3d *forward, real_rgb_color *external_color, real *brightness_scale, real *function_input, real *marker_scale, void const *in_data);
long rasterizer_lens_flare_draw_func(void const *occlusion, void *user_data);
static real rasterizer_lens_flare_evaluate_corona_rotation_function(long function, real scale, real_point3d const *position, real_vector3d const *forward);

/* ---------- globals */

s_rasterizer_lens_flare_globals g_rasterizer_lens_flare_globals;

/* ---------- public code */

void rasterizer_lens_flares_initialize_for_new_map(void);

void rasterizer_lens_flares_dispose_from_old_map(void);

void rasterizer_lens_flares_submit_occlusion_tests(void);

long rasterizer_lens_flares_draw(long rasterizer_target);

long rasterizer_sun_glows_occlude(long rasterizer_target);

long rasterizer_sun_glows_draw(long rasterizer_target);

void rasterizer_lens_flares_clear_for_frame(void)
{
	rasterizer_occlusion_clear(NONE, k_lens_flare_occlusion_attachment_types, NONE);
}

void rasterizer_lens_flares_clear_for_player_window(long player_window_index)
{
	if (player_window_index != NONE)
	{
		rasterizer_occlusion_clear(player_window_index, k_lens_flare_occlusion_attachment_types, NONE);
	}
}

void rasterizer_lens_flares_clear_for_object(long object_index)
{
	if (object_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_object), DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index));
	}
}

void rasterizer_lens_flares_clear_for_effect(long effect_index)
{
	if (effect_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_effect), DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index));
	}
}

void rasterizer_lens_flares_clear_for_light(long light_index)
{
	if (light_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_light), DATUM_INDEX_TO_ABSOLUTE_INDEX(light_index));
	}
}

/* ---------- private code */

void rasterizer_lens_flare_set_user_data(long lens_flare_index, real_point3d const *position, real_vector3d const *forward, real_rgb_color const *external_color, real brightness_scale, real function_input, real marker_scale, void *out_data)
{
	s_lens_flare_user_data *user_data = (s_lens_flare_user_data *)out_data;
	s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare_index);
	match_assert(THIS_FILE, 490, lens_flare);

	match_assert(THIS_FILE, 492, position);
	match_assert(THIS_FILE, 493, forward);
	match_assert(THIS_FILE, 494, external_color);
	match_assert(THIS_FILE, 495, out_data);

	user_data->lens_flare_index = lens_flare_index;
	user_data->position = *position;
	user_data->forward_i = (byte)PIN((1.0f + forward->i) * 128.0f, 0.0f, 255.0f);
	user_data->forward_j = (byte)PIN((1.0f + forward->j) * 128.0f, 0.0f, 255.0f);
	user_data->forward_k = (byte)PIN((1.0f + forward->k) * 128.0f, 0.0f, 255.0f);
	if (TEST_BIT(lens_flare->flags, _lens_flare_scale_by_marker_bit))
	{
		user_data->brightness = (byte)PIN(256.0f * brightness_scale, 0.0f, 255.0f);
		user_data->color = *(unsigned long *)&marker_scale;
	}
	else
	{
		user_data->brightness = (byte)PIN(256.0f * function_input, 0.0f, 255.0f);
		user_data->color = real_a_rgb_color_to_pixel32(brightness_scale, external_color);
	}
}

long rasterizer_lens_flare_submit_d3d_visibility_test_func(void const *occlusion_data, void *user_data);

long rasterizer_lens_flare_draw_func(void const *occlusion, void *user_data);
