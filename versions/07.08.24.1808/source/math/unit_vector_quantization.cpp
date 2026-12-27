/* ---------- headers */

#include "cseries/cseries.h"
#include "math/icosahedron.h"
#include "math/unit_vector_quantization.h"

/* ---------- constants */

#define THIS_FILE "..\\math\\unit_vector_quantization.cpp"

static real const k_icosahedron_edge_length = 2.0f;
static real const k_quantized_unit_vector_tolerance = 0.05f;

/* ---------- public code */

long quantize_unit_vector3d(real_vector3d const *unit_vector)
{
	real_point3d random_point_on_plane;
	real dot_product;
	real scale;
	long face_index;

	match_assert_valid_real_normal3d(THIS_FILE, 24, unit_vector);

	face_index = icosahedron_face_intersection(unit_vector, &dot_product);

	match_assert(THIS_FILE, 28, face_index>=0 && face_index<NUMBEROF(g_icosahedron_faces));
	match_assert(THIS_FILE, 29, dot_product>_real_epsilon);

	scale = g_icosahedron_faces[face_index].d / dot_product;

	real_point3d local_point;
	real_point2d local_point2d;

	random_point_on_plane.x = unit_vector->i * scale;
	random_point_on_plane.y = unit_vector->j * scale;
	random_point_on_plane.z = unit_vector->k * scale;
	matrix4x3_inverse_transform_point(&g_icosahedron_face_transforms[face_index], &random_point_on_plane, &local_point);

	local_point2d.x = 1.0f / k_icosahedron_edge_length * local_point.x;
	local_point2d.y = 1.0f / k_icosahedron_edge_length * local_point.y;

	long quantized_x = (long)(local_point2d.x * k_unit_triangle_axis_maximum);
	long quantized_y = (long)(local_point2d.y * k_unit_triangle_axis_maximum);
	long quantization = (quantized_x & k_unit_triangle_axis_maximum)
		| ((quantized_y & k_unit_triangle_axis_maximum) << k_unit_triangle_axis_bit_count)
		| (face_index << k_unit_triangle_quantization_bit_count);

	return quantization;
}

void dequantize_unit_vector3d(long unit_vector_quantization, real_vector3d *unit_vector)
{
	long face = unit_vector_quantization >> k_unit_triangle_quantization_bit_count;
	long quantized_x = unit_vector_quantization & k_unit_triangle_axis_maximum;
	long quantized_y = (unit_vector_quantization >> k_unit_triangle_axis_bit_count) & k_unit_triangle_axis_maximum;

	unit_vector->i = (real)quantized_x / k_unit_triangle_axis_maximum;
	unit_vector->j = (real)quantized_y / k_unit_triangle_axis_maximum;
	unit_vector->i *= k_icosahedron_edge_length;
	unit_vector->j *= k_icosahedron_edge_length;
	unit_vector->k = 0.0f;
	matrix4x3_transform_point(&g_icosahedron_face_transforms[face], (real_point3d const *)unit_vector, (real_point3d *)unit_vector);
	normalize3d(unit_vector);
}

bool compare_quantized_unit_vectors3d(real_vector3d const *value1, real_vector3d const *value2)
{
	long quantized_value1 = quantize_unit_vector3d(value1);
	long quantized_value2 = quantize_unit_vector3d(value2);
	bool vectors_equal = false;

	if (quantized_value1 == quantized_value2)
	{
		vectors_equal = true;
	}
	else
	{
		real_vector3d dequantized_value1;
		real_vector3d dequantized_value2;
		real_vector3d separation_vector;

		dequantize_unit_vector3d(quantized_value1, &dequantized_value1);
		dequantize_unit_vector3d(quantized_value2, &dequantized_value2);
		subtract_vectors3d(&dequantized_value1, &dequantized_value2, &separation_vector);
		vectors_equal = magnitude_squared3d(&separation_vector) < k_quantized_unit_vector_tolerance;
	}

	return vectors_equal;
}
