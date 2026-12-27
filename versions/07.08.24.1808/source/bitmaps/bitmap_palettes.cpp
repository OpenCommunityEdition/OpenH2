/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_palettes.h"

#ifdef TAG_BUILD
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/real_math.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\bitmaps\\bitmap_palettes.cpp"

#ifdef TAG_BUILD
static real const k_radians_per_degree = 0.0174532924f;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
long bitmap_generate_octagon_vector_palette(unsigned long *palette, char *description, long description_size, short grid_size, short clip_size, real range, real density);

static void diffuse_error(real_argb_color const *error, real scale, long x, long y, real_argb_color *error_terms, long width, long height);
#endif

/* ---------- globals */

/* Unit vectors as colors, from the one that points straight up outwards. The last one is no vector. */
unsigned long global_vector_palette[k_entries_in_palette_count] =
{
	0xFF7E7EFF, 0xFF7E7FFF, 0xFF7E80FF, 0xFF7E81FF, 0xFF7F7EFF, 0xFF7F7FFF, 0xFF7F80FF, 0xFF7F81FF,
	0xFF807EFF, 0xFF807FFF, 0xFF8080FF, 0xFF8081FF, 0xFF817EFF, 0xFF817FFF, 0xFF8180FF, 0xFF8181FF,
	0xFF7F82FF, 0xFF837FFF, 0xFF7D7FFF, 0xFF8183FF, 0xFF817CFF, 0xFF7C82FF, 0xFF8481FF, 0xFF7D7CFF,
	0xFF7F85FF, 0xFF847DFF, 0xFF7A80FF, 0xFF8484FF, 0xFF807AFF, 0xFF7C85FF, 0xFF877FFF, 0xFF7A7CFF,
	0xFF8288FF, 0xFF8479FF, 0xFF7883FF, 0xFF8884FF, 0xFF7C77FF, 0xFF7D89FF, 0xFF897BFF, 0xFF767DFF,
	0xFF8689FF, 0xFF8275FF, 0xFF7787FF, 0xFF8C81FF, 0xFF7877FF, 0xFF808DFF, 0xFF8977FF, 0xFF7381FF,
	0xFF8B88FF, 0xFF7E72FF, 0xFF788CFF, 0xFF8E7CFF, 0xFF7379FF, 0xFF858EFF, 0xFF8671FF, 0xFF7187FE,
	0xFF9085FE, 0xFF7871FE, 0xFF7C91FE, 0xFF8E76FE, 0xFF6E7EFE, 0xFF8C8EFE, 0xFF816DFE, 0xFF728EFE,
	0xFF937FFE, 0xFF7173FE, 0xFF8394FE, 0xFF8C6FFE, 0xFF6B85FE, 0xFF938BFE, 0xFF796BFE, 0xFF7794FE,
	0xFF9577FD, 0xFF6A78FD, 0xFF8B95FD, 0xFF8669FD, 0xFF6C8DFD, 0xFF9884FD, 0xFF716CFD, 0xFF7E99FD,
	0xFF936FFD, 0xFF6680FD, 0xFF9392FD, 0xFF7E65FD, 0xFF6F96FD, 0xFF9B7BFC, 0xFF6871FC, 0xFF879BFC,
	0xFF8D67FC, 0xFF658AFC, 0xFF9B8BFC, 0xFF7365FC, 0xFF779DFC, 0xFF9B71FC, 0xFF6279FC, 0xFF929AFC,
	0xFF8460FB, 0xFF6795FB, 0xFFA181FB, 0xFF6969FB, 0xFF81A1FB, 0xFF9666FB, 0xFF5E84FB, 0xFF9C94FB,
	0xFF785EFB, 0xFF6E9FFB, 0xFFA275FA, 0xFF5F71FA, 0xFF8EA2FA, 0xFF8D5DFA, 0xFF5F91FA, 0xFFA48AFA,
	0xFF6C60FA, 0xFF79A6FA, 0xFF9F68F9, 0xFF597DF9, 0xFF9B9DF9, 0xFF8058F9, 0xFF659EF9, 0xFFA97CF9,
	0xFF5F67F9, 0xFF87A9F8, 0xFF975CF8, 0xFF578BF8, 0xFFA694F8, 0xFF7157F8, 0xFF6FA8F8, 0xFFA86DF8,
	0xFF5673F7, 0xFF96A7F7, 0xFF8A54F7, 0xFF5B9AF7, 0xFFAE86F7, 0xFF625CF7, 0xFF7EAFF7, 0xFFA25EF6,
	0xFF5082F6, 0xFFA59FF6, 0xFF7A50F6, 0xFF64A8F6, 0xFFB075F6, 0xFF5567F5, 0xFF8FB0F5, 0xFF9552F5,
	0xFF5194F5, 0xFFB092F5, 0xFF6852F4, 0xFF72B2F4, 0xFFAC64F4, 0xFF4C77F4, 0xFFA1AAF4, 0xFF854AF4,
	0xFF58A5F3, 0xFFB780F3, 0xFF575BF3, 0xFF85B7F3, 0xFFA254F3, 0xFF498AF2, 0xFFB09EF2, 0xFF7149F2,
	0xFF65B3F2, 0xFFB66CF2, 0xFF4A6AF1, 0xFF99B5F1, 0xFF9248F1, 0xFF4C9EF1, 0xFFBB8DF0, 0xFF5D4FF0,
	0xFF78BCF0, 0xFFAF59F0, 0xFF427DF0, 0xFFACACEF, 0xFF7D42EF, 0xFF58B0EF, 0xFFBF78EF, 0xFF4C5CEE,
	0xFF8EBFEE, 0xFFA048EE, 0xFF4294EE, 0xFFBB9CED, 0xFF6743ED, 0xFF69BEED, 0xFFBB61ED, 0xFF3F6FED,
	0xFFA4B9EC, 0xFF8C3DEC, 0xFF4AAAEC, 0xFFC486EB, 0xFF514DEB, 0xFF80C5EB, 0xFFAF4DEB, 0xFF3A86EA,
	0xFFB8ABEA, 0xFF743AEA, 0xFF5ABCEA, 0xFFC56DE9, 0xFF405FE9, 0xFF99C4E9, 0xFF9C3DE9, 0xFF3E9FE8,
	0xFFC696E8, 0xFF5B40E8, 0xFF70C9E7, 0xFFBD55E7, 0xFF3576E7, 0xFFB1BAE7, 0xFF8334E6, 0xFF4AB6E6,
	0xFFCD7DE6, 0xFF454EE5, 0xFF8ACDE5, 0xFFAD40E5, 0xFF3391E4, 0xFFC4A7E4, 0xFF6834E4, 0xFF5EC8E3,
	0xFFCA61E3, 0xFF3465E3, 0xFFA5C8E3, 0xFF9531E2, 0xFF3BACE2, 0xFFD18EE2, 0xFF4E3FE1, 0xFF79D3E1,
	0xFFBD48E1, 0xFF2C80E0, 0xFFBEB9E0, 0xFF792CE0, 0xFF4CC3DF, 0xFFD471DF, 0xFF3852DF, 0xFF96D3DE,
	0xFFA833DE, 0xFF2F9EDD, 0xFFD1A1DD, 0xFF5B31DD, 0xFF66D4DC, 0xFFCC54DC, 0xFF296DDC, 0xFFB3C9DB,
	0xFF8C27DB, 0xFF3BBADB, 0xFFDA84DA, 0xFF4040DA, 0xFF84DBD9, 0xFFBB3AD9, 0xFF258CD9, 0xFFCBB5D8,
	0xFF6C26D8, 0xFF52D0D8, 0xFFD964D7, 0xFF2B59D7, 0xFFA4D7D6, 0xFFA027D6, 0xFF2CACD6, 0x008080FF
};

