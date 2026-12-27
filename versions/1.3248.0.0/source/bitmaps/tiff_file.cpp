#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\tiff_file.cpp"

enum
{
	k_maximum_tiff_width = 30000,
	k_maximum_tiff_height = 30000
};

/* ---------- prototypes */

void tiff_swizzle_bitmap_color(bitmap_data *bitmap);
void tiff_error_handler(char *module, char *fmt, char *ap);
void tiff_warning_handler(char *module, char *fmt, char *ap);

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

char const *tiff_export_raw(s_file_reference const *file, bitmap_data *bitmap)
{
	char path[k_maximum_filename_length];
	TIFF *tiff;

	match_assert(THIS_FILE, 514, bitmap->format==_bitmap_format_a8r8g8b8 || bitmap->format==_bitmap_format_x8r8g8b8);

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

	match_assert(THIS_FILE, 600, bitmap->format==_bitmap_format_x8r8g8b8 || bitmap->format==_bitmap_format_a8r8g8b8);

	tiff_swizzle_bitmap_color(bitmap);

	retval = TIFFWriteEncodedTile((TIFF *)handle, TIFFComputeTile((TIFF *)handle, x, y, 0, 0), (byte *)bitmap_2d_address(bitmap, 0, 0, 0), NONE);
	match_assert(THIS_FILE, 605, retval!=-1);

	return NULL;
}

/* ---------- private code */

/* Swaps red and blue: libtiff keeps red in the lowest byte. */

void tiff_error_handler(char *module, char *fmt, char *ap)
{
	if (module)
	{
		error(_error_silent, "TIFF error: %s", module);
		error_va(_error_category_generic, _error_silent, fmt, ap);
	}

	match_vwarn(THIS_FILE, 656, false, "TIFF error!");
}

void tiff_warning_handler(char *module, char *fmt, char *ap)
{
	if (module)
	{
		error(_error_silent, "TIFF error: %s", module);
		error_va(_error_category_generic, _error_silent, fmt, ap);
	}
}
