#ifndef __UNIT_VECTOR_QUANTIZATION_H__
#define __UNIT_VECTOR_QUANTIZATION_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_unit_triangle_axis_bit_count = 6,
	k_unit_triangle_axis_maximum = (1 << k_unit_triangle_axis_bit_count) - 1,
	k_unit_triangle_quantization_bit_count = 2 * k_unit_triangle_axis_bit_count,
	k_icosahedron_face_count_bit_count = 5,
	k_unit_vector_quantization_bit_count = k_unit_triangle_quantization_bit_count + k_icosahedron_face_count_bit_count
};

/* ---------- prototypes */

long quantize_unit_vector3d(real_vector3d const *unit_vector);
void dequantize_unit_vector3d(long unit_vector_quantization, real_vector3d *unit_vector);
bool compare_quantized_unit_vectors3d(real_vector3d const *value1, real_vector3d const *value2);

#endif // __UNIT_VECTOR_QUANTIZATION_H__
