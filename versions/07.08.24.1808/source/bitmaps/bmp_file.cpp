/* Reads .BMP files. In the executable of tool only. bmp_import is called so in tool/import_bitmaps.cpp, the names of the static functions are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bmp_file.h"
#include "bitmaps/color_table_group.h"
#include "cseries/cseries_errors.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <new>

/* ---------- constants */

#define THIS_FILE "..\\bitmaps\\bmp_file.cpp"

enum
{
	MAXIMUM_INPUT_IMAGE_WIDTH = 4096,
	MAXIMUM_BMP_DIMENSION = 2048,
	MAXIMUM_BMP_FILE_SIZE = 100 * MEG,
	MAXIMUM_BMP_COLORS = 256
};

/* ---------- types */

/* what follows the signature "BM" */
struct bmp_file_header
{
	unsigned long file_size;
	word reserved[2];
	long pixels_offset;
};

struct bmp_info_header
{
	long header_size;
	long width;
	long height;
	short plane_count;
	short bits_per_pixel;
	long compression;
	long pixels_size;
	long horizontal_resolution;
	long vertical_resolution;
	long color_count;
	long important_color_count;
};

struct bmp_color
{
	byte blue;
	byte green;
	byte red;
	byte reserved;
};

/* ---------- prototypes */

static wchar_t const *bmp_import_from_memory(bitmap_data **out_bitmap, color_table **out_color_table, void const *data, long data_size);
static long bmp_get_bytes_per_row(bmp_info_header const *info);
static bitmap_data *bmp_create_bitmap(bmp_info_header const *info, byte const *pixels, long bmp_bytes_per_row);
static color_table *bmp_create_color_table(bmp_info_header const *info, bmp_color const *colors, short color_count);

/* ---------- globals */

static long bmp_color_table_index = NONE;

/* ---------- code */

wchar_t const *bmp_import(s_file_reference *file, bitmap_data **bitmap)
{
	unsigned long dwErrorCode = 0;
	wchar_t const *result = NULL;

	if (file_open(file, FLAG(_permission_read_bit), &dwErrorCode))
	{
		unsigned long file_size = file_get_eof(file);

		/* twice as large as necessary: these were characters once */
		wchar_t *buffer = NULL;

		if (file_size < MAXIMUM_BMP_FILE_SIZE)
		{
			buffer = new wchar_t[file_size];
		}

		if (buffer)
		{
			if (file_read(file, file_size, false, buffer))
			{
				color_table *ct = NULL;

				result = bmp_import_from_memory(bitmap, &ct, buffer, file_size);

				if (ct && bmp_color_table_index != NONE)
				{
					tag_unload(bmp_color_table_index);
				}
			}
			else
			{
				result = L"unable to read from image file.";
			}
		}
		else
		{
			result = L"unable to fit image into memory.";
		}

		delete [] buffer;
		file_close(file);
	}
	else
	{
		result = L"image file not found.";
	}

	return result;
}

static wchar_t const *bmp_import_from_memory(bitmap_data **out_bitmap, color_table **out_color_table, void const *data, long data_size)
{
	byte const *signature = (byte const *)data;
	bmp_file_header const *file_header = (bmp_file_header const *)(signature + 2);
	bmp_info_header const *info = (bmp_info_header const *)(file_header + 1);
	bmp_color const *colors = (bmp_color const *)(info + 1);
	wchar_t const *result = NULL;

	*out_bitmap = NULL;
	*out_color_table = NULL;

	if (csmemcmp(signature, "BM", 2) == 0 && info->header_size == sizeof(bmp_info_header) && data_size >= sizeof(bmp_file_header) + sizeof(bmp_info_header))
	{
		if (info->width >= 0 && info->width <= MAXIMUM_BMP_DIMENSION && info->height >= 0 && info->height <= MAXIMUM_BMP_DIMENSION)
		{
			short color_count = (short)(info->bits_per_pixel != 8 ? 0 : (info->color_count ? info->color_count : MAXIMUM_BMP_COLORS));

			if (color_count >= 0 && color_count <= MAXIMUM_BMP_COLORS && data_size >= sizeof(bmp_file_header) + sizeof(bmp_info_header) + color_count * sizeof(bmp_color))
			{
				long bytes_per_row = bmp_get_bytes_per_row(info);

				if (bytes_per_row != NONE)
				{
					long pixels_size = bytes_per_row * info->height;

					if (file_header->pixels_offset >= 0 && data_size >= file_header->pixels_offset + pixels_size)
					{
						bitmap_data *bitmap = bmp_create_bitmap(info, (byte const *)data + file_header->pixels_offset, bytes_per_row);
						color_table *table = bmp_create_color_table(info, colors, color_count);

						if (bitmap && table)
						{
							match_assert(THIS_FILE, 246, bitmap->width<=MAXIMUM_INPUT_IMAGE_WIDTH);

							/* the rows of the file go from the bottom to the top. An original bug: the rows in between are never freed. */
							for (long i = 0, j = bitmap->height - 1; i < j; i++, j--)
							{
								pixel32 *temp = new pixel32[MAXIMUM_INPUT_IMAGE_WIDTH];
								void *top_row = bitmap_2d_address(bitmap, 0, (short)i, 0);
								void *bottom_row = bitmap_2d_address(bitmap, 0, (short)j, 0);

								csmemcpy(temp, top_row, bitmap->width * sizeof(pixel32));
								csmemcpy(top_row, bottom_row, bitmap->width * sizeof(pixel32));
								csmemcpy(bottom_row, temp, bitmap->width * sizeof(pixel32));
							}

							*out_bitmap = bitmap;
							*out_color_table = table;
						}
						else
						{
							result = L"out of memory";
						}
					}
					else
					{
						result = L"corrupt image data";
					}
				}
				else
				{
					result = L"unsupported format";
				}
			}
			else
			{
				result = L"corrupt color table";
			}
		}
		else
		{
			result = L"width or height out of range";
		}
	}
	else
	{
		result = L"not a .BMP file";
	}

	return result;
}

