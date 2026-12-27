/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "math/color_math.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\math\\color_math.cpp"

enum
{
	k_fixed_one = 0x10000
};

static real const k_divide_by_zero_guard = 1e-8f;
static real const one_over_unsigned_short_max = 1.0f / UNSIGNED_SHORT_MAX;

/* ---------- macros */

#define FAST_FLOOR(x) ((real)(long)(x) > (x) ? (long)(x) - 1 : (long)(x))

/* ---------- types */

/* Both fixed-point conversions read and write the channels as consecutive words. */
typedef char t_hsv_color_layout[
	sizeof(hsv_color) == 6 &&
	offsetof(hsv_color, saturation) == 2 &&
	offsetof(hsv_color, value) == 4 ? 1 : -1];

/* ---------- public code */

real value_degamma(real gamma_value)
{
	real const k_degamma_power = 2.2f;

	return pow(PIN(gamma_value, 0.0f, 1.0f), k_degamma_power);
}

real value_regamma(real linear_value)
{
	real const k_regamma_power = 1.0f / 2.2f;

	return pow(PIN(linear_value, 0.0f, 1.0f), k_regamma_power);
}

void color_degamma(real_rgb_color const *gamma_color, real_linear_rgb_color *linear_color)
{
	match_assert(THIS_FILE, 43, gamma_color && gamma_color->red>=0.f && gamma_color->green>=0.f && gamma_color->blue>=0.f);

	linear_color->red = value_degamma(gamma_color->red);
	linear_color->green = value_degamma(gamma_color->green);
	linear_color->blue = value_degamma(gamma_color->blue);
}

void color_regamma(real_linear_rgb_color const *linear_color, real_rgb_color *gamma_color)
{
	match_assert(THIS_FILE, 57, linear_color && linear_color->red>=0.f && linear_color->green>=0.f && linear_color->blue>=0.f);

	gamma_color->red = value_regamma(linear_color->red);
	gamma_color->green = value_regamma(linear_color->green);
	gamma_color->blue = value_regamma(linear_color->blue);
}

/* ITU-R BT.709 primaries with a D65 white point */
void rgb_radiance_to_xyz(real_rgb_radiance const *rgb_radiance, real_xyz_radiance *xyz_radiance)
{
	xyz_radiance->x = rgb_radiance->red * 0.412453f + rgb_radiance->green * 0.357580f + rgb_radiance->blue * 0.180423f;
	xyz_radiance->y = rgb_radiance->red * 0.212671f + rgb_radiance->green * 0.715160f + rgb_radiance->blue * 0.072169f;
	xyz_radiance->z = rgb_radiance->red * 0.019334f + rgb_radiance->green * 0.119193f + rgb_radiance->blue * 0.950227f;
}

void xyz_radiance_to_rgb(real_xyz_radiance const *xyz_radiance, real_rgb_radiance *rgb_radiance)
{
	rgb_radiance->red = MAX(xyz_radiance->x * 3.240479f + xyz_radiance->y * -1.537150f + xyz_radiance->z * -0.498535f, 0.0f);
	rgb_radiance->green = MAX(xyz_radiance->x * -0.969256f + xyz_radiance->y * 1.875992f + xyz_radiance->z * 0.041556f, 0.0f);
	rgb_radiance->blue = MAX(xyz_radiance->x * 0.055648f + xyz_radiance->y * -0.204043f + xyz_radiance->z * 1.057311f, 0.0f);
}

void scale_xyz_radiance(real_xyz_radiance *xyz_radiance, real scale)
{
	real sum = xyz_radiance->x + xyz_radiance->y + xyz_radiance->z;
	real x_chromacity = xyz_radiance->x / sum;
	real y_chromacity = xyz_radiance->y / sum;
	real x_over_y = x_chromacity / y_chromacity;
	real new_luminance = xyz_radiance->y * scale;

	xyz_radiance->y = new_luminance;
	xyz_radiance->x = x_over_y * new_luminance;
	xyz_radiance->z = (1.0f - x_chromacity - y_chromacity) / y_chromacity * new_luminance;
}