/* ---------- public code */

#ifndef TAG_BUILD

long bitmap_generate_vector_palette(unsigned long **palette)
{
	match_vassert(THIS_FILE, 60, false, "palettes may only be built in the tool version");

	return 0;
}

bool bitmap_palettize(bitmap_data const *source_bitmap, bool vectors, bool dither, unsigned long const *palette, bitmap_data *destination_bitmap, short mipmap_index)
{
	match_vassert(THIS_FILE, 73, false, "palettization may only be performed in the tool version");

	return false;
}

unsigned char bitmap_palette_find_closest_match(bool vectors, unsigned long const *palette, real_argb_color const *color)
{
	match_vassert(THIS_FILE, 83, false, "palettization may only be performed in the tool version");

	return 0;
}

#else

unsigned char bitmap_palette_find_closest_match(bool vectors, unsigned long const *palette, real_argb_color const *color)
{
	static real_vector3d palette_vectors[k_entries_in_palette_count];
	static bool palette_vectors_initialized = false;
	real const alpha_threshold = 0.5f;
	short closest_match_index = NONE;
	real closest_match_error = REAL_MAX;
	real_vector3d color_vector;
	short index;

	if (color->alpha <= alpha_threshold)
	{
		closest_match_index = k_entries_in_palette_count - 1;
	}
	else
	{
		if (vectors)
		{
			match_assert(THIS_FILE, 123, palette == global_vector_palette);

			if (!palette_vectors_initialized)
			{
				for (index = 0; index < k_entries_in_palette_count && palette[index]; index++)
				{
					palette_vectors[index].i = 2.0f * (PIXEL32_RED(global_vector_palette[index]) / 255.0f) - 1.0f;
					palette_vectors[index].j = 2.0f * (PIXEL32_GREEN(global_vector_palette[index]) / 255.0f) - 1.0f;
					palette_vectors[index].k = 2.0f * (PIXEL32_BLUE(global_vector_palette[index]) / 255.0f) - 1.0f;
					normalize3d(&palette_vectors[index]);
				}

				palette_vectors_initialized = true;
			}

			color_vector.i = 2.0f * color->red - 1.0f;
			color_vector.j = 2.0f * color->green - 1.0f;
			color_vector.k = 2.0f * color->blue - 1.0f;
			normalize3d(&color_vector);
		}

		for (index = 0; index < k_entries_in_palette_count - 1 && palette[index]; index++)
		{
			real error;

			if (vectors)
			{
				error = 1.0f - dot_product3d(&color_vector, &palette_vectors[index]);
			}
			else
			{
				real red = fabs(PIXEL32_RED(palette[index]) / 255.0f - color->red);
				real green = fabs(PIXEL32_GREEN(palette[index]) / 255.0f - color->green);
				real blue = fabs(PIXEL32_BLUE(palette[index]) / 255.0f - color->blue);

				error = red * red + green * green + blue * blue;
			}

			if (error < closest_match_error)
			{
				closest_match_error = error;
				closest_match_index = index;
			}
		}
	}

	match_assert(THIS_FILE, 170, closest_match_index!=NONE);

	return (unsigned char)closest_match_index;
}

