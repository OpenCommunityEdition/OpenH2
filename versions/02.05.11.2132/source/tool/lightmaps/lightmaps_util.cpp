/* ---------- headers */

#include "tool/lightmaps/lightmaps_util.h"

#include "cseries/cseries_errors.h"
#include "math/random_math.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "cache/cache_files.h"

/* ---------- constants */

#define THIS_FILE "lightmaps\\lightmaps_util.cpp"

/* Tests start and end this far from the surfaces. */
#define LIGHTMAP_TEST_EPSILON 0.001f
#define LIGHTMAP_TEST_INFINITE_DISTANCE 1024.0f

#define MINIMUM_BRIGHTNESS 0.0001f

enum
{
	_lightmap_collision_test_flags =
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_back_facing_surfaces_bit) |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_scenery_bit),
};

/* Brightness is logarithmic: each step of brightness_scale doubles the luminance. */
static real const middle_grey = 0.5f;
static real const exposure_base = 2.0f;
static real const brightness_scale = 0.15f;

/* The relative luminance of brightness 0. */
#define BLACK_LUMINANCE (pow(exposure_base, middle_grey * (-1.0f / brightness_scale)) * middle_grey)

/* ---------- code */

inline real brightness_to_relative_luminance(real brightness)
{
	double stops = brightness - middle_grey;

	return pow(exposure_base, stops / brightness_scale) * middle_grey;
}

real real_random_stratified(long stratum_index, long stratum_count)
{
	return (real_random() + stratum_index) / stratum_count;
}

void unit_square_to_real_euler_angles2d(real u, real v, real_euler_angles2d *angles)
{
	match_assert(THIS_FILE, 66, u>=0.0f && u<=1.0f);
	match_assert(THIS_FILE, 67, v>=0.0f && v<=1.0f);

	angles->pitch = arccosine(square_root(u));
	angles->yaw = v * _full_circle - _pi;
}

bool lightmap_test_vector(real_point3d const *point, real_vector3d const *vector, bool infinite, real_point3d *out_point, real_vector3d *out_normal, bool *out_hit_sky, short *out_cluster_index)
{
	real_point3d test_point = *point;
	real_vector3d test_vector = *vector;
	real_vector3d direction = *vector;
	collision_result collision;
	bool hit;

	normalize3d(&direction);
	point_from_line3d(&test_point, &direction, LIGHTMAP_TEST_EPSILON, &test_point);
	if (infinite)
	{
		scale_vector3d(&direction, LIGHTMAP_TEST_INFINITE_DISTANCE, &test_vector);
	}

	hit = collision_test_vector(_lightmap_collision_test_flags, &test_point, &test_vector, NONE, &collision);
	if (hit)
	{
		if (out_hit_sky)
		{
			*out_hit_sky = collision.material_index == NONE;
		}
		if (out_point)
		{
			*out_point = collision.point;
		}
		if (out_normal)
		{
			*out_normal = collision.plane.n;
		}
		if (out_cluster_index)
		{
			*out_cluster_index = collision.location.cluster_index;
		}
	}

	return hit;
}

static bool material_is_transparent_or_sky(long material_index)
{
	bool sky = material_index == NONE;
	bool transparent = false;

	if (material_index != NONE)
	{
		structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->collision_materials, material_index, structure_collision_material);

		if (material->shader.index != NONE)
		{
			transparent = shader_transparency_from_path(material->shader.name);
		}
		else if (material->old_shader.index != NONE)
		{
			shader *old_shader = (shader *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

			if (old_shader->base.type == _shader_type_transparent_generic)
			{
				transparent = true;
			}
		}
	}

	return sky || transparent;
}

