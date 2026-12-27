/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_drawing.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\bitmaps\\bitmap_drawing.cpp"

/* How the pixels of a line are copied. */
enum
{
	_bitmap_copy_none = 0,
	_bitmap_copy_16bit,
	_bitmap_copy_a1r5g5b5_to_r5g6b5,
	_bitmap_copy_r5g6b5_to_a1r5g5b5,
	_bitmap_copy_r5g6b5_to_a8r8g8b8,
	_bitmap_copy_a4r4g4b4_to_a8r8g8b8,
	_bitmap_copy_a8r8g8b8,
	_bitmap_copy_a8r8g8b8_to_a1r5g5b5,
	_bitmap_copy_a8r8g8b8_to_r5g6b5,
	_bitmap_copy_a8r8g8b8_to_a4r4g4b4,
	_bitmap_copy_a8r8g8b8_blend,
	_bitmap_copy_a4r4g4b4_to_a8r8g8b8_blend,
	_bitmap_copy_a8r8g8b8_modulate,
	_bitmap_copy_a4r4g4b4_to_a8r8g8b8_modulate_blend,
	_bitmap_copy_a8r8g8b8_modulate_blend,
	NUMBER_OF_BITMAP_COPY_TRANSLATIONS
};

/* How a rectangle is filled. */
enum
{
	_bitmap_fill_write_16bit = 0,
	_bitmap_fill_blend_a1r5g5b5,
	_bitmap_fill_blend_r5g6b5
};

/* How a pixel of a line is drawn. */
enum
{
	_bitmap_pixel_write_8bit = 0,
	_bitmap_pixel_write_16bit,
	_bitmap_pixel_write_32bit,
	_bitmap_pixel_blend_a1r5g5b5,
	_bitmap_pixel_blend_r5g6b5,
	_bitmap_pixel_blend_a8r8g8b8
};

enum
{
	_bitmap_line_step_pixel = 0,
	_bitmap_line_step_vertical,
	_bitmap_line_step_horizontal
};

/* ---------- macros */

#define PIXEL32_TO_PIXEL16_4444_COLOR(color) ((((color) >> 16) & 0xf000) | (((color) >> 12) & 0xf00) | (((color) >> 8) & 0xf0) | (((color) >> 4) & 0xf))

#define PIXEL32_MODULATE(pixel, color) \
	PIXEL32_FROM_ARGB( \
		(PIXEL32_ALPHA(pixel) * PIXEL32_ALPHA(color)) >> 8, \
		(PIXEL32_RED(pixel) * PIXEL32_RED(color)) >> 8, \
		(PIXEL32_GREEN(pixel) * PIXEL32_GREEN(color)) >> 8, \
		(PIXEL32_BLUE(pixel) * PIXEL32_BLUE(color)) >> 8)

#define PIXEL32_BLEND(source, destination, alpha, inverse_alpha) \
	PIXEL32_FROM_ARGB( \
		MAX(alpha, PIXEL32_ALPHA(destination)), \
		((PIXEL32_RED(source) * (alpha)) >> 8) + ((PIXEL32_RED(destination) * (inverse_alpha)) >> 8), \
		((PIXEL32_GREEN(source) * (alpha)) >> 8) + ((PIXEL32_GREEN(destination) * (inverse_alpha)) >> 8), \
		((PIXEL32_BLUE(source) * (alpha)) >> 8) + ((PIXEL32_BLUE(destination) * (inverse_alpha)) >> 8))

#define PIXEL16_1555_TO_PIXEL16_565(pixel) ((word)((((pixel) << 1) & 0xffc0) | ((pixel) & 0x3f)))

#define PIXEL16_565_TO_PIXEL16_1555(pixel) ((word)((((pixel) >> 1) & 0x7fe0) | ((pixel) & 0x1f)))

#define PIXEL16_4444_COMPONENT(pixel, shift) (((pixel) >> (shift)) & 0xf)