bool bitmap_palettize(bitmap_data const *source_bitmap, bool vectors, bool dither, unsigned long const *palette, bitmap_data *destination_bitmap, short mipmap_index)
{
	long pixel_count = bitmap_get_pixel_count(source_bitmap);
	real_argb_color *error_terms;
	bool success = true;

	error_terms = (real_argb_color *)match_malloc(THIS_FILE, 210, pixel_count * sizeof(real_argb_color));

	if (error_terms)
	{
		unsigned long const *source_pixels = (unsigned long const *)bitmap_mipmap_address(source_bitmap, 0);
		unsigned long const *source = source_pixels;
		byte *destination_pixels = (byte *)bitmap_mipmap_address(destination_bitmap, mipmap_index);
		byte *destination = destination_pixels;
		real_argb_color *error_term = error_terms;
		long width = bitmap_mipmap_get_width(destination_bitmap, mipmap_index);
		long height = bitmap_mipmap_get_height(destination_bitmap, mipmap_index);
		long x;
		long y;

		match_assert(THIS_FILE, 223, width == bitmap_mipmap_get_width(source_bitmap, 0));
		match_assert(THIS_FILE, 224, height == bitmap_mipmap_get_height(source_bitmap, 0));

		csmemset(error_terms, 0, pixel_count * sizeof(real_argb_color));

		for (y = 0; y < height; y++)
		{
			for (x = 0; x < width; x++)
			{
				real_argb_color original_color;
				real_argb_color desired_color;
				real_argb_color actual_color;
				real_argb_color pixel_error;
				byte palette_index;

				pixel32_to_real_argb_color(*source, &original_color);

				if (dither)
				{
					desired_color.alpha = original_color.alpha - error_term->alpha;
					desired_color.red = original_color.red - error_term->red;
					desired_color.green = original_color.green - error_term->green;
					desired_color.blue = original_color.blue - error_term->blue;
				}
				else
				{
					desired_color = original_color;
				}

				palette_index = bitmap_palette_find_closest_match(vectors, palette, &desired_color);
				match_assert(THIS_FILE, 257, (palette_index >= 0) && (palette_index < k_entries_in_palette_count));

				*destination = palette_index;

				if (dither)
				{
					pixel32_to_real_argb_color(palette[palette_index], &actual_color);

					pixel_error.alpha = actual_color.alpha - original_color.alpha;
					pixel_error.red = actual_color.red - original_color.red;
					pixel_error.green = actual_color.green - original_color.green;
					pixel_error.blue = actual_color.blue - original_color.blue;

					diffuse_error(&pixel_error, 7.0f / 16.0f, x + 1, y, error_terms, width, height);
					diffuse_error(&pixel_error, 3.0f / 16.0f, x - 1, y + 1, error_terms, width, height);
					diffuse_error(&pixel_error, 5.0f / 16.0f, x, y + 1, error_terms, width, height);
					diffuse_error(&pixel_error, 1.0f / 16.0f, x + 1, y + 1, error_terms, width, height);
				}

				source++;
				destination++;
				error_term++;
			}
		}

		match_free(THIS_FILE, 283, error_terms);
	}
	else
	{
		error(_error_silent, c_string_resource(2381).c_str());
		success = false;
	}

	return success;
}

