/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/targa_file.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "..\\bitmaps\\targa_file.cpp"

enum
{
	MAXIMUM_INPUT_IMAGE_WIDTH = 4096
};

enum
{
	_tga_image_type_none = 0,
	_tga_image_type_uncompressed_color_mapped,
	_tga_image_type_uncompressed_true_color,
	_tga_image_type_uncompressed_black_and_white
};

enum
{
	_tga_image_descriptor_horizontal_orientation_bit = 4,
	_tga_image_descriptor_vertical_orientation_bit,

	TGA_IMAGE_DESCRIPTOR_ALPHA_MASK = MASK(_tga_image_descriptor_horizontal_orientation_bit)
};

/* ---------- types */

struct tga_pixel24
{
	byte blue;
	byte green;
	byte red;
};

#pragma pack(push, 1)
struct tga_header
{
	byte id_length;
	byte color_map_type;
	byte image_type;
	word first_color_map_entry_index;
	word color_map_length;
	byte color_map_entry_size;
	word x_origin;
	word y_origin;
	word width;
	word height;
	byte depth;
	byte image_descriptor;
};
#pragma pack(pop)

/* ---------- public code */

bool targa_export(s_file_reference *file, bitmap_data const *bitmap)
{
	bool success = false;
	byte image_descriptor_alpha_bits;
	byte image_bytes_per_pixel;
	unsigned long dwErrorCode = 0;

	match_assert(THIS_FILE, 101, file != NULL);
	match_assert(THIS_FILE, 102, bitmap != NULL);
	match_assert(THIS_FILE, 103, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 104, bitmap->width<=MAXIMUM_INPUT_IMAGE_WIDTH);

	if (file_create(file) && file_open(file, FLAG(_permission_write_bit), &dwErrorCode))
	{
		switch (bitmap->format)
		{
		case _bitmap_format_r5g6b5:
			image_descriptor_alpha_bits = 0;
			image_bytes_per_pixel = 2;
			break;

		case _bitmap_format_a1r5g5b5:
			image_descriptor_alpha_bits = 1;
			image_bytes_per_pixel = 2;
			break;

		case _bitmap_format_a4r4g4b4:
			image_descriptor_alpha_bits = 4;
			image_bytes_per_pixel = 2;
			break;

		case _bitmap_format_x8r8g8b8:
			image_descriptor_alpha_bits = 0;
			image_bytes_per_pixel = 3;
			break;

		case _bitmap_format_a8r8g8b8:
			image_descriptor_alpha_bits = 8;
			image_bytes_per_pixel = 4;
			break;

		default:
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2394).c_str());
#else
			error(_error_silent, "unsupported pixel format");
#endif
			image_bytes_per_pixel = 0;
			break;
		}

		if (image_bytes_per_pixel != 0)
		{
			short const mipmap_level = 0;
			tga_header header;

			header.id_length = 0;
			header.color_map_type = 0;
			header.image_type = _tga_image_type_uncompressed_true_color;
			header.first_color_map_entry_index = 0;
			header.color_map_length = 0;
			header.color_map_entry_size = 0;
			header.x_origin = 0;
			header.y_origin = 0;
			header.width = bitmap->width;
			header.height = bitmap->height;
			header.depth = 8 * image_bytes_per_pixel;
			header.image_descriptor = image_descriptor_alpha_bits;

			success = file_write(file, sizeof(header), &header);
			if (success)
			{
				for (long row = 0; success && row < bitmap->height; row++)
				{
					tga_pixel24 rgb888_pixels[MAXIMUM_INPUT_IMAGE_WIDTH];
					void const *source_pixels = bitmap_2d_address(bitmap, 0, (short)row, mipmap_level);

					if (bitmap->format == _bitmap_format_x8r8g8b8)
					{
						pixel32 const *row_pixels = (pixel32 const *)source_pixels;

						for (long pixel_index = 0; pixel_index < bitmap->width; pixel_index++)
						{
							rgb888_pixels[pixel_index].red = (byte)((row_pixels[pixel_index] & 0x00ff0000) >> 16);
							rgb888_pixels[pixel_index].green = (byte)((row_pixels[pixel_index] & 0x0000ff00) >> 8);
							rgb888_pixels[pixel_index].blue = (byte)(row_pixels[pixel_index] & 0x000000ff);
						}

						source_pixels = rgb888_pixels;
					}

					success = file_write(file, bitmap->width * image_bytes_per_pixel, source_pixels);
				}
			}
		}

		file_close(file);
	}

	return success;
}