/* only 24 and 32 bits without compression are supported */
static long bmp_get_bytes_per_row(bmp_info_header const *info)
{
	long bytes_per_row = NONE;

	if (info->compression == 0)
	{
		short bytes_per_pixel = NONE;

		switch (info->bits_per_pixel)
		{
		case 24:
			bytes_per_pixel = 3;
			break;
		case 32:
			bytes_per_pixel = 4;
			break;
		}

		if (bytes_per_pixel != NONE)
		{
			bytes_per_row = bytes_per_pixel * info->width;

			if (bytes_per_row & 3)
			{
				bytes_per_row = (bytes_per_row | 3) + 1;
			}
		}
	}

	return bytes_per_row;
}

static bitmap_data *bmp_create_bitmap(bmp_info_header const *info, byte const *pixels, long bmp_bytes_per_row)
{
	bitmap_data *bitmap;
	short bytes_per_row;
	short encoding;

	switch (info->bits_per_pixel)
	{
	case 8:
		encoding = 1;
		break;
	case 24:
		encoding = 4;
		break;
	case 32:
		encoding = 4;
		break;
	default:
		match_halt(THIS_FILE, 346);
		break;
	}

	bytes_per_row = (short)(encoding * info->width);
	bitmap = bitmap_2d_new((short)info->width, (short)info->height, 0, _bitmap_format_a8r8g8b8, 0);

	if (bitmap)
	{
		for (short y = 0; y < info->height; y++)
		{
			byte *destination = (byte *)bitmap->base_address + y * bytes_per_row;
			byte const *source = pixels + y * bmp_bytes_per_row;

			switch (info->bits_per_pixel)
			{
			case 24:
				{
					for (short x = 0; x < info->width; x++)
					{
						((pixel32 *)destination)[x] = PIXEL32_FROM_ARGB(0xff, source[x * 3 + 2], source[x * 3 + 1], source[x * 3]);
					}
				}
				break;
			default:
				match_assert(THIS_FILE, 385, bytes_per_row==bmp_bytes_per_row);
				csmemcpy(destination, source, bytes_per_row);
				break;
			}
		}
	}

	return bitmap;
}

static color_table *bmp_create_color_table(bmp_info_header const *info, bmp_color const *colors, short color_count)
{
	bmp_color_table_index = tag_new(COLOR_TABLE_GROUP_TAG, "bmp_color_table");

	color_table *table = (color_table *)tag_get(COLOR_TABLE_GROUP_TAG, bmp_color_table_index);

	if (table)
	{
		short color_index;
		color_table_color *color = NULL;

		for (color_index = 0; color_index < color_count; color_index++)
		{
			color = TAG_BLOCK_GET_ELEMENT(&table->colors, color_index, color_table_color);
			color->color.red = (real)((colors[color_index].red << 8) | colors[color_index].red);
			color->color.green = (real)((colors[color_index].green << 8) | colors[color_index].green);
			color->color.blue = (real)((colors[color_index].blue << 8) | colors[color_index].blue);
			color->color.alpha = 65535.0f;
		}
	}

	return table;
}