/* The product of two components of 4 bits has 8. */
#define PIXEL16_4444_MODULATE(pixel, color) \
	PIXEL32_FROM_ARGB( \
		PIXEL16_4444_COMPONENT(pixel, 12) * PIXEL16_4444_COMPONENT(color, 12), \
		PIXEL16_4444_COMPONENT(pixel, 8) * PIXEL16_4444_COMPONENT(color, 8), \
		PIXEL16_4444_COMPONENT(pixel, 4) * PIXEL16_4444_COMPONENT(color, 4), \
		PIXEL16_4444_COMPONENT(pixel, 0) * PIXEL16_4444_COMPONENT(color, 0))

#define PIXEL32_TO_PIXEL16_565_COLOR(color) (((((((color) >> 16) & 0xf8) << 5) | (((color) >> 8) & 0xfc)) << 3) | (((color) >> 3) & 0x1f))

#define PIXEL16_1555_BLEND(source, destination, alpha, inverse_alpha) \
	((word)( \
		(((((destination) & 0x1f) * (inverse_alpha) + ((source) & 0x1f) * (alpha)) >> 8) & 0x1f) | \
		(((((destination) & 0x3ff) * (inverse_alpha) + ((source) & 0x3ff) * (alpha)) >> 8) & 0x3e0) | \
		((((destination) * (inverse_alpha) + (source) * (alpha)) >> 8) & 0x7c00)))

#define PIXEL16_565_BLEND(source, destination, alpha, inverse_alpha) \
	((word)( \
		(((((destination) & 0x1f) * (inverse_alpha) + ((source) & 0x1f) * (alpha)) >> 8) & 0x1f) | \
		(((((destination) & 0x7ff) * (inverse_alpha) + ((source) & 0x7ff) * (alpha)) >> 8) & 0x7e0) | \
		((((destination) * (inverse_alpha) + (source) * (alpha)) >> 8) & 0xf800)))

/* ---------- types */

struct line_data
{
	short two_dx;
	short two_dy;
	short x_step;
	short y_step;
	short dx;
	short dy;
	short error;
	point2d point;
	point2d end_point;
};

/* ---------- prototypes */

void bitmap_initialize_line(line_data *line, point2d const *p0, point2d const *p1);
bool bitmap_step_line(line_data *line, short step_mode);

/* ---------- globals */

/* From the format of the source to that of the destination, for each combination of the flags. */
short translation_table[k_bitmap_format_count][k_bitmap_format_count][1 << NUMBER_OF_BITMAP_COPY_FLAGS] =
{
	{0}, // a8
	{0}, // y8
	{0}, // ay8
	{0}, // a8y8
	{0}, // unused1
	{0}, // unused2
	{ // r5g6b5
		{0}, // a8
		{0}, // y8
		{0}, // ay8
		{0}, // a8y8
		{0}, // unused1
		{0}, // unused2
		{_bitmap_copy_16bit}, // r5g6b5
		{0}, // unused3
		{0}, // a1r5g5b5
		{0}, // a4r4g4b4
		{0}, // x8r8g8b8
		{_bitmap_copy_r5g6b5_to_a8r8g8b8, _bitmap_copy_r5g6b5_to_a8r8g8b8} // a8r8g8b8
	},
	{0}, // unused3
	{0}, // a1r5g5b5
	{ // a4r4g4b4
		{0}, // a8
		{0}, // y8
		{0}, // ay8
		{0}, // a8y8
		{0}, // unused1
		{0}, // unused2
		{0}, // r5g6b5
		{0}, // unused3
		{0}, // a1r5g5b5
		{_bitmap_copy_16bit}, // a4r4g4b4
		{0}, // x8r8g8b8
		{_bitmap_copy_a4r4g4b4_to_a8r8g8b8, _bitmap_copy_a4r4g4b4_to_a8r8g8b8_blend, _bitmap_copy_none, _bitmap_copy_a4r4g4b4_to_a8r8g8b8_modulate_blend} // a8r8g8b8
	},
	{ // x8r8g8b8
		{0}, // a8
		{0}, // y8
		{0}, // ay8
		{0}, // a8y8
		{0}, // unused1
		{0}, // unused2
		{_bitmap_copy_a8r8g8b8_to_r5g6b5}, // r5g6b5
		{0}, // unused3
		{0}, // a1r5g5b5
		{0}, // a4r4g4b4
		{0}, // x8r8g8b8
		{_bitmap_copy_a8r8g8b8, _bitmap_copy_a8r8g8b8, _bitmap_copy_a8r8g8b8_modulate, _bitmap_copy_a8r8g8b8_modulate} // a8r8g8b8
	},
	{ // a8r8g8b8
		{0}, // a8
		{0}, // y8
		{0}, // ay8
		{0}, // a8y8
		{0}, // unused1
		{0}, // unused2
		{_bitmap_copy_a8r8g8b8_to_r5g6b5}, // r5g6b5
		{_bitmap_copy_a8r8g8b8_to_a4r4g4b4}, // unused3
		{_bitmap_copy_a8r8g8b8_to_a1r5g5b5}, // a1r5g5b5
		{0}, // a4r4g4b4
		{0}, // x8r8g8b8
		{_bitmap_copy_a8r8g8b8, _bitmap_copy_a8r8g8b8_blend, _bitmap_copy_a8r8g8b8_modulate, _bitmap_copy_a8r8g8b8_modulate_blend} // a8r8g8b8
	},
	{0}, // unused4
	{0}, // unused5
	{0}, // dxt1
	{0}, // dxt3
	{0}, // dxt5
	{0}, // p8-bump
	{0}, // p8
};

