#ifndef __ANIMATION_JOINTS_H__
#define __ANIMATION_JOINTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct s_file_reference;

/* ---------- prototypes/ANIMATION_JOINTS.CPP */

bool get_animation_joints(long animation_graph_index, s_file_reference *data_reference);

#endif // __ANIMATION_JOINTS_H__
