#include "math/unit_vector_quantization.h"
#include "memory/bitstream.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\unit_vector_quantization.cpp"

long quantize_unit_vector3d(real_vector3d const *unit_vector)
{
	match_assert_valid_real_normal3d(THIS_FILE, 38, unit_vector);

	real i = (real)fabs(unit_vector->i);
	real j = (real)fabs(unit_vector->j);
	real k = (real)fabs(unit_vector->k);
	real u, v;
	long face;

	if (i > j)
	{
		if (i > k)
		{
			face = unit_vector->i > 0.0f ? 0 : 3;
			u = unit_vector->j / i;
			v = unit_vector->k / i;
		}
		else
		{
			face = unit_vector->k > 0.0f ? 2 : 5;
			u = unit_vector->i / k;
			v = unit_vector->j / k;
		}
	}
	else if (j > k)
	{
		face = unit_vector->j > 0.0f ? 1 : 4;
		u = unit_vector->i / j;
		v = unit_vector->k / j;
	}
	else
	{
		face = unit_vector->k > 0.0f ? 2 : 5;
		u = unit_vector->i / k;
		v = unit_vector->j / k;
	}

	match_assert(THIS_FILE, 79, u >= -1.0f && u <= 1.0f);
	match_assert(THIS_FILE, 80, v >= -1.0f && v <= 1.0f);

	long quantized_u = quantize_real(u, -1.0f, 1.0f, k_unit_vector_axis_bit_count, true);
	long quantized_v = quantize_real(v, -1.0f, 1.0f, k_unit_vector_axis_bit_count, true);

	return face | ((quantized_u | (quantized_v << k_unit_vector_axis_bit_count)) << k_unit_vector_face_bit_count);
}

void dequantize_unit_vector3d(long unit_vector_quantization, real_vector3d *unit_vector)
{
	long face = unit_vector_quantization & MASK(k_unit_vector_face_bit_count);
	long quantized_u = (unit_vector_quantization >> k_unit_vector_face_bit_count) & MASK(k_unit_vector_axis_bit_count);
	long quantized_v = (unit_vector_quantization >> (k_unit_vector_face_bit_count + k_unit_vector_axis_bit_count)) & MASK(k_unit_vector_axis_bit_count);
	real u = dequantize_real(quantized_u, -1.0f, 1.0f, k_unit_vector_axis_bit_count, true);
	real v = dequantize_real(quantized_v, -1.0f, 1.0f, k_unit_vector_axis_bit_count, true);

	switch (face)
	{
	case 0:
		unit_vector->n[0] = 1.0f;
		unit_vector->j = u;
		unit_vector->k = v;
		break;
	case 3:
		unit_vector->n[0] = -1.0f;
		unit_vector->j = u;
		unit_vector->k = v;
		break;
	case 1:
		unit_vector->n[0] = u;
		unit_vector->j = 1.0f;
		unit_vector->k = v;
		break;
	case 4:
		unit_vector->n[0] = u;
		unit_vector->j = -1.0f;
		unit_vector->k = v;
		break;
	case 2:
		unit_vector->n[0] = u;
		unit_vector->j = v;
		unit_vector->k = 1.0f;
		break;
	case 5:
		unit_vector->n[0] = u;
		unit_vector->j = v;
		unit_vector->k = -1.0f;
		break;
	default:
		*unit_vector = *global_up3d;
		break;
	}

	normalize3d(unit_vector);
}

bool compare_quantized_unit_vectors3d(real_vector3d const *value1, real_vector3d const *value2)
{
	real i1 = (real)fabs(value1->i);
	real j1 = (real)fabs(value1->j);
	real k1 = (real)fabs(value1->k);
	real i2 = (real)fabs(value2->i);
	real j2 = (real)fabs(value2->j);
	real k2 = (real)fabs(value2->k);
	real scale1 = MAX(i1, j1);
	real scale2 = MAX(i2, j2);
	scale1 = MAX(scale1, k1);
	scale2 = MAX(scale2, k2);

	return c_bitstream::compare_quantized_reals(value1->i / scale1, value2->i / scale2, -1.0f, 1.0f, k_unit_vector_axis_bit_count, true, false)
		&& c_bitstream::compare_quantized_reals(value1->j / scale1, value2->j / scale2, -1.0f, 1.0f, k_unit_vector_axis_bit_count, true, false)
		&& c_bitstream::compare_quantized_reals(value1->k / scale1, value2->k / scale2, -1.0f, 1.0f, k_unit_vector_axis_bit_count, true, false);
}