/* ---------- public code */

void bitmap_draw_line(bitmap_data *destination, pixel32 color, rectangle2d const *clip_rectangle, real_point2d const *p0, real_point2d const *p1)
{
	short mode;
	long pixel;
	point2d integer_p0;
	point2d integer_p1;
	line_data line;
	short x0 = 0;
	short x1 = destination->width;
	short y0 = 0;
	short y1 = destination->height;
	short alpha = (short)PIXEL32_ALPHA(color);
	short inverse_alpha = 255 - alpha;

	match_assert(THIS_FILE, 55, destination->base_address);

	switch (destination->format)
	{
	case _bitmap_format_a8:
	case _bitmap_format_y8:
	case _bitmap_format_ay8:
		pixel = PIXEL32_ALPHA(color);
		mode = _bitmap_pixel_write_8bit;
		break;
	case _bitmap_format_r5g6b5:
		pixel = PIXEL32_TO_PIXEL16_565_COLOR(color);
		mode = (alpha != 255) ? _bitmap_pixel_blend_r5g6b5 : _bitmap_pixel_write_16bit;
		break;
	case _bitmap_format_a8r8g8b8:
		pixel = color;
		mode = (alpha != 255) ? _bitmap_pixel_blend_a8r8g8b8 : _bitmap_pixel_write_32bit;
		break;
	default:
		match_vassert(THIS_FILE, 81, false, csnzprintf(temporary, sizeof(temporary), "bitmap @%p has bad encoding #%d for draw_line_software()", destination, destination->format));
		break;
	}

	if (clip_rectangle)
	{
		if (clip_rectangle->x0 > x0)
		{
			x0 = clip_rectangle->x0;
		}
		if (clip_rectangle->x1 < x1)
		{
			x1 = clip_rectangle->x1;
		}
		if (clip_rectangle->y0 > y0)
		{
			y0 = clip_rectangle->y0;
		}
		if (clip_rectangle->y1 < y1)
		{
			y1 = clip_rectangle->y1;
		}
	}

	if (p0->y > p1->y)
	{
		real_point2d const *swap = p0;

		p0 = p1;
		p1 = swap;
	}

	integer_p0.x = (short)p0->x;
	integer_p0.y = (short)p0->y;
	integer_p1.x = (short)p1->x;
	integer_p1.y = (short)p1->y;
	bitmap_initialize_line(&line, &integer_p0, &integer_p1);

	do
	{
		if (line.point.x >= x0 && line.point.x < x1 && line.point.y >= y0 && line.point.y < y1)
		{
			void *address = bitmap_2d_address(destination, line.point.x, line.point.y, 0);

			switch (mode)
			{
			case _bitmap_pixel_write_8bit:
				*(byte *)address = (byte)pixel;
				break;
			case _bitmap_pixel_write_16bit:
				*(word *)address = (word)pixel;
				break;
			case _bitmap_pixel_write_32bit:
				*(pixel32 *)address = (pixel32)pixel;
				break;
			case _bitmap_pixel_blend_a1r5g5b5:
				{
					word destination_pixel = *(word *)address;

					*(word *)address = PIXEL16_1555_BLEND(pixel, destination_pixel, alpha, inverse_alpha);
				}
				break;
			case _bitmap_pixel_blend_r5g6b5:
				{
					word destination_pixel = *(word *)address;

					*(word *)address = PIXEL16_565_BLEND(pixel, destination_pixel, alpha, inverse_alpha);
				}
				break;
			case _bitmap_pixel_blend_a8r8g8b8:
				{
					pixel32 destination_pixel = *(pixel32 *)address;

					*(pixel32 *)address = PIXEL32_BLEND(pixel, destination_pixel, alpha, inverse_alpha);
				}
				break;
			}
		}
	}
	while (!bitmap_step_line(&line, _bitmap_line_step_pixel));
}

