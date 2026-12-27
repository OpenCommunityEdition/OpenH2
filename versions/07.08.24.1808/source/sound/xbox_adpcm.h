#ifndef __XBOX_ADPCM_H__
#define __XBOX_ADPCM_H__
#pragma once

/* ---------- prototypes */

/* samples = NULL: only the size of the samples */
long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count);

#endif // __XBOX_ADPCM_H__