/* A grid of vectors whose corners are clipped, denser around the one that points straight up. */
long bitmap_generate_octagon_vector_palette(unsigned long *palette, char *description, long description_size, short grid_size, short clip_size, real range, real density)
{
	short palette_index = 0;
	short grid_radius = (grid_size - 1) / 2;
	short clip_distance = grid_radius - clip_size;
	short y;
	short x;

	match_assert(THIS_FILE, 316, range >=0.1f && range <=1.0f);
	match_assert(THIS_FILE, 317, density>=0.1f && density<=1.0f);
	match_assert(THIS_FILE, 318, description);

	csnzprintf(description, description_size, "bitmap_generate_octagon_vector_palette: grid_size %d, clip_size %d, range %.3f, density %.3f", grid_size, clip_size, range, density);

	for (y = 0; y < grid_size; y++)
	{
		for (x = 0; x < grid_size; x++)
		{
			if (y + x >= clip_distance &&
				grid_size + y - x - 1 >= clip_distance &&
				grid_size - y + x - 1 >= clip_distance &&
				2 * grid_size - y - x - 2 >= clip_distance)
			{
				real_vector3d normal;

				match_assert(THIS_FILE, 333, palette_index<k_entries_in_palette_count - 1);

				normal.i = (x - grid_radius) / (real)grid_radius;
				normal.j = (y - grid_radius) / (real)grid_radius;

				if (normal.i >= 0.0f)
				{
					normal.i = range * pow(normal.i, density);
				}
				else
				{
					normal.i = -range * pow(-normal.i, density);
				}

				if (normal.j >= 0.0f)
				{
					normal.j = range * pow(normal.j, density);
				}
				else
				{
					normal.j = -range * pow(-normal.j, density);
				}

				normal.k = sqrt(1.0f - normal.i * normal.i - normal.j * normal.j);

				palette[palette_index++] = PIXEL32_FROM_ARGB(
					0xFF,
					PIN(real_to_long_round(((1.0f + normal.i) / 2.0f) * 255.0f + 0.5f), 0, 255),
					PIN(real_to_long_round(((1.0f + normal.j) / 2.0f) * 255.0f + 0.5f), 0, 255),
					PIN(real_to_long_round(((1.0f + normal.k) / 2.0f) * 255.0f + 0.5f), 0, 255));
			}
		}
	}

	return palette_index;
}

