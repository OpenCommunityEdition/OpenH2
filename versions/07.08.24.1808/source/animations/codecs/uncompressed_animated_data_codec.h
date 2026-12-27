#ifndef __UNCOMPRESSED_ANIMATED_DATA_CODEC_H__
#define __UNCOMPRESSED_ANIMATED_DATA_CODEC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- classes */

/* Every node that moves has an orientation for every frame. */
class c_uncompressed_animated_data_codec
{
public:
	static void decompress_rotation();
	static void fast_decompress_rotation();
	static void decompress_translation();
	static void fast_decompress_translation();
	static void decompress_scale();
	static void fast_decompress_scale();
};

#endif // __UNCOMPRESSED_ANIMATED_DATA_CODEC_H__