real brightness_to_luminance(real brightness, real white_reference, real black_reference, real schlick_parameter)
{
	real normalized_luminance;

	brightness = PIN(brightness, 0.0f, 1.0f);
	real negative_brightness = -brightness;
	normalized_luminance = negative_brightness / (brightness * schlick_parameter - brightness - schlick_parameter);

	return (white_reference - black_reference) * normalized_luminance + black_reference;
}

real luminance_to_brightness(real luminance, real white_reference, real black_reference, real schlick_parameter)
{
	real relative_luminance = (luminance - black_reference) / (white_reference - black_reference);
	real normalized_luminance = PIN(relative_luminance, 0.0f, 1.0f);
	real brightness = schlick_parameter * normalized_luminance / (schlick_parameter * normalized_luminance - normalized_luminance + 1.0);

	return brightness;
}

void radiance_to_color(real_rgb_radiance const *radiance, real_linear_rgb_color *color, real white_reference, real black_reference, real schlick_parameter)
{
	real_xyz_radiance xyz_radiance;
	real luminance_scale;

	rgb_radiance_to_xyz(radiance, &xyz_radiance);

	if (xyz_radiance.y > k_divide_by_zero_guard)
	{
		luminance_scale = luminance_to_brightness(xyz_radiance.y, white_reference, black_reference, schlick_parameter) / xyz_radiance.y;
		scale_xyz_radiance(&xyz_radiance, luminance_scale);
		xyz_radiance_to_rgb(&xyz_radiance, (real_rgb_radiance *)color);
	}
	else
	{
		color->red = color->green = color->blue = 0.0f;
	}
}

void color_to_radiance(real_linear_rgb_color const *color, real_rgb_radiance *radiance, real white_reference, real black_reference, real schlick_parameter)
{
	real_xyz_radiance xyz_radiance;
	real luminance_scale;

	rgb_radiance_to_xyz((real_rgb_radiance const *)color, &xyz_radiance);

	if (xyz_radiance.y > k_divide_by_zero_guard)
	{
		luminance_scale = brightness_to_luminance(xyz_radiance.y, white_reference, black_reference, schlick_parameter) / xyz_radiance.y;
		scale_xyz_radiance(&xyz_radiance, luminance_scale);
		xyz_radiance_to_rgb(&xyz_radiance, radiance);
	}
	else
	{
		radiance->red = radiance->green = radiance->blue = 0.0f;
	}
}

real real_rgb_color_brightness(real_rgb_color const *color)
{
	real const red_weight = 0.299f;
	real const green_weight = 0.587f;
	real const blue_weight = 0.114f;

	return red_weight * color->red + green_weight * color->green + blue_weight * color->blue;
}

hsv_color *rgb_color_to_hsv_color(rgb_color const *rgb, hsv_color *hsv)
{
	real r = (real)rgb->red / UNSIGNED_SHORT_MAX;
	real g = (real)rgb->green / UNSIGNED_SHORT_MAX;
	real b = (real)rgb->blue / UNSIGNED_SHORT_MAX;
	real maximum = MAX(r, MAX(g, b));
	real minimum = MIN(r, MIN(g, b));
	real difference = maximum - minimum;
	real h, s, v;

	match_assert(THIS_FILE, 242, rgb);
	match_assert(THIS_FILE, 243, hsv);
	match_assert(THIS_FILE, 244, rgb!=(rgb_color *)hsv);

	v = maximum;
	s = maximum == 0.0f ? 0.0f : difference / maximum;

	if (s == 0.0f)
	{
		h = 0.0f;
	}
	else
	{
		if (r == maximum)
		{
			h = (g - b) / difference + 0.0f;
		}
		else if (g == maximum)
		{
			h = (b - r) / difference + 2.0f;
		}
		else
		{
			h = (r - g) / difference + 4.0f;
		}

		h *= 1.0f / 6.0f;
		if (h < 0.0f)
		{
			h += 1.0f;
		}
	}

	hsv->hue = (unsigned short)(h * k_fixed_one);
	hsv->saturation = (unsigned short)(s * UNSIGNED_SHORT_MAX);
	hsv->value = (unsigned short)(v * UNSIGNED_SHORT_MAX);

	return hsv;
}

