/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/targa_file.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\bitmaps\\targa_file.cpp"

enum
{
	MAXIMUM_INPUT_IMAGE_WIDTH = 4096
};

enum
{
	TGA_IMAGE_DESCRIPTOR_ALPHA_MASK = MASK(_tga_image_descriptor_horizontal_orientation_bit)
};

/* ---------- types */

struct tga_pixel24
{
	byte blue;
	byte green;
	byte red;
};

/* ---------- public code */

bitmap_data *targa_import(file_reference *file)
{
	unsigned long file_error = 0;
	bitmap_data *bitmap = NULL;

	if (file_open(file, FLAG(_permission_read_bit), &file_error))
	{
		tga_header header;
		byte const desired_tga_header[12] = { 0, 0, _tga_image_type_uncompressed_true_color, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
		short format;

		if (file_read(file, sizeof(header), false, &header) &&
			csmemcmp(&header, desired_tga_header, sizeof(desired_tga_header)) == 0)
		{
			long bytes_per_pixel;

			if (header.depth == 32)
			{
				format = _bitmap_format_a8r8g8b8;
				bytes_per_pixel = 4;
			}
			else if (header.depth == 24)
			{
				format = _bitmap_format_x8r8g8b8;
				bytes_per_pixel = 4;
			}
			else if (header.depth == 16)
			{
				byte alpha_bits = header.image_descriptor & TGA_IMAGE_DESCRIPTOR_ALPHA_MASK;

				switch (alpha_bits)
				{
				case 0: format = _bitmap_format_r5g6b5; break;
				case 1: format = _bitmap_format_a1r5g5b5; break;
				case 4: format = _bitmap_format_a4r4g4b4; break;
				default: format = NONE; break;
				}

				bytes_per_pixel = 2;
			}
			else
			{
				format = NONE;
			}

			if (format != NONE)
			{
				short const mipmap_level = 0;

				bitmap = bitmap_2d_new(header.width, header.height, mipmap_level, format);
				if (bitmap)
				{
					bool success = true;

					for (long row = 0; success && row < bitmap->height; row++)
					{
						switch (bitmap->format)
						{
						case _bitmap_format_r5g6b5:
						case _bitmap_format_a1r5g5b5:
						case _bitmap_format_a4r4g4b4:
						case _bitmap_format_a8r8g8b8:
							success = file_read(file, bitmap->width * bytes_per_pixel, false, bitmap_2d_address(bitmap, 0, (short)row, mipmap_level));
							break;

						case _bitmap_format_x8r8g8b8:
							{
								tga_pixel24 convert_row_pixels[MAXIMUM_INPUT_IMAGE_WIDTH];
								pixel32 *row_pixels = (pixel32 *)bitmap_2d_address(bitmap, 0, (short)row, mipmap_level);

								match_assert(THIS_FILE, 259, bitmap->width<=MAXIMUM_INPUT_IMAGE_WIDTH);

								success = file_read(file, bitmap->width * sizeof(tga_pixel24), false, convert_row_pixels);
								if (success)
								{
									for (long i = 0; i < bitmap->width; i++)
									{
										row_pixels[i] = PIXEL32_FROM_ARGB(0xff,
											convert_row_pixels[i].red,
											convert_row_pixels[i].green,
											convert_row_pixels[i].blue);
									}
								}
							}
							break;

						default:
							match_unreachable(THIS_FILE, 274);
							break;
						}
					}

					if (success)
					{
						if (TEST_BIT(header.image_descriptor, _tga_image_descriptor_horizontal_orientation_bit))
						{
							switch (bitmap->format)
							{
							case _bitmap_format_r5g6b5:
							case _bitmap_format_a1r5g5b5:
							case _bitmap_format_a4r4g4b4:
								{
									for (long row = 0; row < bitmap->height; row++)
									{
										word *row_pixels = (word *)bitmap_2d_address(bitmap, 0, (short)row, mipmap_level);

										for (long i = 0, j = bitmap->width - 1; i < j; i++, j--)
										{
											word temp = row_pixels[i];

											row_pixels[i] = row_pixels[j];
											row_pixels[j] = temp;
										}
									}
								}
								break;

							case _bitmap_format_x8r8g8b8:
							case _bitmap_format_a8r8g8b8:
								{
									for (long row = 0; row < bitmap->height; row++)
									{
										pixel32 *row_pixels = (pixel32 *)bitmap_2d_address(bitmap, 0, (short)row, mipmap_level);

										for (long i = 0, j = bitmap->width - 1; i < j; i++, j--)
										{
											pixel32 temp = row_pixels[i];

											row_pixels[i] = row_pixels[j];
											row_pixels[j] = temp;
										}
									}
								}
								break;

							default:
								match_unreachable(THIS_FILE, 318);
								break;
							}
						}

						if (TEST_BIT(header.image_descriptor, _tga_image_descriptor_vertical_orientation_bit))
						{
							match_assert(THIS_FILE, 325, bitmap->width<=MAXIMUM_INPUT_IMAGE_WIDTH);

							for (long i = 0, j = bitmap->height - 1; i < j; i++, j--)
							{
								pixel32 swap_buffer[MAXIMUM_INPUT_IMAGE_WIDTH];
								void *top_row = bitmap_2d_address(bitmap, 0, (short)i, mipmap_level);
								void *bottom_row = bitmap_2d_address(bitmap, 0, (short)j, mipmap_level);

								csmemcpy(swap_buffer, top_row, bitmap->width * bytes_per_pixel);
								csmemcpy(top_row, bottom_row, bitmap->width * bytes_per_pixel);
								csmemcpy(bottom_row, swap_buffer, bitmap->width * bytes_per_pixel);
							}
						}
					}

					if (!success)
					{
						error(_error_silent, "tga file does not appear to be valid");

						bitmap_delete(bitmap);
						bitmap = NULL;
					}
				}
			}
		}
	}
	else
	{
		error(_error_silent, "file not found");
	}

	return bitmap;
}