bitmap_data *targa_import(s_file_reference *file)
{
	unsigned long dwErrorCode = 0;
	bitmap_data *bitmap = NULL;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		byte const desired_tga_header[12] = { 0, 0, _tga_image_type_uncompressed_true_color, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
		tga_header header;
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

				bitmap = bitmap_2d_new(header.width, header.height, mipmap_level, format, 0);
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
								pixel32 *row_pixels = (pixel32 *)bitmap_2d_address(bitmap, 0, (short)row, mipmap_level);
								tga_pixel24 src_row[MAXIMUM_INPUT_IMAGE_WIDTH];

#ifdef TAG_BUILD
								if (bitmap->width > MAXIMUM_INPUT_IMAGE_WIDTH)
								{
									success = false;
									break;
								}
#else
								match_assert(THIS_FILE, 267, bitmap->width<=MAXIMUM_INPUT_IMAGE_WIDTH);
#endif

								success = file_read(file, bitmap->width * sizeof(tga_pixel24), false, src_row);
								if (success)
								{
									for (long i = 0; i < bitmap->width; i++)
									{
										row_pixels[i] = PIXEL32_FROM_ARGB(0xff,
											src_row[i].red,
											src_row[i].green,
											src_row[i].blue);
									}
								}
							}
							break;

						default:
							match_unreachable(THIS_FILE, 289);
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
								match_unreachable(THIS_FILE, 333);
								break;
							}
						}

#ifdef TAG_BUILD
						if (header.y_origin == 0)
#else
						if (TEST_BIT(header.image_descriptor, _tga_image_descriptor_vertical_orientation_bit))
#endif
						{
							match_assert(THIS_FILE, 345, bitmap->width<=MAXIMUM_INPUT_IMAGE_WIDTH);

							for (long i = 0, j = bitmap->height - 1; i < j; i++, j--)
							{
								byte temp[MAXIMUM_INPUT_IMAGE_WIDTH * sizeof(pixel32)];
								void *top_row = bitmap_2d_address(bitmap, 0, (short)i, mipmap_level);
								void *bottom_row = bitmap_2d_address(bitmap, 0, (short)j, mipmap_level);

								csmemcpy(temp, top_row, bitmap->width * bytes_per_pixel);
								csmemcpy(top_row, bottom_row, bitmap->width * bytes_per_pixel);
								csmemcpy(bottom_row, temp, bitmap->width * bytes_per_pixel);
							}
						}
					}

					if (!success)
					{
#ifdef TAG_BUILD
						error(_error_silent, c_string_resource(2395).c_str());
#else
						error(_error_silent, "tga file does not appear to be valid");
#endif

						bitmap_delete(bitmap);
						bitmap = NULL;
					}
				}
			}
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2396).c_str());
#else
		error(_error_silent, "file not found");
#endif
	}

	return bitmap;
}

unsigned long *targa_import_raw(char const *path, long *width, long *height)
{
	unsigned long *pixels = NULL;
	unsigned long error_code;
	s_file_reference file;

	file_reference_create_from_path(&file, path, false);

	if (file_open(&file, FLAG(_permission_read_bit), &error_code))
	{
		byte const desired_tga_header[12] = { 0, 0, _tga_image_type_uncompressed_true_color, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
		tga_header header;

		if (file_read(&file, sizeof(header), false, &header) &&
			csmemcmp(&header, desired_tga_header, sizeof(desired_tga_header)) == 0)
		{
			long image_width = header.width;
			long image_height = header.height;
			long buffer_size = image_width * image_height * sizeof(pixel32);

			if (header.depth == 32)
			{
				pixels = (unsigned long *)match_malloc(THIS_FILE, 409, buffer_size);
			}

			if (pixels)
			{
				bool success = file_read(&file, buffer_size, false, pixels);

				if (!success)
				{
					match_free(THIS_FILE, 418, pixels);
					pixels = NULL;
				}
			}

			if (pixels)
			{
				if (width)
				{
					*width = image_width;
				}

				/* writes the width here too, and never the height */
				if (height)
				{
					*width = image_width;
				}
			}
		}
	}

	return pixels;
}