rgb_color *hsv_color_to_rgb_color(hsv_color const *hsv, rgb_color *rgb)
{
	real r, g, b;
	real h, s, v;

	match_assert(THIS_FILE, 290, rgb);
	match_assert(THIS_FILE, 291, hsv);
	match_assert(THIS_FILE, 292, rgb!=(rgb_color *)hsv);
	match_assert(THIS_FILE, 293, hsv->hue < k_fixed_one);

	h = (real)hsv->hue / k_fixed_one;
	h *= 6.0f;
	s = (real)hsv->saturation / UNSIGNED_SHORT_MAX;
	v = (real)hsv->value / UNSIGNED_SHORT_MAX;

	if (s == 0.0f)
	{
		r = g = b = v;
	}
	else
	{
		long i = FAST_FLOOR(h);
		real f = h - i;
		real p = (1.0f - s) * v;
		real q = (1.0f - s * f) * v;
		real t = (1.0f - (1.0f - f) * s) * v;

		switch (i)
		{
		case 0: r = v; g = t; b = p; break;
		case 1: r = q; g = v; b = p; break;
		case 2: r = p; g = v; b = t; break;
		case 3: r = p; g = q; b = v; break;
		case 4: r = t; g = p; b = v; break;
		default: match_unreachable(THIS_FILE, 321);
		case 5: r = v; g = p; b = q; break;
		}
	}

	rgb->red = (unsigned short)(r * UNSIGNED_SHORT_MAX);
	rgb->green = (unsigned short)(g * UNSIGNED_SHORT_MAX);
	rgb->blue = (unsigned short)(b * UNSIGNED_SHORT_MAX);

	return rgb;
}

real_hsv_color *real_rgb_color_to_real_hsv_color(real_rgb_color const *rgb, real_hsv_color *hsv)
{
	real maximum = MAX(rgb->red, MAX(rgb->green, rgb->blue));
	real minimum = MIN(rgb->red, MIN(rgb->green, rgb->blue));
	real difference = maximum - minimum;

	match_assert(THIS_FILE, 341, rgb);
	match_assert(THIS_FILE, 342, hsv);
	match_assert(THIS_FILE, 343, rgb!=(real_rgb_color *)hsv);

	hsv->value = maximum;
	hsv->saturation = maximum == 0.0f ? 0.0f : difference / maximum;

	if (hsv->saturation == 0.0f)
	{
		hsv->hue = 0.0f;
	}
	else
	{
		if (rgb->red == maximum)
		{
			hsv->hue = (rgb->green - rgb->blue) / difference + 0.0f;
		}
		else if (rgb->green == maximum)
		{
			hsv->hue = (rgb->blue - rgb->red) / difference + 2.0f;
		}
		else
		{
			hsv->hue = (rgb->red - rgb->green) / difference + 4.0f;
		}

		hsv->hue /= 6.0f;
		if (hsv->hue < 0.0f)
		{
			hsv->hue += 1.0f;
		}
	}

	return hsv;
}

real_rgb_color *real_hsv_color_to_real_rgb_color(real_hsv_color const *hsv, real_rgb_color *rgb)
{
	real hue = 6.0f * hsv->hue;

	match_assert(THIS_FILE, 387, rgb);
	match_assert(THIS_FILE, 388, hsv);
	match_assert(THIS_FILE, 389, rgb!=(real_rgb_color *)hsv);

	if (hsv->saturation == 0.0f)
	{
		rgb->red = rgb->green = rgb->blue = hsv->value;
	}
	else
	{
		long i = FAST_FLOOR(hue);
		real f = hue - i;
		real p = (1.0f - hsv->saturation) * hsv->value;
		real q = (1.0f - hsv->saturation * f) * hsv->value;
		real t = (1.0f - (1.0f - f) * hsv->saturation) * hsv->value;

		switch (i)
		{
		case 0: rgb->red = hsv->value; rgb->green = t; rgb->blue = p; break;
		case 1: rgb->red = q; rgb->green = hsv->value; rgb->blue = p; break;
		case 2: rgb->red = p; rgb->green = hsv->value; rgb->blue = t; break;
		case 3: rgb->red = p; rgb->green = q; rgb->blue = hsv->value; break;
		case 4: rgb->red = t; rgb->green = p; rgb->blue = hsv->value; break;
		default: match_unreachable(THIS_FILE, 412);
		case 5: rgb->red = hsv->value; rgb->green = p; rgb->blue = q; break;
		}
	}

	return rgb;
}

