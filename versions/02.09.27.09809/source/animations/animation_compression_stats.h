#ifndef __ANIMATION_COMPRESSION_STATS_H__
#define __ANIMATION_COMPRESSION_STATS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_model_animation;
class c_model_animation_graph;

/* ---------- prototypes */

/* all four are empty in the Windows programs of September 27 2004 */
void animation_compression_log_begin(char const *name);
void animation_compression_log_end();
void animation_compression_log_printf(char const *format, ...);
void animation_compression_log_animation(c_model_animation_graph const *graph, c_model_animation const *animation);

#ifndef _XBOX
void animation_compression_write_statistics(long local_file, long graph_index);
#endif

#endif // __ANIMATION_COMPRESSION_STATS_H__
