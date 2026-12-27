#ifndef __BITMAPS_QUANTITIZE_H__
#define __BITMAPS_QUANTITIZE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	NUMBER_OF_PIXEL32_CHANNELS = 4
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

void bitmap_quantitize(bitmap_data *bitmap, short const *bits_per_channel);

/* ---------- globals */

/* alpha, red, green, blue */
extern short bits_per_channel_r5g6b5[NUMBER_OF_PIXEL32_CHANNELS];
extern short bits_per_channel_a1r5g5b5[NUMBER_OF_PIXEL32_CHANNELS];
extern short bits_per_channel_a4r4g4b4[NUMBER_OF_PIXEL32_CHANNELS];

#endif // __BITMAPS_QUANTITIZE_H__
