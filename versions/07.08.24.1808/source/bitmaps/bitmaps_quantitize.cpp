/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_quantitize.h"
#include "cseries/debug_memory.h"

/* ---------- constants */

#define THIS_FILE "..\\bitmaps\\bitmaps_quantitize.cpp"

enum
{
	CHANNEL_BITS = 8
};

/* ---------- prototypes */

static void row_copy(short *destination, byte const *source, short width);
static void row_dither(short const *bits_per_channel, short const *thresholds, short width, short *current_row, short *next_row, byte *pixels);

/* ---------- globals */

short bits_per_channel_r5g6b5[NUMBER_OF_PIXEL32_CHANNELS] = { 0, 5, 6, 5 };
short bits_per_channel_a1r5g5b5[NUMBER_OF_PIXEL32_CHANNELS] = { 8, 5, 5, 5 };
short bits_per_channel_a4r4g4b4[NUMBER_OF_PIXEL32_CHANNELS] = { 4, 4, 4, 4 };

/* ---------- public code */

/* Reduces the number of bits of every channel, and spreads the error over the pixels around (Floyd-Steinberg). */
void bitmap_quantitize(bitmap_data *bitmap, short const *bits_per_channel)
{
	/* in the order of the bytes in memory */
	static short reversed_bits_per_channel[NUMBER_OF_PIXEL32_CHANNELS];

	match_assert(THIS_FILE, 46, bitmap_verify(bitmap, TRUE));

	if (bits_per_channel && bitmap->type == _bitmap_type_2d)
	{
		short *current_row = (short *)match_malloc(THIS_FILE, 50, bitmap->width * (NUMBER_OF_PIXEL32_CHANNELS * sizeof(short)));
		short *next_row = (short *)match_malloc(THIS_FILE, 51, bitmap->width * (NUMBER_OF_PIXEL32_CHANNELS * sizeof(short)));
		short dither_threshold[NUMBER_OF_PIXEL32_CHANNELS];

		for (short channel_index = 0; channel_index < NUMBER_OF_PIXEL32_CHANNELS; channel_index++)
		{
			match_assert(THIS_FILE, 61, bits_per_channel[channel_index]>=0 && bits_per_channel[channel_index]<=CHANNEL_BITS);
		}

		for (short channel_index = 0; channel_index < NUMBER_OF_PIXEL32_CHANNELS; channel_index++)
		{
			reversed_bits_per_channel[NUMBER_OF_PIXEL32_CHANNELS - channel_index - 1] = bits_per_channel[channel_index];
		}

		bits_per_channel = reversed_bits_per_channel;

		real const threshold_scale = 0.25f;

		for (short channel_index = 0; channel_index < NUMBER_OF_PIXEL32_CHANNELS; channel_index++)
		{
			dither_threshold[channel_index] = (short)((real)FLAG(CHANNEL_BITS - bits_per_channel[channel_index]) * threshold_scale);
		}

		if (current_row && next_row)
		{
			short row;

			row_copy(current_row, (byte const *)bitmap->base_address, bitmap->width);

			for (row = 0; row < bitmap->height - 1; row++)
			{
				short *temporary_row;

				row_copy(next_row, (byte const *)bitmap_2d_address(bitmap, 0, row + 1, 0), bitmap->width);
				row_dither(bits_per_channel, dither_threshold, bitmap->width, current_row, next_row, (byte *)bitmap_2d_address(bitmap, 0, row, 0));

				temporary_row = current_row;
				current_row = next_row;
				next_row = temporary_row;
			}

			row_dither(bits_per_channel, dither_threshold, bitmap->width, current_row, NULL, (byte *)bitmap_2d_address(bitmap, 0, bitmap->height - 1, 0));

			match_free(THIS_FILE, 113, current_row);
			match_free(THIS_FILE, 114, next_row);
		}
	}

	return;
}

/* ---------- private code */

static void row_copy(short *destination, byte const *source, short width)
{
	long count;

	for (count = width * NUMBER_OF_PIXEL32_CHANNELS; count > 0; count--)
	{
		*destination++ = *source++;
	}

	return;
}

static void row_dither(short const *bits_per_channel, short const *thresholds, short width, short *current_row, short *next_row, byte *pixels)
{
	short x;
	byte quantitized_pixel[NUMBER_OF_PIXEL32_CHANNELS];
	byte pixel[NUMBER_OF_PIXEL32_CHANNELS];
	short channel_index;
	short error;

	for (x = 0; x < width; x++)
	{
		for (channel_index = 0; channel_index < NUMBER_OF_PIXEL32_CHANNELS; channel_index++)
		{
			pixel[channel_index] = (byte)PIN(current_row[channel_index], 0, UNSIGNED_CHAR_MAX);
		}

		for (channel_index = 0; channel_index < NUMBER_OF_PIXEL32_CHANNELS; channel_index++)
		{
			pixels[channel_index] = quantitized_pixel[channel_index] = bits_per_channel[channel_index] ?
				UNSIGNED_CHAR_MAX * (pixel[channel_index] >> (CHANNEL_BITS - bits_per_channel[channel_index])) / MASK(bits_per_channel[channel_index]) :
				0;
		}

		for (channel_index = 0; channel_index < NUMBER_OF_PIXEL32_CHANNELS; channel_index++)
		{
			error = pixel[channel_index] - quantitized_pixel[channel_index];

			if (x < width - 1 && current_row[channel_index + NUMBER_OF_PIXEL32_CHANNELS] > thresholds[channel_index])
			{
				current_row[channel_index + NUMBER_OF_PIXEL32_CHANNELS] += 7 * error / 16;
			}

			if (next_row)
			{
				if (x != 0 && next_row[channel_index - NUMBER_OF_PIXEL32_CHANNELS] > thresholds[channel_index])
				{
					next_row[channel_index - NUMBER_OF_PIXEL32_CHANNELS] += 3 * error / 16;
				}

				if (next_row[channel_index] > thresholds[channel_index])
				{
					next_row[channel_index] += 5 * error / 16;
				}

				if (x < width - 1 && next_row[channel_index + NUMBER_OF_PIXEL32_CHANNELS] > thresholds[channel_index])
				{
					next_row[channel_index + NUMBER_OF_PIXEL32_CHANNELS] += error / 16;
				}
			}
		}

		current_row += NUMBER_OF_PIXEL32_CHANNELS;
		pixels += NUMBER_OF_PIXEL32_CHANNELS;

		if (next_row)
		{
			next_row += NUMBER_OF_PIXEL32_CHANNELS;
		}
	}

	return;
}