real_argb_color *argb_color_to_real_argb_color(argb_color const *argb, real_argb_color *real_argb)
{
	real_argb->alpha = argb->alpha * one_over_unsigned_short_max;
	real_argb->red = argb->red * one_over_unsigned_short_max;
	real_argb->green = argb->green * one_over_unsigned_short_max;
	real_argb->blue = argb->blue * one_over_unsigned_short_max;

	return real_argb;
}

real_rgb_color *rgb_color_to_real_rgb_color(rgb_color const *rgb, real_rgb_color *real_rgb)
{
	real_rgb->red = rgb->red * one_over_unsigned_short_max;
	real_rgb->green = rgb->green * one_over_unsigned_short_max;
	real_rgb->blue = rgb->blue * one_over_unsigned_short_max;

	return real_rgb;
}

real_argb_color *pixel32_to_real_argb_color(unsigned long pixel, real_argb_color *color)
{
	real const one_over_255 = 1.0f / UNSIGNED_CHAR_MAX;

	color->alpha = PIXEL32_ALPHA(pixel) * one_over_255;
	color->red = PIXEL32_RED(pixel) * one_over_255;
	color->green = PIXEL32_GREEN(pixel) * one_over_255;
	color->blue = PIXEL32_BLUE(pixel) * one_over_255;

	return color;
}

real_rgb_color *pixel32_to_real_rgb_color(unsigned long pixel, real_rgb_color *color)
{
	real const one_over_255 = 1.0f / UNSIGNED_CHAR_MAX;

	color->red = PIXEL32_RED(pixel) * one_over_255;
	color->green = PIXEL32_GREEN(pixel) * one_over_255;
	color->blue = PIXEL32_BLUE(pixel) * one_over_255;

	return color;
}

real_rgb_color *rgb_colors_interpolate(real_rgb_color *rgb_result, unsigned long flags, real_rgb_color const *rgb_lower_bound, real_rgb_color const *rgb_upper_bound, real u)
{
	real one_minus_u = 1.0f - u;

	match_assert_valid_real_rgb_color(THIS_FILE, 479, rgb_lower_bound);
	match_assert_valid_real_rgb_color(THIS_FILE, 480, rgb_upper_bound);

	if (TEST_FLAG(flags, _rgb_colors_interpolate_in_hsv_space_bit))
	{
		real_hsv_color hsv_lower_bound;
		real_hsv_color hsv_upper_bound;
		real_hsv_color hsv_result;

		real_rgb_color_to_real_hsv_color(rgb_lower_bound, &hsv_lower_bound);
		real_rgb_color_to_real_hsv_color(rgb_upper_bound, &hsv_upper_bound);

		if ((fabs(hsv_lower_bound.hue - hsv_upper_bound.hue) > 0.5f) != TEST_FLAG(flags, _rgb_colors_interpolate_along_farthest_hue_path_bit))
		{
			if (hsv_lower_bound.hue < hsv_upper_bound.hue)
			{
				hsv_lower_bound.hue += 1.0f;
			}
			else
			{
				hsv_upper_bound.hue += 1.0f;
			}
		}

		hsv_result.hue = one_minus_u * hsv_lower_bound.hue + u * hsv_upper_bound.hue;
		if (hsv_result.hue > 1.0f)
		{
			hsv_result.hue -= 1.0f;
		}
		hsv_result.saturation = one_minus_u * hsv_lower_bound.saturation + u * hsv_upper_bound.saturation;
		hsv_result.value = one_minus_u * hsv_lower_bound.value + u * hsv_upper_bound.value;

		real_hsv_color_to_real_rgb_color(&hsv_result, rgb_result);
	}
	else
	{
		rgb_result->red = one_minus_u * rgb_lower_bound->red + u * rgb_upper_bound->red;
		rgb_result->green = one_minus_u * rgb_lower_bound->green + u * rgb_upper_bound->green;
		rgb_result->blue = one_minus_u * rgb_lower_bound->blue + u * rgb_upper_bound->blue;
	}

	match_assert_valid_real_rgb_color(THIS_FILE, 515, rgb_result);

	return rgb_result;
}