bool lightmap_test_vector_ignore_sky(real_point3d const *point, real_vector3d const *vector, bool infinite, bool allow_backfacing, real_point3d *out_point, real_vector3d *out_normal, collision_result *out_collision)
{
	real epsilon = LIGHTMAP_TEST_EPSILON;
	real_point3d original_point = *point;
	real_point3d test_point = *point;
	real_vector3d test_vector = *vector;
	real_vector3d direction = *vector;
	long test_count = 0;
	collision_result collision;
	bool hit;

	normalize3d(&direction);
	point_from_line3d(&test_point, &direction, LIGHTMAP_TEST_EPSILON, &test_point);
	if (infinite)
	{
		scale_vector3d(&direction, LIGHTMAP_TEST_INFINITE_DISTANCE, &test_vector);
	}

	do
	{
		hit = collision_test_vector(_lightmap_collision_test_flags, &test_point, &test_vector, NONE, &collision);

		test_point = collision.point;
		point_from_line3d(&test_point, &direction, epsilon, &test_point);

		test_count++;
		if (test_count > 4)
		{
			epsilon *= 1.5f;
		}
		if (test_count > 20)
		{
			hit = false;
			error(_error_silent, "### ERROR: stack overflow in lightmap_test_vector_ignore_sky");
			break;
		}
	}
	while (hit && collision.type != _collision_result_object && material_is_transparent_or_sky(collision.material_index));

	if (hit && !allow_backfacing && dot_product3d(&direction, &collision.plane.n) > 0.0f && fabs(plane3d_distance_to_point(&collision.plane, &original_point)) > 0.01f)
	{
		hit = false;
	}

	if (hit)
	{
		if (out_point)
		{
			*out_point = collision.point;
		}
		if (out_normal)
		{
			*out_normal = collision.plane.n;
		}
		if (out_collision)
		{
			*out_collision = collision;
		}
	}

	return hit;
}

bool lightmap_line_of_sight(bool sky_is_visible, real_point3d const *point, real_vector3d const *vector, real_rgb_color *tint_color, real *distance)
{
	bool visible = false;
	real remaining_distance = 1.0f;
	real length = magnitude3d(vector);
	real epsilon = MIN(LIGHTMAP_TEST_EPSILON, LIGHTMAP_TEST_EPSILON / length);
	real_point3d test_point;
	real_vector3d test_vector;

	*tint_color = *global_real_rgb_white;
	point_from_line3d(point, vector, epsilon, &test_point);
	scale_vector3d(vector, 1.0f - 2.0f * epsilon, &test_vector);
	*distance = 0.0f;

	do
	{
		collision_result collision;
		bool hit;

		hit = collision_test_vector(_lightmap_collision_test_flags, &test_point, &test_vector, NONE, &collision);

		if (collision.start_location.leaf_index == NONE)
		{
			break;
		}

		if (!hit || sky_is_visible && collision.material_index == NONE && dot_product3d(&test_vector, &collision.plane.n) < 0.0f)
		{
			visible = true;
			break;
		}

		if (TEST_FLAG(collision.flags, _collision_surface_two_sided_bit) && collision.location.leaf_index != NONE)
		{
			point_from_line3d(&collision.point, &test_vector, LIGHTMAP_TEST_EPSILON / (length * remaining_distance), &test_point);
			*distance += collision.t * remaining_distance;
			remaining_distance *= 1.0f - collision.t;
			scale_vector3d(&test_vector, 1.0f - collision.t, &test_vector);
		}
		else
		{
			*distance += collision.t * remaining_distance;
			break;
		}
	}
	while (remaining_distance > LIGHTMAP_TEST_EPSILON);

	return visible;
}

long robust_cluster_index_at_point(real_point3d const *point)
{
	location location;
	long cluster_index;

	scenario_location_from_point(&location, point);
	cluster_index = location.cluster_index;
	if (cluster_index == NONE)
	{
		collision_bsp_test_sphere_result result;

		if (collision_bsp_test_sphere(TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->collision_bsp, 0, collision_bsp), 0, NULL, point, 0.01f, &result) && result.leaf_count > 0)
		{
			cluster_index = scenario_cluster_index_from_leaf_index(result.leaf_indices[0]);
		}
	}

	return cluster_index;
}

