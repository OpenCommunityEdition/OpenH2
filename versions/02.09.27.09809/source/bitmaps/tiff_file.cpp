/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "libtiff/tiffio.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\bitmaps\\tiff_file.cpp"

enum
{
	k_maximum_tiff_width = 30000,
	k_maximum_tiff_height = 30000
};

/* ---------- prototypes */

static void tiff_swizzle_bitmap_color(bitmap_data *bitmap);
static void tiff_error_handler(char *module, char *fmt, char *ap);
static void tiff_warning_handler(char *module, char *fmt, char *ap);

/* ---------- globals */

static char tiff_errorbuf[512];

/* ---------- public code */

bool tiff_get_bounds(s_file_reference const *file, unsigned long *width, unsigned long *height)
{
	char path[k_maximum_filename_length];
	bool success = false;
	TIFF *tiff = TIFFOpen(file_reference_get_path(file, path), "r");

	if (tiff)
	{
		TIFFGetField(tiff, TIFFTAG_IMAGEWIDTH, width);
		TIFFGetField(tiff, TIFFTAG_IMAGELENGTH, height);
		TIFFClose(tiff);

		success = true;
	}

	return success;
}

char const *tiff_export(s_file_reference const *file, bitmap_data *in_bitmap)
{
	char const *error_message = NULL;
	bitmap_data *bitmap = in_bitmap;
	short row_encoding;
	short photometric;
	short samples_per_pixel;
	short bits_per_sample;

#ifdef TAG_BUILD
	if (TEST_BIT(in_bitmap->flags, _bitmap_swizzled_bit))
	{
		bitmap = bitmap_convert_to_a8r8g8b8(in_bitmap, 0);
	}
#endif

	switch (bitmap->format)
	{
	case _bitmap_format_a8:
	case _bitmap_format_y8:
	case _bitmap_format_ay8:
		row_encoding = _bitmap_format_a8;
		photometric = PHOTOMETRIC_MINISBLACK;
		samples_per_pixel = 1;
		bits_per_sample = 8;
		break;

	case _bitmap_format_r5g6b5:
	case _bitmap_format_a1r5g5b5:
	case _bitmap_format_a4r4g4b4:
	case _bitmap_format_x8r8g8b8:
	case _bitmap_format_a8r8g8b8:
		row_encoding = _bitmap_format_a8r8g8b8;
		photometric = PHOTOMETRIC_RGB;
		samples_per_pixel = 4;
		bits_per_sample = 8;
		break;

	default:
		row_encoding = NONE;
		photometric = NONE;
		samples_per_pixel = NONE;
		bits_per_sample = NONE;
		error_message = "invalid bitmap encoding for tiff export.";
		break;
	}

	if (!error_message)
	{
		char path[k_maximum_filename_length];
		TIFF *tiff = TIFFOpen(file_reference_get_path(file, path), "w");

		if (tiff)
		{
			short bytes_per_row = bitmap->width * bitmap_format_get_bits_per_pixel(row_encoding) / CHAR_BITS;
			byte *row_buffer = (byte *)match_malloc(THIS_FILE, 126, bytes_per_row);

			if (row_buffer)
			{
				TIFFSetField(tiff, TIFFTAG_IMAGEWIDTH, bitmap->width);
				TIFFSetField(tiff, TIFFTAG_IMAGELENGTH, bitmap->height);
				TIFFSetField(tiff, TIFFTAG_COMPRESSION, COMPRESSION_LZW);
				TIFFSetField(tiff, TIFFTAG_PHOTOMETRIC, photometric);
				TIFFSetField(tiff, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
				TIFFSetField(tiff, TIFFTAG_SAMPLESPERPIXEL, samples_per_pixel);
				TIFFSetField(tiff, TIFFTAG_BITSPERSAMPLE, bits_per_sample);
				TIFFSetField(tiff, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);

				for (short y = 0; y < bitmap->height; y++)
				{
					void *source = bitmap_2d_address(bitmap, 0, y, 0);

					switch (bitmap->format)
					{
					case _bitmap_format_a1r5g5b5:
						{
							for (short x = 0; x < bitmap->width; x++)
							{
								word pixel = ((word *)source)[x];

								row_buffer[4 * x + 3] = 0xff;
								row_buffer[4 * x + 2] = PIXEL16_1555_BLUE(pixel);
								row_buffer[4 * x + 1] = PIXEL16_1555_GREEN(pixel);
								row_buffer[4 * x + 0] = PIXEL16_1555_RED(pixel);
							}
						}
						break;

					case _bitmap_format_r5g6b5:
						{
							for (short x = 0; x < bitmap->width; x++)
							{
								word pixel = ((word *)source)[x];

								row_buffer[4 * x + 3] = 0xff;
								row_buffer[4 * x + 2] = PIXEL16_565_BLUE(pixel);
								row_buffer[4 * x + 1] = PIXEL16_565_GREEN(pixel);
								row_buffer[4 * x + 0] = PIXEL16_565_RED(pixel);
							}
						}
						break;

					case _bitmap_format_a4r4g4b4:
						{
							for (short x = 0; x < bitmap->width; x++)
							{
								word pixel = ((word *)source)[x];

								row_buffer[4 * x + 3] = PIXEL16_4444_ALPHA(pixel);
								row_buffer[4 * x + 2] = PIXEL16_4444_BLUE(pixel);
								row_buffer[4 * x + 1] = PIXEL16_4444_GREEN(pixel);
								row_buffer[4 * x + 0] = PIXEL16_4444_RED(pixel);
							}
						}
						break;

					case _bitmap_format_x8r8g8b8:
						{
							for (short x = 0; x < bitmap->width; x++)
							{
								pixel32 pixel = ((pixel32 *)source)[x];

								row_buffer[4 * x + 3] = 0xff;
								row_buffer[4 * x + 2] = (byte)PIXEL32_BLUE(pixel);
								row_buffer[4 * x + 1] = (byte)PIXEL32_GREEN(pixel);
								row_buffer[4 * x + 0] = (byte)PIXEL32_RED(pixel);
							}
						}
						break;

					case _bitmap_format_a8r8g8b8:
						{
							for (short x = 0; x < bitmap->width; x++)
							{
								pixel32 pixel = ((pixel32 *)source)[x];

								row_buffer[4 * x + 3] = (byte)PIXEL32_ALPHA(pixel);
								row_buffer[4 * x + 2] = (byte)PIXEL32_BLUE(pixel);
								row_buffer[4 * x + 1] = (byte)PIXEL32_GREEN(pixel);
								row_buffer[4 * x + 0] = (byte)PIXEL32_RED(pixel);
							}
						}
						break;

					default:
						csmemcpy(row_buffer, source, bytes_per_row);
						break;
					}

					if (TIFFWriteScanline(tiff, row_buffer, y, 0) >= 0)
					{
					}
					else
					{
						error_message = "failed to write scanline";
						break;
					}
				}

				match_free(THIS_FILE, 250, row_buffer);
			}
			else
			{
				error_message = "out of memory";
			}

			TIFFClose(tiff);
		}
		else
		{
			error_message = "failed to open tiff";
		}
	}

	if (bitmap != in_bitmap)
	{
		bitmap_delete(bitmap);
	}

	return error_message;
}

char const *tiff_import(s_file_reference const *file, bitmap_data **bitmap_reference, rectangle2d const *bounds, short desired_encoding)
{
	char const *error_message = NULL;

	if (file_exists(file))
	{
		char path[k_maximum_filename_length];
		TIFF *tiff = TIFFOpen(file_reference_get_path(file, path), "r");

		if (tiff)
		{
			word samples_per_pixel;
			word planar_configuration;
			long bytes_per_row = TIFFScanlineSize(tiff);
			rectangle2d adjusted_bounds;
			word photometric;
			unsigned long width;
			unsigned long height;
			word bits_per_sample;
			word orientation;

			TIFFGetFieldDefaulted(tiff, TIFFTAG_BITSPERSAMPLE, &bits_per_sample);
			TIFFGetFieldDefaulted(tiff, TIFFTAG_ORIENTATION, &orientation);
			TIFFGetFieldDefaulted(tiff, TIFFTAG_SAMPLESPERPIXEL, &samples_per_pixel);
			TIFFGetField(tiff, TIFFTAG_PLANARCONFIG, &planar_configuration);
			TIFFGetField(tiff, TIFFTAG_PHOTOMETRIC, &photometric);
			TIFFGetField(tiff, TIFFTAG_IMAGEWIDTH, &width);
			TIFFGetField(tiff, TIFFTAG_IMAGELENGTH, &height);

			if (bounds)
			{
				adjusted_bounds = *bounds;
			}
			else
			{
				adjusted_bounds.x0 = adjusted_bounds.y0 = 0;
				adjusted_bounds.x1 = (short)width;
				adjusted_bounds.y1 = (short)height;
			}

			if (orientation == ORIENTATION_TOPLEFT)
			{
				short encoding = NONE;

				if (bits_per_sample == 8 && samples_per_pixel == 4) encoding = _bitmap_format_a8r8g8b8;
				if (bits_per_sample == 8 && samples_per_pixel == 3) encoding = _bitmap_format_a8r8g8b8;
				if (bits_per_sample == 8 && samples_per_pixel == 2) encoding = _bitmap_format_a8r8g8b8;
				if (bits_per_sample == 8 && samples_per_pixel == 1) encoding = _bitmap_format_a8r8g8b8;

				if (encoding != NONE)
				{
					if (desired_encoding == NONE || encoding == desired_encoding)
					{
						if (planar_configuration == PLANARCONFIG_CONTIG)
						{
							short output_width = rectangle2d_width(&adjusted_bounds);
							short output_height = rectangle2d_height(&adjusted_bounds);

							if (output_width >= 0 && output_width <= k_maximum_tiff_width &&
								output_height >= 0 && output_height <= k_maximum_tiff_height)
							{
								bitmap_data *bitmap = bitmap_2d_new(output_width, output_height, 0, encoding, 0);

								if (TIFFIsTiled(tiff))
								{
									if (TIFFSetField(tiff, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT) &&
										TIFFReadRGBAImage(tiff, output_width, output_height, (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0), 0))
									{
										tiff_swizzle_bitmap_color(bitmap);
										*bitmap_reference = bitmap;
									}
									else
									{
										error_message = "could not read in tiled TIFF";
									}
								}
								else
								{
									byte *line_buffer = (byte *)match_malloc(THIS_FILE, 360, bytes_per_row);

									if (bitmap && line_buffer)
									{
										*bitmap_reference = bitmap;

										for (short y = adjusted_bounds.y0; y < adjusted_bounds.y1; y++)
										{
											if (TIFFReadScanline(tiff, line_buffer, PIN(y, 0, height - 1), 0) >= 0)
											{
												switch (samples_per_pixel)
												{
												case 1:
													{
														short x;
														pixel32 *write = (pixel32 *)bitmap_2d_address(bitmap, 0, y - adjusted_bounds.y0, 0);

														for (x = adjusted_bounds.x0; x < adjusted_bounds.x1; x++)
														{
															short bitmap_x = (short)PIN(x, 0, width - 1);

															write[x - adjusted_bounds.x0] = PIXEL32_FROM_ARGB(0xff,
																line_buffer[bitmap_x],
																line_buffer[bitmap_x],
																line_buffer[bitmap_x]);
														}
													}
													break;

												case 2:
													{
														short x;
														pixel32 *write = (pixel32 *)bitmap_2d_address(bitmap, 0, y - adjusted_bounds.y0, 0);

														for (x = adjusted_bounds.x0; x < adjusted_bounds.x1; x++)
														{
															short bitmap_x = (short)PIN(x, 0, width - 1);

															write[x - adjusted_bounds.x0] = PIXEL32_FROM_ARGB(line_buffer[2 * bitmap_x + 1],
																line_buffer[2 * bitmap_x + 0],
																line_buffer[2 * bitmap_x + 0],
																line_buffer[2 * bitmap_x + 0]);
														}
													}
													break;

												case 3:
													{
														short x;
														pixel32 *write = (pixel32 *)bitmap_2d_address(bitmap, 0, y - adjusted_bounds.y0, 0);

														for (x = adjusted_bounds.x0; x < adjusted_bounds.x1; x++)
														{
															short bitmap_x = (short)PIN(x, 0, width - 1);

															write[x - adjusted_bounds.x0] = PIXEL32_FROM_ARGB(0xff,
																line_buffer[3 * bitmap_x + 0],
																line_buffer[3 * bitmap_x + 1],
																line_buffer[3 * bitmap_x + 2]);
														}
													}
													break;

												case 4:
													{
														short x;
														pixel32 *write = (pixel32 *)bitmap_2d_address(bitmap, 0, y - adjusted_bounds.y0, 0);

														for (x = adjusted_bounds.x0; x < adjusted_bounds.x1; x++)
														{
															short bitmap_x = (short)PIN(x, 0, width - 1);

															write[x - adjusted_bounds.x0] = PIXEL32_FROM_ARGB(line_buffer[4 * bitmap_x + 3],
																line_buffer[4 * bitmap_x + 0],
																line_buffer[4 * bitmap_x + 1],
																line_buffer[4 * bitmap_x + 2]);
														}
													}
													break;

												default:
													match_halt(THIS_FILE, 447);
												}
											}
											else
											{
												error_message = "failed to read TIFF scan line";
												break;
											}
										}
									}
									else
									{
										error_message = "out of memory";
									}

									if (error_message && bitmap)
									{
										bitmap_delete(bitmap);
									}

									if (line_buffer)
									{
										match_free(THIS_FILE, 463, line_buffer);
									}
								}
							}
							else
							{
								error_message = "TIFF too large";
							}
						}
						else
						{
							error_message = "unsupported TIFF photometric, planar configuration";
						}
					}
					else
					{
						error_message = "unsupported format";
					}
				}
				else
				{
					csnzprintf(tiff_errorbuf, sizeof(tiff_errorbuf), "unsupported bits per sample (%d) or sample count (%d)",
						bits_per_sample, samples_per_pixel);
					error_message = tiff_errorbuf;
				}
			}
			else
			{
				error_message = "unsupported TIFF orientation (must be top left)";
			}

			TIFFClose(tiff);
		}
		else
		{
			error_message = "not a TIFF file";
		}
	}
	else
	{
		error_message = "file does not exist";
	}

	return error_message;
}

char const *tiff_export_raw(s_file_reference const *file, bitmap_data *bitmap)
{
	char path[k_maximum_filename_length];
	TIFF *tiff;

	match_assert(THIS_FILE, 511, bitmap->format==_bitmap_format_a8r8g8b8 || bitmap->format==_bitmap_format_x8r8g8b8);

	TIFFSetErrorHandler(tiff_error_handler);
	TIFFSetWarningHandler(tiff_warning_handler);

	tiff = TIFFOpen(file_reference_get_path(file, path), "w");
	if (tiff)
	{
		TIFFSetField(tiff, TIFFTAG_IMAGEWIDTH, bitmap->width);
		TIFFSetField(tiff, TIFFTAG_IMAGELENGTH, bitmap->height);
		TIFFSetField(tiff, TIFFTAG_COMPRESSION, COMPRESSION_LZW);
		TIFFSetField(tiff, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB);
		TIFFSetField(tiff, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
		TIFFSetField(tiff, TIFFTAG_SAMPLESPERPIXEL, 4);
		TIFFSetField(tiff, TIFFTAG_BITSPERSAMPLE, 8);
		TIFFSetField(tiff, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);

		tiff_swizzle_bitmap_color(bitmap);

		TIFFWriteEncodedStrip(tiff, TIFFComputeStrip(tiff, 0, 0), (byte *)bitmap_2d_address(bitmap, 0, 0, 0), bitmap_get_pixel_data_size(bitmap));

		TIFFClose(tiff);
	}

	return NULL;
}

char const *tiff_export_begin_tiled(s_file_reference const *file, long image_width, long image_height, long tile_width, long tile_height, void **handle)
{
	char const *error_message = NULL;
	short row_encoding = _bitmap_format_a8r8g8b8;
	short photometric = PHOTOMETRIC_RGB;
	short samples_per_pixel = 4;
	short bits_per_sample = 8;

	TIFFSetErrorHandler(tiff_error_handler);
	TIFFSetWarningHandler(tiff_warning_handler);

	if (!error_message)
	{
		char path[k_maximum_filename_length];
		TIFF *tiff = TIFFOpen(file_reference_get_path(file, path), "w");

		if (tiff)
		{
			TIFFSetField(tiff, TIFFTAG_IMAGEWIDTH, image_width);
			TIFFSetField(tiff, TIFFTAG_IMAGELENGTH, image_height);
			TIFFSetField(tiff, TIFFTAG_COMPRESSION, COMPRESSION_LZW);
			TIFFSetField(tiff, TIFFTAG_PHOTOMETRIC, photometric);
			TIFFSetField(tiff, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
			TIFFSetField(tiff, TIFFTAG_SAMPLESPERPIXEL, samples_per_pixel);
			TIFFSetField(tiff, TIFFTAG_BITSPERSAMPLE, bits_per_sample);
			TIFFSetField(tiff, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);
			TIFFSetField(tiff, TIFFTAG_TILEWIDTH, tile_width);
			TIFFSetField(tiff, TIFFTAG_TILELENGTH, tile_height);

			*handle = tiff;
		}
		else
		{
			error_message = "failed to open tiff";
		}
	}

	return error_message;
}

char const *tiff_export_add_tile(void *handle, bitmap_data *bitmap, long x, long y)
{
	long retval = 0;

	match_assert(THIS_FILE, 597, bitmap->format==_bitmap_format_x8r8g8b8 || bitmap->format==_bitmap_format_a8r8g8b8);

	tiff_swizzle_bitmap_color(bitmap);

	retval = TIFFWriteEncodedTile((TIFF *)handle, TIFFComputeTile((TIFF *)handle, x, y, 0, 0), (byte *)bitmap_2d_address(bitmap, 0, 0, 0), NONE);
	match_assert(THIS_FILE, 602, retval!=-1);

	return NULL;
}

char const *tiff_export_end_tiled(void *handle)
{
	TIFFClose((TIFF *)handle);

	return NULL;
}

/* ---------- private code */

/* Swaps red and blue: libtiff keeps red in the lowest byte. */
static void tiff_swizzle_bitmap_color(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 616, bitmap->format==_bitmap_format_x8r8g8b8 || bitmap->format==_bitmap_format_a8r8g8b8);

	pixel32 *buffer = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0);

	for (long pixel_index = 0, pixel_count = bitmap_get_pixel_count(bitmap); pixel_index < pixel_count; pixel_index++)
	{
		pixel32 *pixel = &buffer[pixel_index];
		byte alpha = (byte)(bitmap->format == _bitmap_format_x8r8g8b8 ? 0xff : PIXEL32_ALPHA(*pixel));

		*pixel = PIXEL32_FROM_ARGB(alpha, PIXEL32_BLUE(*pixel), PIXEL32_GREEN(*pixel), PIXEL32_RED(*pixel));
	}
}

static void tiff_error_handler(char *module, char *fmt, char *ap)
{
	if (module)
	{
		error(_error_silent, "TIFF error: %s", module);
		error_va(_error_category_generic, _error_silent, fmt, ap);
	}

	match_vwarn(THIS_FILE, 649, false, "TIFF error!");
}

static void tiff_warning_handler(char *module, char *fmt, char *ap)
{
	if (module)
	{
		error(_error_silent, "TIFF error: %s", module);
		error_va(_error_category_generic, _error_silent, fmt, ap);
	}
}