real_rgb_color *rgb_colors_interpolate_and_scale(real_rgb_color *rgb_result, unsigned long flags, real_argb_color const *argb_lower_bound, real_argb_color const *argb_upper_bound, real_rgb_color const *rgb_scale, real u)
{
	rgb_colors_interpolate(rgb_result, flags, &argb_lower_bound->rgb, &argb_upper_bound->rgb, u);

	if (rgb_scale)
	{
		match_assert_valid_real_rgb_color(THIS_FILE, 532, rgb_scale);

		if (argb_lower_bound->alpha > _real_epsilon || argb_upper_bound->alpha > _real_epsilon)
		{
			real alpha = (1.0f - u) * argb_lower_bound->alpha + u * argb_upper_bound->alpha;
			real one_minus_alpha = 1.0f - alpha;

			rgb_result->red = one_minus_alpha * rgb_scale->red + alpha * rgb_result->red;
			rgb_result->green = one_minus_alpha * rgb_scale->green + alpha * rgb_result->green;
			rgb_result->blue = one_minus_alpha * rgb_scale->blue + alpha * rgb_result->blue;
		}
		else
		{
			rgb_result->red = rgb_scale->red * rgb_result->red;
			rgb_result->green = rgb_scale->green * rgb_result->green;
			rgb_result->blue = rgb_scale->blue * rgb_result->blue;
		}
	}

	match_assert_valid_real_rgb_color(THIS_FILE, 552, rgb_result);

	return rgb_result;
}

argb_color *real_argb_color_to_argb_color(real_argb_color const *real_argb, argb_color *argb)
{
	real multiplier = UNSIGNED_SHORT_MAX;
	long temporary_component;

	__asm
	{
		mov edx, real_argb
		fld [edx]real_argb_color.alpha
		fld [edx]real_argb_color.red
		fld [edx]real_argb_color.green
		fld [edx]real_argb_color.blue
		fld multiplier
		fmul st(4), st
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		mov edx, argb
		fistp temporary_component
		mov ax, word ptr temporary_component
		mov [edx]argb_color.blue, ax
		fistp temporary_component
		mov ax, word ptr temporary_component
		mov [edx]argb_color.green, ax
		fistp temporary_component
		mov ax, word ptr temporary_component
		mov [edx]argb_color.red, ax
		fistp temporary_component
		mov ax, word ptr temporary_component
		mov [edx]argb_color.alpha, ax
	}

	return argb;
}

rgb_color *real_rgb_color_to_rgb_color(real_rgb_color const *real_rgb, rgb_color *rgb)
{
	real multiplier = UNSIGNED_SHORT_MAX;
	long temporary_component;

	__asm
	{
		mov edx, real_rgb
		fld [edx]real_rgb_color.red
		fld [edx]real_rgb_color.green
		fld [edx]real_rgb_color.blue
		fld multiplier
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		mov edx, rgb
		fistp temporary_component
		mov ax, word ptr temporary_component
		mov [edx]rgb_color.blue, ax
		fistp temporary_component
		mov ax, word ptr temporary_component
		mov [edx]rgb_color.green, ax
		fistp temporary_component
		mov ax, word ptr temporary_component
		mov [edx]rgb_color.red, ax
	}

	return rgb;
}

unsigned long __cdecl real_argb_color_to_pixel32(real_argb_color const *color)
{
	real multiplier = UNSIGNED_CHAR_MAX;
	long b, g, r, a;
	unsigned long result = 0;

	match_assert_valid_real_argb_color(THIS_FILE, 646, color);

	__asm
	{
		mov edx, color
		fld [edx]real_argb_color.alpha
		fld [edx]real_argb_color.red
		fld [edx]real_argb_color.green
		fld [edx]real_argb_color.blue
		fld multiplier
		fmul st(4), st
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp b
		fistp g
		fistp r
		fistp a
		mov edx, b
		mov ebx, g
		mov ecx, r
		mov eax, a
		shl ebx, 8
		shl ecx, 16
		shl eax, 24
		or edx, ebx
		or edx, ecx
		or edx, eax
		mov result, edx
	}

#ifdef DEBUG
	{
		unsigned long verify;

		__asm
		{
			mov edx, color
			fld [edx]real_argb_color.alpha
			fld [edx]real_argb_color.red
			fld [edx]real_argb_color.green
			fld [edx]real_argb_color.blue
			fld multiplier
			fmul st(4), st
			fmul st(3), st
			fmul st(2), st
			fmulp st(1), st
			fistp verify
			and verify, 0xFF
			mov edx, verify
			fistp verify
			and verify, 0xFF
			shl verify, 8
			or edx, verify
			fistp verify
			and verify, 0xFF
			shl verify, 16
			or edx, verify
			fistp verify
			shl verify, 24
			or edx, verify
			mov verify, edx
		}

		match_assert(THIS_FILE, 745, verify == result);
	}
#endif

	return result;
}

