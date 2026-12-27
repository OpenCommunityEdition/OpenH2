/* ---------- headers */

#include "bitmaps/bitmap_drawing.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "tag_files/files.h"
#include "tool/import_plate.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_plate.cpp"

enum
{
	k_maximum_plate_files = 500,
	k_maximum_plate_dimension = 2048,
	k_plate_border_width = 6
};

/* ---------- prototypes */

static void create_plate(char **arguments, bool raw);
static bool compare_file_names(void const *a, void const *b, void const *compare_data);

/* ---------- code */

static bool compare_file_names(void const *a, void const *b, void const *compare_data)
{
	s_file_reference const *file1 = (s_file_reference const *)a;
	s_file_reference const *file2 = (s_file_reference const *)b;
	char name1[k_maximum_filename_length];
	char name2[k_maximum_filename_length];
	long result = 0;

	file_reference_get_name(file1, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name1);
	file_reference_get_name(file2, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name2);

	return strcmp(name1, name2) > 0;
}

/* puts all the pictures of a directory side by side on one plate, as a single sequence */
static void create_plate(char **arguments, bool raw)
{
	bitmap_data *plate_bitmap = NULL;
	short plate_width;
	short plate_height;
	/* the colors that the extraction of bitmaps knows */
	unsigned long background_color = 0x0000FF;
	unsigned long divider_color = 0xFF00FF;
	unsigned long dummy_space_color = 0x00FFFF;
	s_file_reference *files = (s_file_reference *)match_malloc(THIS_FILE, 70, k_maximum_plate_files * sizeof(s_file_reference));
	short reference_count;
	/* as many bytes as the files take, much more than the pointers need */
	bitmap_data **bitmaps = (bitmap_data **)match_malloc(THIS_FILE, 73, k_maximum_plate_files * sizeof(s_file_reference));
	short bitmap_count;
	char const *directory_name = arguments[0];
	bool success = true;

	if (files && bitmaps)
	{
	}
	else
	{
		wprintf(c_string_resource(3077).c_str());
		success = false;
	}

	if (success)
	{
		s_file_reference source_reference;

		file_reference_create(&source_reference, 0);
		file_reference_add_directory(&source_reference, directory_name);

		if (files)
		{
			reference_count = (short)find_files(0, &source_reference, k_maximum_plate_files, files);

			if (reference_count > 0)
			{
				qsort_elements(files, reference_count, sizeof(s_file_reference), compare_file_names, NULL);
			}
			else
			{
				wprintf(c_string_resource(3078).c_str());
				success = false;
			}
		}
		else
		{
			wprintf(c_string_resource(3079).c_str());
			success = false;
		}
	}

	if (success)
	{
		/* not used; their names are not known */
		short border_width = k_plate_border_width;
		short border_height = k_plate_border_width;
		short spacing = k_plate_border_width;
		short file_index;

		wprintf(c_string_resource(3080).c_str(), reference_count);

		bitmap_count = 0;

		for (file_index = 0; success && file_index < reference_count; file_index++)
		{
			char filename[k_maximum_filename_length];
			bitmap_data *bitmap = NULL;
			char const *error_string = NULL;

			file_reference_get_name(&files[file_index], FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), filename);

			if (raw)
			{
				if (strstr(filename, ".raw") &&
					strchr(filename, '_') &&
					strchr(filename, 'x') &&
					strchr(filename, '.') &&
					strchr(filename, '_') < strchr(filename, 'x') &&
					strchr(filename, 'x') < strchr(filename, '.'))
				{
					long width = 0;
					long height = 0;
					char size_x_str[k_maximum_filename_length];
					char size_y_str[k_maximum_filename_length];

					strncpy_s(size_x_str, sizeof(size_x_str), strchr(filename, '_') + 1, sizeof(size_x_str));
					strncpy_s(size_y_str, sizeof(size_y_str), strchr(size_x_str, 'x') + 1, sizeof(size_y_str));
					*strchr(size_x_str, 'x') = '\0';
					*strchr(size_y_str, '.') = '\0';
					width = atoi(size_x_str);
					height = atoi(size_y_str);

					if (width > 0 && height > 0)
					{
						FILE *f_in = NULL;

						if (fopen_s(&f_in, filename, "rb") == 0)
						{
							long expected_size = width * height * sizeof(unsigned long);
							long size = 0;

							if (fseek(f_in, 0, SEEK_END) == 0)
							{
								size = ftell(f_in);
								rewind(f_in);

								// the messages of the two failures are swapped in the original
								if (size == expected_size)
								{
									bitmap = bitmap_2d_new((short)width, (short)height, 0, _bitmap_format_a8r8g8b8, 0);

									if (bitmap && bitmap->base_address)
									{
										// the original compares with the size of an element, not with their number
										if (fread(bitmap->base_address, width * height, sizeof(unsigned long), f_in) != sizeof(unsigned long))
										{
											wprintf(c_string_resource(5190).c_str(), file_index, filename);
										}
										else
										{
											unsigned long *pixels = (unsigned long *)bitmap->base_address;
											long pixel_index;

											// the file has red first
											for (pixel_index = 0; pixel_index < width * height; pixel_index++)
											{
												unsigned long alpha = pixels[pixel_index] >> 24;
												unsigned long blue = (pixels[pixel_index] >> 16) & 0xFF;
												unsigned long green = (pixels[pixel_index] >> 8) & 0xFF;
												unsigned long red = pixels[pixel_index] & 0xFF;

												pixels[pixel_index] = (alpha << 24) | (red << 16) | (green << 8) | blue;
											}
										}

										bitmaps[bitmap_count] = bitmap;
										bitmap_count++;
									}
									else
									{
										wprintf(c_string_resource(3081).c_str(), file_index, filename);
									}
								}
								else
								{
									wprintf(c_string_resource(5186).c_str(), file_index, filename);
								}
							}
							else
							{
								wprintf(c_string_resource(3082).c_str(), file_index, filename, size, expected_size);
							}

							fclose(f_in);
						}
						else
						{
							wprintf(c_string_resource(3083).c_str(), file_index, filename);
						}
					}
					else
					{
						wprintf(c_string_resource(3084).c_str(), file_index, filename);
					}
				}
			}
			else if (strstr(filename, ".tif"))
			{
				// the import of TIFF files is gone in 2007, so there never is a picture
				error_string = NULL;

				if (!error_string)
				{
					bitmaps[bitmap_count] = bitmap;
					bitmap_count++;
				}
				else
				{
					wprintf(c_string_resource(3085).c_str(), file_index, c_string_converter(filename).get_wide(), error_string);
					bitmap = NULL;
				}
			}

			if (bitmap)
			{
				long x;
				long y;

				wprintf(c_string_resource(3086).c_str(), file_index, filename, bitmap->width, bitmap->height);

				// the colors of the plate must not appear in a picture
				for (y = 0; y < bitmap->height; y++)
				{
					for (x = 0; x < bitmap->width; x++)
					{
						unsigned long *pixel = (unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

						if ((*pixel & 0xFFFFFF) == (background_color & 0xFFFFFF) ||
							(*pixel & 0xFFFFFF) == (divider_color & 0xFFFFFF) ||
							(*pixel & 0xFFFFFF) == (dummy_space_color & 0xFFFFFF))
						{
							if (((*pixel >> 16) & 0xFF) == 0xFF)
							{
								*pixel -= 0x10000;
							}

							if (((*pixel >> 8) & 0xFF) == 0xFF)
							{
								*pixel -= 0x100;
							}

							if ((*pixel & 0xFF) == 0xFF)
							{
								*pixel -= 1;
							}
						}
					}
				}
			}
		}
	}

	if (success)
	{
		short pass;

		// the first pass measures the plate, the second one draws it
		for (pass = 0; pass < 2; pass++)
		{
			short sequence_count = 0;
			short x = 0;
			short width = 0;
			short y = 0;
			short height = 0;
			short bitmap_index;

			switch (pass)
			{
			case 0:
				break;

			case 1:
			{
				short column;
				short row;

				plate_bitmap = bitmap_2d_new(plate_width, plate_height, 0, _bitmap_format_a8r8g8b8, 0);

				if (plate_bitmap)
				{
					for (row = 0; row < plate_bitmap->height; row++)
					{
						unsigned long *pixel = (unsigned long *)bitmap_2d_address(plate_bitmap, 0, row, 0);

						for (column = 0; column < plate_bitmap->width; column++)
						{
							*pixel++ = 0x0000FF; // background_color
						}
					}
				}
				else
				{
					wprintf(c_string_resource(3087).c_str());
					success = false;
				}
				break;
			}
			}

			for (bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
			{
				bitmap_data *bitmap = bitmaps[bitmap_index];

				if (pass == 1)
				{
					point2d p;

					p.x = x + k_plate_border_width;
					p.y = y + k_plate_border_width;

					if (bitmap_index == 0)
					{
						*(unsigned long *)bitmap_2d_address(plate_bitmap, p.x - 2, p.y, 0) = divider_color;
					}

					if (bitmap_index < bitmap_count - 1)
					{
						*(unsigned long *)bitmap_2d_address(plate_bitmap, p.x + bitmap->width + 3, p.y, 0) = divider_color;
					}
					else
					{
						*(unsigned long *)bitmap_2d_address(plate_bitmap, p.x + bitmap->width + 1, p.y, 0) = divider_color;
					}

					if (bitmap_index == 0)
					{
						long column;

						for (column = 0; column < plate_bitmap->width; column++)
						{
							*(unsigned long *)bitmap_2d_address(plate_bitmap, (short)column, 1, 0) = divider_color;
							*(unsigned long *)bitmap_2d_address(plate_bitmap, (short)column, plate_bitmap->height - 2, 0) = divider_color;
						}

						*(unsigned long *)bitmap_2d_address(plate_bitmap, 1, 0, 0) = divider_color;
						*(unsigned long *)bitmap_2d_address(plate_bitmap, 2, 0, 0) = dummy_space_color;
					}

					bitmap_copy(plate_bitmap, &p, NULL, bitmap, NULL, NONE, 0);
				}

				x += bitmap->width + k_plate_border_width;

				if (x > width)
				{
					width = x;
				}

				if (height < bitmap->height)
				{
					height = bitmap->height;
				}
			}

			if (pass == 0)
			{
				sequence_count = sequence_count + 1;
				plate_width = width + 2 * k_plate_border_width;
				plate_height = y + height + 2 * k_plate_border_width;

				if (plate_width <= k_maximum_plate_dimension && plate_height <= k_maximum_plate_dimension)
				{
					wprintf(c_string_resource(3088).c_str(), plate_width, plate_height, sequence_count);
				}
				else
				{
					wprintf(c_string_resource(3089).c_str(), plate_width, plate_height);
					success = false;
				}
			}
		}
	}

	if (success)
	{
		char destination_filename[k_maximum_filename_length];
		s_file_reference destination;
		char const *error;

		csstrnzcpy(destination_filename, directory_name, sizeof(destination_filename));
		csstrnzcat(destination_filename, ".tif", sizeof(destination_filename));
		file_reference_create_from_path(&destination, destination_filename, false);

		// the export of TIFF files is gone in 2007, and with it the value of error
		if (!error)
		{
			wprintf(c_string_resource(3090).c_str(), c_string_converter(destination_filename).get_wide());
		}
		else
		{
			wprintf(c_string_resource(3091).c_str(), c_string_converter(destination_filename).get_wide(), c_string_converter(error).get_wide());
		}
	}

	if (files)
	{
		match_free(THIS_FILE, 483, files);
	}

	if (plate_bitmap)
	{
		bitmap_delete(plate_bitmap);
	}
}

void plate(char **arguments)
{
	create_plate(arguments, false);
}

void plate_raw(char **arguments)
{
	create_plate(arguments, true);
}
