#pragma once

#include "math/real_math.h"

enum
{
	k_unit_vector_face_bit_count = 3,
	k_unit_vector_axis_bit_count = 8,
	k_unit_vector_quantization_bit_count = k_unit_vector_face_bit_count + 2 * k_unit_vector_axis_bit_count
};

long quantize_unit_vector3d(real_vector3d const *unit_vector);
void dequantize_unit_vector3d(long unit_vector_quantization, real_vector3d *unit_vector);
bool compare_quantized_unit_vectors3d(real_vector3d const *value1, real_vector3d const *value2);