void bitmap_initialize_line(line_data *line, point2d const *p0, point2d const *p1)
{
	line->dx = p1->x - p0->x;
	line->dy = p1->y - p0->y;
	line->two_dx = 2 * ABS(line->dx);
	line->two_dy = 2 * ABS(line->dy);
	line->x_step = line->dx ? (line->dx >= 0 ? 1 : -1) : 0;
	line->y_step = line->dy ? (line->dy >= 0 ? 1 : -1) : 0;
	line->point = *p0;
	line->end_point = *p1;
	line->error = line->two_dx > line->two_dy ? line->two_dy - (line->two_dx >> 1) : line->two_dx - (line->two_dy >> 1);
}

bool bitmap_step_line(line_data *line, short step_mode)
{
	bool done = false;

	if (line->two_dx > line->two_dy)
	{
		if (line->point.x == line->end_point.x)
		{
			done = true;
		}
		else
		{
			switch (step_mode)
			{
			case _bitmap_line_step_pixel:
				if (line->error >= 0)
				{
					line->point.y += line->y_step;
					line->error -= line->two_dx;
				}
				line->point.x += line->x_step;
				line->error += line->two_dy;
				break;
			case _bitmap_line_step_horizontal:
				while (line->error < 0 && line->point.x != line->end_point.x)
				{
					line->error += line->two_dy;
					line->point.x += line->x_step;
				}
				break;
			}
		}
	}
	else
	{
		if (line->point.y == line->end_point.y)
		{
			done = true;
		}
		else
		{
			switch (step_mode)
			{
			case _bitmap_line_step_pixel:
				if (line->error >= 0)
				{
					line->point.x += line->x_step;
					line->error -= line->two_dy;
				}
				line->point.y += line->y_step;
				line->error += line->two_dx;
				break;
			case _bitmap_line_step_vertical:
				while (line->error < 0 && line->point.y != line->end_point.y)
				{
					line->error += line->two_dx;
					line->point.y += line->y_step;
				}
				break;
			}
		}
	}

	return done;
}

void bitmap_fill_rectangle(bitmap_data *destination, pixel32 color, rectangle2d const *rectangle, rectangle2d const *clip_rectangle)
{
	rectangle2d clipped_rectangle = *rectangle;

	match_assert(THIS_FILE, 274, destination);

	if (!clip_rectangle || intersect_rectangles2d(rectangle, clip_rectangle, &clipped_rectangle))
	{
		short mode;
		long pixel;
		short x0, x1, y0, y1;
		short width;
		short y;
		short alpha = (short)PIXEL32_ALPHA(color);
		short inverse_alpha = 255 - alpha;

		switch (destination->format)
		{
		case _bitmap_format_r5g6b5:
			pixel = PIXEL32_TO_PIXEL16_565_COLOR(color);
			mode = (alpha != 255) ? _bitmap_fill_blend_r5g6b5 : _bitmap_fill_write_16bit;
			break;
		default:
			match_vassert(THIS_FILE, 300, false, csnzprintf(temporary, sizeof(temporary), "bitmap @%p has bad encoding #%d for fill_rectangle()", destination, destination->format));
			break;
		}

		x0 = PIN(clipped_rectangle.x0, 0, destination->width);
		x1 = PIN(clipped_rectangle.x1, 0, destination->width);
		y0 = PIN(clipped_rectangle.y0, 0, destination->height);
		y1 = PIN(clipped_rectangle.y1, 0, destination->height);
		width = x1 - x0;

		for (y = y0; y < y1; y++)
		{
			short x;
			word *address = (word *)bitmap_2d_address(destination, x0, y, 0);

			switch (mode)
			{
			case _bitmap_fill_write_16bit:
				for (x = 0; x < width; x++)
				{
					*address++ = (word)pixel;
				}
				break;
			case _bitmap_fill_blend_a1r5g5b5:
				for (x = 0; x < width; x++)
				{
					word destination_pixel = *address;

					*address = PIXEL16_1555_BLEND(pixel, destination_pixel, alpha, inverse_alpha);
				}
				break;
			case _bitmap_fill_blend_r5g6b5:
				for (x = 0; x < width; x++)
				{
					word destination_pixel = *address;

					*address = PIXEL16_565_BLEND(pixel, destination_pixel, alpha, inverse_alpha);
				}
				break;
			}
		}
	}
}