unsigned long __cdecl real_rgb_color_to_pixel32(real_rgb_color const *color)
{
	real multiplier = UNSIGNED_CHAR_MAX;
	unsigned long result = 0;

	match_assert_valid_real_rgb_color(THIS_FILE, 758, color);

	__asm
	{
		mov edx, color
		fld [edx]real_rgb_color.red
		fld [edx]real_rgb_color.green
		fld [edx]real_rgb_color.blue
		fld multiplier
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp result
		and result, 0xFF
		mov edx, result
		fistp result
		and result, 0xFF
		shl result, 8
		or edx, result
		fistp result
		and result, 0xFF
		shl result, 16
		or edx, result
		mov result, edx
	}

	return result;
}

unsigned long __cdecl real_a_rgb_color_to_pixel32(real alpha, real_rgb_color const *color)
{
	real multiplier = UNSIGNED_CHAR_MAX;
	unsigned long result = 0;

	match_assert(THIS_FILE, 800, alpha>=0.0f && alpha<=1.0f);
	match_assert_valid_real_rgb_color(THIS_FILE, 801, color);

	__asm
	{
		mov edx, color
		fld alpha
		fld [edx]real_rgb_color.red
		fld [edx]real_rgb_color.green
		fld [edx]real_rgb_color.blue
		fld multiplier
		fmul st(4), st
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp result
		and result, 0xFF
		mov edx, result
		fistp result
		and result, 0xFF
		shl result, 8
		or edx, result
		fistp result
		and result, 0xFF
		shl result, 16
		or edx, result
		fistp result
		shl result, 24
		or edx, result
		mov result, edx
	}

	return result;
}

unsigned long __cdecl real_alpha_to_pixel32(real alpha)
{
	real multiplier = UNSIGNED_CHAR_MAX;
	unsigned long result = 0;

	match_assert(THIS_FILE, 848, alpha>=0.0f && alpha<=1.0f);

	__asm
	{
		fld alpha
		fld multiplier
		fmulp st(1), st
		fistp result
		shl result, 24
	}

	return result;
}

unsigned long real_intensity_to_pixel32(real intensity)
{
	unsigned long result = 0;

	match_assert(THIS_FILE, 874, intensity>=0.0f && intensity<=1.0f);

	{
		real_rgb_color rgb;

		rgb.red = intensity;
		rgb.green = intensity;
		rgb.blue = intensity;
		result = real_rgb_color_to_pixel32(&rgb);
	}

	return result;
}

unsigned long real_alpha_intensity_to_pixel32(real alpha, real intensity)
{
	unsigned long result = 0;

	match_assert(THIS_FILE, 891, alpha>=0.0f && alpha<=1.0f);
	match_assert(THIS_FILE, 892, intensity>=0.0f && intensity<=1.0f);

	{
		real_argb_color argb;

		argb.alpha = alpha;
		argb.red = intensity;
		argb.green = intensity;
		argb.blue = intensity;
		result = real_argb_color_to_pixel32(&argb);
	}

	return result;
}

bool valid_real_rgb_color(real_rgb_color const *c)
{
	return valid_real(c->red) && valid_real(c->green) && valid_real(c->blue)
		&& c->red >= 0.0f && c->red <= 1.0f
		&& c->green >= 0.0f && c->green <= 1.0f
		&& c->blue >= 0.0f && c->blue <= 1.0f;
}

bool valid_real_argb_color(real_argb_color const *c)
{
	return valid_real(c->alpha) && c->alpha >= 0.0f && c->alpha <= 1.0f && valid_real_rgb_color(&c->rgb);
}
