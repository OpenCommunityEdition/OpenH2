#ifndef __PATH_SMOOTHING_H__
#define __PATH_SMOOTHING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct path_state;
struct path_step;

/* ---------- prototypes */

void path_smooth(path_state *state, short raw_step_count, path_step const *raw_steps, short *smoothed_step_count, path_step *smoothed_steps, bool *steps_finish_path);

#endif // __PATH_SMOOTHING_H__
