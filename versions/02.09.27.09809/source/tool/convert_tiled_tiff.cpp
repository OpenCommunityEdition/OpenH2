/* ---------- headers */

#include "cseries/cseries.h"
#include "libtiff/tiffio.h"

#include <new>

/* ---------- prototypes */

void convert_tiled_tiff(char **arguments);

/* ---------- code */

/* Writes the pixels of a TIFF file that consists of tiles into a new one with a single strip. */
void convert_tiled_tiff(char **arguments)
{
	char const *input_path = arguments[0];
	char const *output_path = arguments[1];
	TIFF *input = TIFFOpen(input_path, "r");

	if (input)
	{
		unsigned long width;
		unsigned long height;

		if (TIFFGetField(input, TIFFTAG_IMAGEWIDTH, &width) && TIFFGetField(input, TIFFTAG_IMAGELENGTH, &height))
		{
			unsigned long *pixels = new unsigned long[width * height];

			if (pixels)
			{
				if (TIFFSetField(input, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT) && TIFFReadRGBAImage(input, width, height, pixels, 0))
				{
					TIFF *output = TIFFOpen(output_path, "w");

					if (output)
					{
						TIFFSetField(output, TIFFTAG_IMAGEWIDTH, width);
						TIFFSetField(output, TIFFTAG_IMAGELENGTH, height);
						TIFFSetField(output, TIFFTAG_COMPRESSION, COMPRESSION_LZW);
						TIFFSetField(output, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB);
						TIFFSetField(output, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
						TIFFSetField(output, TIFFTAG_SAMPLESPERPIXEL, 4);
						TIFFSetField(output, TIFFTAG_BITSPERSAMPLE, 8);
						TIFFSetField(output, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);
						TIFFWriteEncodedStrip(output, TIFFComputeStrip(output, 0, 0), (byte *)pixels, width * height * sizeof(unsigned long));
						TIFFClose(output);
					}
				}

				delete [] pixels;
			}
		}

		TIFFClose(input);
	}
}