/* Starts with a square of the vectors around the one that points straight up, then follows a spiral outwards until the palette is full. */
long bitmap_generate_spiral_vector_palette(unsigned long *palette, char *description, long description_size, long central_grid_radius, real spiral_theta, real initial_growth, real maximum_phi)
{
	long maximum_palette_index = k_entries_in_palette_count - 1;
	real theta;
	real phi;
	real growth;
	real growth_acceleration;
	long palette_index = 0;
	long y;
	long x;

	match_assert(THIS_FILE, 372, palette);
	match_assert(THIS_FILE, 373, description);
	match_assert(THIS_FILE, 374, central_grid_radius >= 0 && SQR(2*central_grid_radius) <= k_entries_in_palette_count);
	match_assert(THIS_FILE, 375, spiral_theta >= 0.1f && spiral_theta <= 360.0f);
	match_assert(THIS_FILE, 376, initial_growth >= 0.0f && initial_growth <= 90.0f);
	match_assert(THIS_FILE, 377, maximum_phi >= 0.1f && maximum_phi <= 90.0f);

	csnzprintf(description, description_size, "bitmap_generate_spiral_vector_palette: central_grid_radius %d, spiral_theta %.3f, initial_growth %.3f, maximum_phi %.3f",
		central_grid_radius, spiral_theta, initial_growth, maximum_phi);

	spiral_theta *= k_radians_per_degree;
	initial_growth *= k_radians_per_degree;
	maximum_phi *= k_radians_per_degree;

	for (y = 128 - central_grid_radius; y <= 127 + central_grid_radius; y++)
	{
		for (x = 128 - central_grid_radius; x <= 127 + central_grid_radius; x++)
		{
			unsigned long pixel;
			real_vector3d normal;
			long blue;

			pixel = 0;
			pixel = (pixel & 0xFF00FFFF) | ((y & 0xFF) << 16);
			pixel = (pixel & 0xFFFF00FF) | ((x & 0xFF) << 8);

			normal.i = 2.0f * (y / 255.0f) - 1.0f;
			normal.j = 2.0f * (x / 255.0f) - 1.0f;
			normal.k = sqrt(1.0f - normal.i * normal.i - normal.j * normal.j);

			blue = PIN(real_to_long_round(((1.0f + normal.k) / 2.0f) * 255.0f + 0.5f), 0, 255);
			pixel = (pixel & 0xFFFFFF00) | (blue & 0xFF);
			pixel = (pixel & 0x00FFFFFF) | 0xFF000000;

			match_assert(THIS_FILE, 413, palette_index < k_entries_in_palette_count);

			palette[palette_index++] = pixel;
		}
	}

	growth = initial_growth;
	growth_acceleration = (maximum_phi - (maximum_palette_index - 1) * growth) / ((maximum_palette_index - 1) * (maximum_palette_index - 2) / 2);
	theta = 0.0f;
	phi = 0.0f;

	while (true)
	{
		bool duplicate = false;
		real_vector3d normal;
		unsigned long pixel;
		long index;

		normal.i = cos(theta) * sin(phi);
		normal.j = -sin(theta) * sin(phi);
		normal.k = cos(phi);

		pixel = PIXEL32_FROM_ARGB(
			0xFF,
			PIN(real_to_long_round(((1.0f + normal.i) / 2.0f) * 255.0f + 0.5f), 0, 255),
			PIN(real_to_long_round(((1.0f + normal.j) / 2.0f) * 255.0f + 0.5f), 0, 255),
			PIN(real_to_long_round(((1.0f + normal.k) / 2.0f) * 255.0f + 0.5f), 0, 255));

		for (index = 0; index < SQR(2 * central_grid_radius); index++)
		{
			if (pixel == palette[index])
			{
				duplicate = true;
				break;
			}
		}

		if (!duplicate)
		{
			palette[palette_index++] = pixel;

			if (palette_index >= maximum_palette_index)
			{
				break;
			}
		}

		theta += spiral_theta;
		phi += growth;
		growth += growth_acceleration;
	}

	return palette_index;
}

/* ---------- private code */

static void diffuse_error(real_argb_color const *error, real scale, long x, long y, real_argb_color *error_terms, long width, long height)
{
	if (x >= 0 && x < width && y >= 0 && y < height)
	{
		real_argb_color *destination = &error_terms[y * width + x];

		destination->alpha += scale * error->alpha;
		destination->red += scale * error->red;
		destination->green += scale * error->green;
		destination->blue += scale * error->blue;
	}
}

#endif
