#ifndef __ANGLE_CONVERSIONS_H__
#define __ANGLE_CONVERSIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- macros */

static real const k_radians_to_degrees = 57.29578f;

// macros in 2007: the unoptimized program calls no function for them
#define radians_to_degrees(angle) ((angle) * k_radians_to_degrees)
#define degrees_to_radians(angle) ((angle) * k_degrees_to_radians)

#endif // __ANGLE_CONVERSIONS_H__
