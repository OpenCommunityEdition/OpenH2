#ifndef __RENDER_WATER_H__
#define __RENDER_WATER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "render/shader_extern_info.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_water_corner_point_count = 4,
	k_water_maximum_visibility_tests = 4
};

/* ---------- types */

/* An element of the structure bsp's water definitions. */
struct s_water_definition
{
	tag_reference shader;

	/* geometry_section */
	tag_block section;

	geometry_block_info block_info;
	real_rgb_color sun_spot_color;
	real_rgb_color reflection_tint;
	real_rgb_color refraction_tint;
	real_rgb_color horizon_color;
	real sun_specular_power;
	real reflection_bump_scale;
	real refraction_bump_scale;
	real fresnel_scale;
	real sun_direction_heading;
	real sun_direction_pitch;
	real field_of_view;
	real aspect;
	real height;
	real far_z;
	real rotate_offset;

	/* The center is in i and j, the extents are in k and l. */
	real_vector4d center_and_extents;

	real fog_near;
	real fog_far;
	real dynamic_height_bias;
};

/* ---------- classes */

/* The name is misspelled in the original. */
class c_visiblity_test
{
public:
	c_visiblity_test();

	unsigned long start_test();
	unsigned long end_test();
	unsigned long get_test_result() const;

private:
	static unsigned long id_count;

	unsigned long m_id;
	unsigned long m_result;
	bool m_active;
};

class c_water_renderer
{
public:
	static void reset_refraction_state() { m_refraction_rendered = false; }
	static bool render_reflection(real height, unsigned long clear_color);
	static bool render_refraction();
	static bool set_water_shader_constants(s_water_definition const *water_definition);
	static bool render_water(bool enable, bool clear_alpha);

	static bool m_render_water_enable;

private:
	static bool render_visibility_OLD(s_water_definition const *water);
	static long submit_visibility_NEW(void const *occlusion_data, void *user_data);
	static bool render_visibility_NEW(s_water_definition const *water);
	static void update_bump_matrices(s_water_definition const *water);
	static void update_world_matrices(s_water_definition const *water);
	static void set_water_constants(s_water_definition const *water);

	static shader_extern_info m_shader_extern_info;
	static real_point3d m_corner_points[k_water_corner_point_count];
	static s_model_skinning_matrix m_water_skinning_matrix;
	static real_matrix4x3 m_water_world_matrix;
	static real_matrix4x3 m_mat_bump;
	static bool m_refraction_rendered;
	static c_visiblity_test m_visibility_tests_OLD[k_water_maximum_visibility_tests];
};

#ifdef TAG_BUILD
/* ---------- prototypes */

void water_definition_delete(tag_block *block, long element_index);
bool water_definition_postprocess(long tag_index, s_water_definition *water_definition, bool for_editing);
#endif

#endif // __RENDER_WATER_H__