void compute_basis_from_normal(real_vector3d const *normal, real_matrix3x3 *basis)
{
	real_vector3d const *up = normal;
	real_vector3d forward;

	if (_realcmp(fabs(dot_product3d(global_forward3d, up)), 1.0f, 0.1f))
	{
		cross_product3d(up, global_right3d, &forward);
	}
	else
	{
		cross_product3d(up, global_forward3d, &forward);
	}

	normalize3d(&forward);
	matrix3x3_from_forward_and_up(basis, &forward, up);
}

void jittered_vector_by_degrees(real_vector3d const *vector, real degrees, real_vector3d *jittered_vector)
{
	real u = real_random();
	real yaw = (real_random() * _full_circle - _pi);
	real_matrix3x3 basis;
	real_euler_angles2d angles;
	real_vector3d local_vector;

	compute_basis_from_normal(vector, &basis);

	angles.pitch = 0.5f * _pi - square_root(u) * degrees * (_pi / 180.0f);
	angles.yaw = yaw;
	vector3d_from_euler_angles2d(&local_vector, &angles);

	matrix3x3_transform_vector(&basis, &local_vector, jittered_vector);
}

real luminance_to_brightness(real luminance)
{
	real brightness = log((BLACK_LUMINANCE + luminance) / middle_grey) / log(exposure_base) * brightness_scale + middle_grey;

	return MAX(brightness, 0.0f);
}

void radiance_to_color(real_rgb_color const *radiance, real_rgb_color *color)
{
	real luminance = real_rgb_color_brightness(radiance);
	real scale;

	if (luminance < MINIMUM_BRIGHTNESS)
	{
		scale = 0.0f;
	}
	else
	{
		scale = luminance_to_brightness(luminance) / luminance;
	}

	color->red = radiance->red * scale;
	color->green = radiance->green * scale;
	color->blue = radiance->blue * scale;
}

void color_to_radiance(real_rgb_color const *color, real_rgb_color *radiance)
{
	real brightness = real_rgb_color_brightness(color);
	real scale;

	if (brightness < MINIMUM_BRIGHTNESS)
	{
		scale = 0.0f;
	}
	else
	{
		scale = (brightness_to_relative_luminance(brightness) - BLACK_LUMINANCE) / brightness;
	}

	radiance->red = color->red * scale;
	radiance->green = color->green * scale;
	radiance->blue = color->blue * scale;
}

/* Scales the power to full brightness and returns the scale that was taken out. */
real normalize_photon_power(real_rgb_color *power)
{
	real maximum_luminance = brightness_to_relative_luminance(1.0f) - BLACK_LUMINANCE;
	real scale = real_rgb_color_brightness(power) / maximum_luminance;

	if (scale < MINIMUM_BRIGHTNESS)
	{
		*power = *global_real_rgb_black;
	}
	else
	{
		real inverse_scale = 1.0f / scale;

		power->red *= inverse_scale;
		power->green *= inverse_scale;
		power->blue *= inverse_scale;
	}

	return scale;
}

void tint_radiance(real_rgb_color const *tint_color, real_rgb_color *radiance)
{
	real_rgb_color tinted_color;

	radiance_to_color(radiance, &tinted_color);
	tinted_color.red *= tint_color->red;
	tinted_color.green *= tint_color->green;
	tinted_color.blue *= tint_color->blue;
	color_to_radiance(&tinted_color, radiance);
}

void vector_from_euler_angles_and_normal(real_vector3d const *normal, real_euler_angles2d const *angles, real_vector3d *vector)
{
	real_vector3d local_vector;
	real_matrix3x3 basis;

	vector3d_from_euler_angles2d(&local_vector, angles);
	local_vector.k = PIN(local_vector.k, 0.0f, 1.0f);

	compute_basis_from_normal(normal, &basis);
	matrix3x3_transform_vector(&basis, &local_vector, vector);
}

void random_diffuse_vector(real_vector3d const *normal, real_vector3d *vector)
{
	real u = real_random();
	real v = real_random();
	real_euler_angles2d angles;

	unit_square_to_real_euler_angles2d(u, v, &angles);
	vector_from_euler_angles_and_normal(normal, &angles, vector);
}