void bitmap_copy(bitmap_data *destination, point2d const *destination_point, rectangle2d const *destination_clip_rectangle, bitmap_data const *source, rectangle2d const *source_rectangle, unsigned long color, short flags)
{
	rectangle2d adjusted_source_clip;
	rectangle2d adjusted_destination_clip;
	point2d source_point;
	point2d adjusted_destination_point;

	match_assert(THIS_FILE, 463, destination && source);

	set_rectangle2d(&adjusted_source_clip, 0, 0, source->width, source->height);
	if (source_rectangle)
	{
		intersect_rectangles2d(source_rectangle, &adjusted_source_clip, &adjusted_source_clip);
	}
	set_point2d(&source_point, adjusted_source_clip.x0, adjusted_source_clip.y0);

	set_rectangle2d(&adjusted_destination_clip, 0, 0, destination->width, destination->height);
	if (destination_clip_rectangle)
	{
		intersect_rectangles2d(destination_clip_rectangle, &adjusted_destination_clip, &adjusted_destination_clip);
	}

	if (destination_point)
	{
		offset_rectangle2d(&adjusted_source_clip, destination_point->x, destination_point->y);
	}
	offset_rectangle2d(&adjusted_source_clip, -source_point.x, -source_point.y);

	if (intersect_rectangles2d(&adjusted_source_clip, &adjusted_destination_clip, &adjusted_source_clip))
	{
		short translation;
		pixel32 converted_color;
		short y;

		set_point2d(&adjusted_destination_point, adjusted_source_clip.x0, adjusted_source_clip.y0);
		if (destination_point)
		{
			offset_rectangle2d(&adjusted_source_clip, -destination_point->x, -destination_point->y);
		}
		offset_rectangle2d(&adjusted_source_clip, source_point.x, source_point.y);

		match_assert(THIS_FILE, 485, adjusted_destination_point.x>=0);
		match_assert(THIS_FILE, 486, adjusted_destination_point.y>=0);
		match_vassert(THIS_FILE, 489, adjusted_destination_point.x + rectangle2d_width(&adjusted_source_clip)<=destination->width, csnzprintf(temporary, sizeof(temporary), "#%d+#%d(#%d,#%d)<=#%d", adjusted_destination_point.x, rectangle2d_width(&adjusted_source_clip), adjusted_source_clip.x0, adjusted_source_clip.x1, destination->width));
		match_vassert(THIS_FILE, 492, adjusted_destination_point.y + rectangle2d_height(&adjusted_source_clip)<=destination->height, csnzprintf(temporary, sizeof(temporary), "#%d+#%d(#%d,#%d)<=#%d", adjusted_destination_point.y, rectangle2d_height(&adjusted_source_clip), adjusted_source_clip.y0, adjusted_source_clip.y1, destination->height));

		translation = translation_table[source->format][destination->format][flags];
		if (!translation)
		{
			match_vassert(THIS_FILE, 497, false, csnzprintf(temporary, sizeof(temporary), "no copy bitmap translation exists to copy %s to %s. (flags=%d)", bitmap_format_get_string(source->format), bitmap_format_get_string(destination->format), flags));
		}
		else
		{
			switch (translation)
			{
			case _bitmap_copy_a8r8g8b8_modulate:
			case _bitmap_copy_a8r8g8b8_modulate_blend:
				converted_color = color;
				break;
			case _bitmap_copy_a4r4g4b4_to_a8r8g8b8_modulate_blend:
				converted_color = PIXEL32_TO_PIXEL16_4444_COLOR(color);
				break;
			}

			for (y = adjusted_source_clip.y0; y < adjusted_source_clip.y1; y++)
			{
				void *source_address = bitmap_2d_address(source, adjusted_source_clip.x0, y, 0);
				void *destination_address = bitmap_2d_address(destination, adjusted_destination_point.x, y - adjusted_source_clip.y0 + adjusted_destination_point.y, 0);
				short width = rectangle2d_width(&adjusted_source_clip);

				switch (translation)
				{
				case _bitmap_copy_16bit:
					while (width-- > 0)
					{
						*(word *)destination_address = *(word *)source_address;

						source_address = offset_pointer(source_address, sizeof(word));
						destination_address = offset_pointer(destination_address, sizeof(word));
					}
					break;
				case _bitmap_copy_a1r5g5b5_to_r5g6b5:
					while (width-- > 0)
					{
						word source_pixel = *(word *)source_address;

						source_address = offset_pointer(source_address, sizeof(word));

						*(word *)destination_address = PIXEL16_1555_TO_PIXEL16_565(source_pixel);

						destination_address = offset_pointer(destination_address, sizeof(word));
					}
					break;
				case _bitmap_copy_r5g6b5_to_a1r5g5b5:
					while (width-- > 0)
					{
						word source_pixel = *(word *)source_address;

						source_address = offset_pointer(source_address, sizeof(word));

						*(word *)destination_address = PIXEL16_565_TO_PIXEL16_1555(source_pixel);

						destination_address = offset_pointer(destination_address, sizeof(word));
					}
					break;
				case _bitmap_copy_r5g6b5_to_a8r8g8b8:
					while (width-- > 0)
					{
						word source_pixel = *(word *)source_address;

						source_address = offset_pointer(source_address, sizeof(word));

						*(pixel32 *)destination_address = PIXEL16_565_TO_PIXEL32(source_pixel);

						destination_address = offset_pointer(destination_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a4r4g4b4_to_a8r8g8b8:
					while (width-- > 0)
					{
						word source_pixel = *(word *)source_address;

						source_address = offset_pointer(source_address, sizeof(word));

						*(pixel32 *)destination_address = PIXEL16_4444_TO_PIXEL32(source_pixel);

						source_address = offset_pointer(source_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a4r4g4b4_to_a8r8g8b8_blend:
					while (width-- > 0)
					{
						word pixel = *(word *)source_address;

						source_address = offset_pointer(source_address, sizeof(word));
						pixel32 source_pixel = PIXEL16_4444_TO_PIXEL32(pixel);
						byte alpha = (byte)PIXEL32_ALPHA(source_pixel);
						byte inverse_alpha = 255 - (byte)PIXEL32_ALPHA(source_pixel);

						*(pixel32 *)destination_address = PIXEL32_BLEND(source_pixel, *(pixel32 *)destination_address, alpha, inverse_alpha);

						destination_address = offset_pointer(destination_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a4r4g4b4_to_a8r8g8b8_modulate_blend:
					while (width-- > 0)
					{
						pixel32 source_pixel;
						byte alpha;
						byte inverse_alpha;
						word pixel = *(word *)source_address;

						source_address = offset_pointer(source_address, sizeof(word));

						source_pixel = PIXEL16_4444_MODULATE(pixel, converted_color);
						alpha = (byte)PIXEL32_ALPHA(source_pixel);
						inverse_alpha = 255 - (byte)PIXEL32_ALPHA(source_pixel);
						*(pixel32 *)destination_address = PIXEL32_BLEND(source_pixel, *(pixel32 *)destination_address, alpha, inverse_alpha);

						destination_address = offset_pointer(destination_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a8r8g8b8:
					while (width-- > 0)
					{
						*(pixel32 *)destination_address = *(pixel32 *)source_address;

						source_address = offset_pointer(source_address, sizeof(pixel32));
						destination_address = offset_pointer(destination_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a8r8g8b8_blend:
					while (width-- > 0)
					{
						pixel32 source_pixel = *(pixel32 *)source_address;

						source_address = offset_pointer(source_address, sizeof(pixel32));
						byte alpha = (byte)PIXEL32_ALPHA(source_pixel);
						byte inverse_alpha = 255 - (byte)PIXEL32_ALPHA(source_pixel);

						*(pixel32 *)destination_address = PIXEL32_BLEND(source_pixel, *(pixel32 *)destination_address, alpha, inverse_alpha);

						destination_address = offset_pointer(destination_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a8r8g8b8_modulate:
					while (width-- > 0)
					{
						pixel32 pixel = *(pixel32 *)source_address;

						source_address = offset_pointer(source_address, sizeof(pixel32));

						*(pixel32 *)destination_address = PIXEL32_MODULATE(pixel, converted_color);

						destination_address = offset_pointer(destination_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a8r8g8b8_modulate_blend:
					while (width-- > 0)
					{
						byte alpha;
						byte inverse_alpha;
						pixel32 source_pixel = *(pixel32 *)source_address;

						source_address = offset_pointer(source_address, sizeof(pixel32));

						source_pixel = PIXEL32_MODULATE(source_pixel, converted_color);
						alpha = (byte)PIXEL32_ALPHA(source_pixel);
						inverse_alpha = 255 - (byte)PIXEL32_ALPHA(source_pixel);

						*(pixel32 *)destination_address = PIXEL32_BLEND(source_pixel, *(pixel32 *)destination_address, alpha, inverse_alpha);

						destination_address = offset_pointer(destination_address, sizeof(pixel32));
					}
					break;
				case _bitmap_copy_a8r8g8b8_to_r5g6b5:
					while (width-- > 0)
					{
						pixel32 source_pixel = *(pixel32 *)source_address;

						source_address = offset_pointer(source_address, sizeof(pixel32));

						*(word *)destination_address = PIXEL32_TO_PIXEL16_565(source_pixel);

						destination_address = offset_pointer(destination_address, sizeof(word));
					}
					break;
				case _bitmap_copy_a8r8g8b8_to_a1r5g5b5:
					while (width-- > 0)
					{
						pixel32 source_pixel = *(pixel32 *)source_address;

						source_address = offset_pointer(source_address, sizeof(pixel32));

						*(word *)destination_address = PIXEL32_TO_PIXEL16_1555(source_pixel);

						destination_address = offset_pointer(destination_address, sizeof(word));
					}
					break;
				default:
					match_halt(THIS_FILE, 698);
					break;
				}
			}
		}
	}

}

void bitmap_tile_and_bevel_rectangle(bitmap_data *destination, long bitmap_group_index, short sequence_index, rectangle2d const *rectangle, rectangle2d const *clip_rectangle, pixel32 color, long flags)
{
	match_vassert(THIS_FILE, 789, false, "unsupported");
}

void bitmap_frame_rectangle(bitmap_data *destination, pixel32 color, real_rectangle2d const *bounds, rectangle2d const *clip_rectangle)
{
	real_point2d p0;
	real_point2d p1;

	p0.x = bounds->x0;
	p0.y = bounds->y0;
	p1.x = bounds->x1 - 1.f;
	p1.y = bounds->y0;
	bitmap_draw_line(destination, color, clip_rectangle, &p0, &p1);

	p0.x = bounds->x1 - 1.f;
	p0.y = bounds->y1 - 1.f;
	bitmap_draw_line(destination, color, clip_rectangle, &p1, &p0);

	p1.x = bounds->x0;
	p1.y = bounds->y1 - 1.f;
	bitmap_draw_line(destination, color, clip_rectangle, &p0, &p1);

	p0.x = bounds->x0;
	p0.y = bounds->y0;
	bitmap_draw_line(destination, color, clip_rectangle, &p1, &p0);
}
