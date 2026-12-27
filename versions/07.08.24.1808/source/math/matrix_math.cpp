/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "..\\math\\matrix_math.cpp"

enum
{
	k_maximum_svd_rows = 4096,
	k_maximum_svd_columns = 16,
	k_maximum_svd_iterations = 100
};

/* ---------- prototypes */

static double nr_pythag(double a, double b);

/* ---------- macros */

#define SIGN(a, b) ((b) >= 0.0 ? ((a) >= 0.0 ? (a) : -(a)) : ((a) >= 0.0 ? -(a) : (a)))

/* ---------- inline code */

inline double nr_sign(double a, double b)
{
	return SIGN(a, b);
}

/* ---------- code */

void matrix4x3_identity(real_matrix4x3 *matrix)
{
	matrix->scale = 1.0f;
	matrix->n[0][0] = 1.0f;
	matrix->n[0][1] = 0.0f;
	matrix->n[0][2] = 0.0f;
	matrix->n[1][0] = 0.0f;
	matrix->n[1][1] = 1.0f;
	matrix->n[1][2] = 0.0f;
	matrix->n[2][0] = 0.0f;
	matrix->n[2][1] = 0.0f;
	matrix->n[2][2] = 1.0f;
	matrix->n[3][0] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][2] = 0.0f;
}

void matrix4x3_transpose(real_matrix4x3 *matrix)
{
	real swap;

	swap = matrix->n[1][0];
	matrix->n[1][0] = matrix->n[0][1];
	matrix->n[0][1] = swap;
	swap = matrix->n[2][0];
	matrix->n[2][0] = matrix->n[0][2];
	matrix->n[0][2] = swap;
	swap = matrix->n[2][1];
	matrix->n[2][1] = matrix->n[1][2];
	matrix->n[1][2] = swap;
}

void matrix4x3_inverse(real_matrix4x3 const *matrix, real_matrix4x3 *result)
{
	if (matrix->scale != 0.0f)
	{
		real x = -matrix->origin.x;
		real y = -matrix->origin.y;
		real z = -matrix->origin.z;
		real swap;

		if (matrix->scale != 1.0f)
		{
			result->scale = 1.0f / matrix->scale;
			x *= result->scale;
			y *= result->scale;
			z *= result->scale;
		}
		else
		{
			result->scale = 1.0f;
		}

		result->n[0][0] = matrix->n[0][0];
		result->n[1][1] = matrix->n[1][1];
		result->n[2][2] = matrix->n[2][2];
		swap = matrix->n[1][0];
		result->n[1][0] = matrix->n[0][1];
		result->n[0][1] = swap;
		swap = matrix->n[2][0];
		result->n[2][0] = matrix->n[0][2];
		result->n[0][2] = swap;
		swap = matrix->n[2][1];
		result->n[2][1] = matrix->n[1][2];
		result->n[1][2] = swap;

		result->n[3][0] = x * result->n[0][0] + y * result->n[1][0] + z * result->n[2][0];
		result->n[3][1] = x * result->n[0][1] + y * result->n[1][1] + z * result->n[2][1];
		result->n[3][2] = x * result->n[0][2] + y * result->n[1][2] + z * result->n[2][2];
	}
	else
	{
		csmemset(result, 0, sizeof(*result));
	}
}

void matrix4x3_scale(real_matrix4x3 *matrix, real scale)
{
	matrix->scale = scale;
	matrix->n[0][0] = 1.0f;
	matrix->n[0][1] = 0.0f;
	matrix->n[0][2] = 0.0f;
	matrix->n[1][0] = 0.0f;
	matrix->n[1][1] = 1.0f;
	matrix->n[1][2] = 0.0f;
	matrix->n[2][0] = 0.0f;
	matrix->n[2][1] = 0.0f;
	matrix->n[2][2] = 1.0f;
	matrix->n[3][0] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][2] = 0.0f;
}

void matrix4x3_translation(real_matrix4x3 *matrix, real_point3d const *point)
{
	matrix->scale = 1.0f;
	matrix->n[0][0] = 1.0f;
	matrix->n[0][1] = 0.0f;
	matrix->n[0][2] = 0.0f;
	matrix->n[1][0] = 0.0f;
	matrix->n[1][1] = 1.0f;
	matrix->n[1][2] = 0.0f;
	matrix->n[2][0] = 0.0f;
	matrix->n[2][1] = 0.0f;
	matrix->n[2][2] = 1.0f;
	matrix->position = *point;
}

void matrix4x3_rotation_from_axis_and_angle(real_matrix4x3 *matrix, real_vector3d const *axis, real sine, real cosine)
{
	real_vector3d axis_squared;
	real_vector3d axis_sine;

	axis_squared.i = axis->i * axis->i;
	axis_squared.j = axis->j * axis->j;
	axis_squared.k = axis->k * axis->k;
	axis_sine.i = sine * axis->i;
	axis_sine.j = sine * axis->j;
	axis_sine.k = sine * axis->k;

	matrix->scale = 1.0f;
	matrix->n[0][0] = axis_squared.i + cosine * (1.0f - axis_squared.i);
	matrix->n[1][0] = matrix->n[0][1] = axis->i * axis->j * (1.0f - cosine);
	matrix->n[1][0] -= axis_sine.k;
	matrix->n[0][1] += axis_sine.k;
	matrix->n[1][1] = axis_squared.j + cosine * (1.0f - axis_squared.j);
	matrix->n[2][0] = matrix->n[0][2] = axis->k * axis->i * (1.0f - cosine);
	matrix->n[2][0] += axis_sine.j;
	matrix->n[0][2] -= axis_sine.j;
	matrix->n[2][2] = axis_squared.k + cosine * (1.0f - axis_squared.k);
	matrix->n[2][1] = matrix->n[1][2] = axis->j * axis->k * (1.0f - cosine);
	matrix->n[2][1] -= axis_sine.i;
	matrix->n[1][2] += axis_sine.i;
	matrix->n[3][2] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][0] = 0.0f;
}

real_matrix3x3 *matrix3x3_rotation_from_quaternion(real_matrix3x3 *matrix, real_quaternion const *quaternion)
{
	real n = quaternion->v.i * quaternion->v.i + quaternion->v.j * quaternion->v.j + quaternion->v.k * quaternion->v.k + quaternion->w * quaternion->w;
	real scale = n > k_real_epsilon ? 2.0f / n : 0.0f;
	real xs = quaternion->v.i * scale;
	real ys = quaternion->v.j * scale;
	real zs = quaternion->v.k * scale;
	real wx = quaternion->w * xs;
	real wy = quaternion->w * ys;
	real wz = quaternion->w * zs;
	real xx = quaternion->v.i * xs;
	real xy = quaternion->v.i * ys;
	real xz = quaternion->v.i * zs;
	real yy = quaternion->v.j * ys;
	real yz = quaternion->v.j * zs;
	real zz = quaternion->v.k * zs;

	matrix->forward.i = 1.0f - (yy + zz);
	matrix->left.i = xy - wz;
	matrix->up.i = xz + wy;
	matrix->forward.j = xy + wz;
	matrix->left.j = 1.0f - (xx + zz);
	matrix->up.j = yz - wx;
	matrix->forward.k = xz - wy;
	matrix->left.k = yz + wx;
	matrix->up.k = 1.0f - (xx + yy);

	return matrix;
}

void matrix4x3_rotation_from_quaternion(real_matrix4x3 *matrix, real_quaternion const *quaternion)
{
	matrix3x3_rotation_from_quaternion(&matrix->matrix3x3, quaternion);
	matrix->origin.x = 0.0f;
	matrix->origin.y = 0.0f;
	matrix->origin.z = 0.0f;
	matrix->scale = 1.0f;
}

void matrix4x3_rotation_to_quaternion(real_matrix4x3 const *matrix, real_quaternion *quaternion)
{
	matrix3x3_rotation_to_quaternion(&matrix->matrix3x3, quaternion);
}

void matrix4x3_from_point_and_vectors(real_matrix4x3 *matrix, real_point3d const *point, real_vector3d const *forward, real_vector3d const *up)
{
	matrix4x3_rotation_from_vectors(matrix, forward, up);
	matrix->position = *point;
}

void matrix4x3_from_point_and_quaternion(real_matrix4x3 *matrix, real_point3d const *point, real_quaternion const *quaternion)
{
	matrix4x3_rotation_from_quaternion(matrix, quaternion);
	matrix->position = *point;
}

#ifdef _XBOX
void matrix4x3_from_orientation(real_matrix4x3 *matrix, real_orientation const *orientation)
{
	__declspec(align(16)) static unsigned long const sign_mask[4] = { 0x80000000, 0, 0, 0x80000000 };
	static real const one = 1.0f;
	static real const epsilon = k_real_epsilon;

	__asm
	{
		mov eax, orientation
		mov ecx, matrix

		movlps xmm0, [eax]
		movhps xmm0, [eax + 08h]
		movaps xmm7, xmm0

		// xmm0 = magnitude squared
		mulps xmm0, xmm7
		movhlps xmm1, xmm0
		addps xmm0, xmm1
		movaps xmm1, xmm0
		shufps xmm1, xmm1, 55h
		addss xmm0, xmm1
		comiss xmm0, epsilon
		ja compute_rotation

		// degenerate quaternion, use the identity
		movss xmm0, one
		movlps [ecx + 04h], xmm0
		movhps [ecx + 0Ch], xmm0
		movlps [ecx + 14h], xmm0
		movhps [ecx + 1Ch], xmm0
		movss [ecx + 24h], xmm0
		jmp compute_translation_and_scale

	compute_rotation:
		// xmm7 = quaternion * 2 / magnitude squared
		rcpss xmm1, xmm0
		mulss xmm0, xmm1
		mulss xmm0, xmm1
		addss xmm1, xmm1
		subss xmm1, xmm0
		addss xmm1, xmm1
		shufps xmm1, xmm1, 0
		mulps xmm7, xmm1

		movss xmm4, [eax]
		shufps xmm4, xmm4, 0
		mulps xmm4, xmm7
		movss xmm5, [eax + 0Ch]
		shufps xmm5, xmm5, 0
		mulps xmm5, xmm7
		movss xmm6, [eax + 04h]
		shufps xmm6, xmm6, 0
		mulps xmm6, xmm7
		movhlps xmm7, xmm7
		mulss xmm7, [eax + 08h]

		movaps xmm0, xmm4
		shufps xmm0, xmm0, 99h
		movaps xmm1, xmm5
		shufps xmm1, xmm1, 66h
		xorps xmm1, sign_mask
		addps xmm0, xmm1
		movhps [ecx + 08h], xmm0
		movss [ecx + 10h], xmm0
		movlps [ecx + 18h], xmm0

		movhlps xmm2, xmm6
		shufps xmm6, xmm6, 55h
		movss xmm0, one
		subss xmm0, xmm7
		movss xmm1, xmm0
		subss xmm0, xmm6
		movss [ecx + 04h], xmm0
		subss xmm1, xmm4
		movss [ecx + 14h], xmm1
		movss xmm3, one
		subss xmm3, xmm4
		subss xmm3, xmm6
		movss [ecx + 24h], xmm3
		movss xmm7, xmm2
		subss xmm7, xmm5
		movss [ecx + 20h], xmm7
		addss xmm2, xmm5
		movss [ecx + 18h], xmm2

	compute_translation_and_scale:
		movss xmm0, [eax + 1Ch]
		movss [ecx], xmm0
		movlps xmm0, [eax + 10h]
		movlps [ecx + 28h], xmm0
		movss xmm0, [eax + 18h]
		movss [ecx + 30h], xmm0
	}
}
#else
void matrix4x3_from_orientation(real_matrix4x3 *matrix, real_orientation const *orientation)
{
	matrix4x3_rotation_from_quaternion(matrix, &orientation->rotation);
	matrix->position = orientation->translation;
	matrix->scale = orientation->scale;
}
#endif

void matrix4x3_to_orientation(real_matrix4x3 const *matrix, real_orientation *orientation)
{
	matrix3x3_rotation_to_quaternion(&matrix->matrix3x3, &orientation->rotation);
	orientation->translation = matrix->origin;
	orientation->scale = matrix->scale;
}

void matrix4x3_from_plane(real_matrix4x3 *matrix, real_plane3d const *plane)
{
	real_vector3d forward;
	real_point3d origin;

	match_assert(THIS_FILE, 606, valid_real_plane3d(plane));

	perpendicular3d(&plane->n, &forward);
	normalize3d(&forward);

	origin.x = plane->n.i * plane->d;
	origin.y = plane->n.j * plane->d;
	origin.z = plane->n.k * plane->d;

	matrix4x3_from_point_and_vectors(matrix, &origin, &forward, &plane->n);
}

void matrix4x3_to_point_and_vectors(real_matrix4x3 const *matrix, real_point3d *point, real_vector3d *forward, real_vector3d *up)
{
	*forward = matrix->forward;
	*up = matrix->up;
	*point = matrix->origin;
}

real_vector3d *vector_from_matrices4x3(real_matrix4x3 const *a, real_matrix4x3 const *b, real_vector3d *rotation)
{
	real_matrix4x3 a_inverse;
	real_matrix4x3 displacement_rotation_matrix;
	real_quaternion displacement_rotation_quaternion;
	real angle;

	matrix4x3_inverse(a, &a_inverse);
	matrix4x3_multiply(b, &a_inverse, &displacement_rotation_matrix);
	matrix4x3_rotation_to_quaternion(&displacement_rotation_matrix, &displacement_rotation_quaternion);
	quaternion_to_angle_and_vector(&displacement_rotation_quaternion, &angle, rotation);
	scale_vector3d(rotation, angle, rotation);

	return rotation;
}

real_plane3d *matrix4x3_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result)
{
	matrix4x3_transform_normal(matrix, &plane->n, &result->n);
	result->d = matrix->scale * plane->d + dot_product3d((real_vector3d const *)&matrix->position, &result->n);

	return result;
}

real_plane3d *matrix4x3_inverse_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result)
{
	if (matrix->scale != 0.0f)
	{
		result->d = plane->d - dot_product3d((real_vector3d const *)&matrix->position, &plane->n);

		if (matrix->scale != 1.0f)
		{
			result->d /= matrix->scale;
		}

		matrix4x3_inverse_transform_vector(matrix, &plane->n, &result->n);
	}
	else
	{
		result->d = 0.0f;
	}

	return result;
}

real_point3d *matrix4x3_transform_point(real_matrix4x3 const *matrix, real_point3d const *point, real_point3d *result)
{
	match_assert(THIS_FILE, 665, matrix && point && result);

	real x = point->x;
	real y = point->y;
	real z = point->z;

	if (matrix->scale != 1.0f)
	{
		x *= matrix->scale;
		y *= matrix->scale;
		z *= matrix->scale;
	}

	result->x = x * matrix->n[0][0] + y * matrix->n[1][0] + z * matrix->n[2][0] + matrix->position.x;
	result->y = x * matrix->n[0][1] + y * matrix->n[1][1] + z * matrix->n[2][1] + matrix->position.y;
	result->z = x * matrix->n[0][2] + y * matrix->n[1][2] + z * matrix->n[2][2] + matrix->position.z;

	return result;
}

real_vector3d *matrix4x3_transform_vector(real_matrix4x3 const *matrix, real_vector3d const *vector, real_vector3d *result)
{
	real i = vector->i;
	real j = vector->j;
	real k = vector->k;

	if (matrix->scale != 1.0f)
	{
		i *= matrix->scale;
		j *= matrix->scale;
		k *= matrix->scale;
	}

	result->i = i * matrix->n[0][0] + j * matrix->n[1][0] + k * matrix->n[2][0];
	result->j = i * matrix->n[0][1] + j * matrix->n[1][1] + k * matrix->n[2][1];
	result->k = i * matrix->n[0][2] + j * matrix->n[1][2] + k * matrix->n[2][2];

	return result;
}

real_vector3d *matrix4x3_transform_normal(real_matrix4x3 const *matrix, real_vector3d const *normal, real_vector3d *result)
{
	real i = normal->i;
	real j = normal->j;
	real k = normal->k;

	result->i = i * matrix->n[0][0] + j * matrix->n[1][0] + k * matrix->n[2][0];
	result->j = i * matrix->n[0][1] + j * matrix->n[1][1] + k * matrix->n[2][1];
	result->k = i * matrix->n[0][2] + j * matrix->n[1][2] + k * matrix->n[2][2];

	return result;
}

real_point3d *matrix4x3_inverse_transform_point(real_matrix4x3 const *matrix, real_point3d const *point, real_point3d *result)
{
	if (matrix->scale != 0.0f)
	{
		real x = point->x - matrix->position.x;
		real y = point->y - matrix->position.y;
		real z = point->z - matrix->position.z;

		if (matrix->scale != 1.0f)
		{
			real one_over_scale = 1.0f / matrix->scale;

			x *= one_over_scale;
			y *= one_over_scale;
			z *= one_over_scale;
		}

		result->x = x * matrix->n[0][0] + y * matrix->n[0][1] + z * matrix->n[0][2];
		result->y = x * matrix->n[1][0] + y * matrix->n[1][1] + z * matrix->n[1][2];
		result->z = x * matrix->n[2][0] + y * matrix->n[2][1] + z * matrix->n[2][2];
	}
	else
	{
		result->x = 0.0f;
		result->y = 0.0f;
		result->z = 0.0f;
	}

	return result;
}

real_vector3d *matrix4x3_inverse_transform_vector(real_matrix4x3 const *matrix, real_vector3d const *vector, real_vector3d *result)
{
	real i = vector->i;
	real j = vector->j;
	real k = vector->k;

	if (matrix->scale != 1.0f)
	{
		real one_over_scale = 1.0f / matrix->scale;

		i *= one_over_scale;
		j *= one_over_scale;
		k *= one_over_scale;
	}

	result->i = i * matrix->n[0][0] + j * matrix->n[0][1] + k * matrix->n[0][2];
	result->j = i * matrix->n[1][0] + j * matrix->n[1][1] + k * matrix->n[1][2];
	result->k = i * matrix->n[2][0] + j * matrix->n[2][1] + k * matrix->n[2][2];

	return result;
}

real_vector3d *matrix4x3_inverse_transform_normal(real_matrix4x3 const *matrix, real_vector3d const *normal, real_vector3d *result)
{
	real i = normal->i;
	real j = normal->j;
	real k = normal->k;

	result->i = i * matrix->n[0][0] + j * matrix->n[0][1] + k * matrix->n[0][2];
	result->j = i * matrix->n[1][0] + j * matrix->n[1][1] + k * matrix->n[1][2];
	result->k = i * matrix->n[2][0] + j * matrix->n[2][1] + k * matrix->n[2][2];

	return result;
}

#ifdef _XBOX
void matrix4x3_transform_points(real_matrix4x3 const *matrix, long point_count, real_point3d const *const points, real_point3d *const results)
{
	__asm
	{
		mov ecx, matrix

		movss xmm0, [ecx + 04h]
		movss xmm1, [ecx + 10h]
		movss xmm2, [ecx + 1Ch]
		movss xmm3, [ecx + 28h]
		movhps xmm0, [ecx + 08h]
		movhps xmm1, [ecx + 14h]
		movhps xmm2, [ecx + 20h]
		movhps xmm3, [ecx + 2Ch]

		movss xmm4, [ecx]
		shufps xmm4, xmm4, 0
		mulps xmm0, xmm4
		mulps xmm1, xmm4
		mulps xmm2, xmm4

		mov ecx, point_count
		cmp ecx, 0
		jle done

		mov edx, points
		mov eax, results
		sub eax, edx

	next_point:
		movss xmm4, [edx]
		movss xmm5, [edx + 04h]
		movss xmm6, [edx + 08h]
		shufps xmm4, xmm4, 0
		shufps xmm5, xmm5, 0
		shufps xmm6, xmm6, 0
		mulps xmm4, xmm0
		mulps xmm5, xmm1
		mulps xmm6, xmm2
		addps xmm4, xmm5
		addps xmm6, xmm3
		addps xmm4, xmm6
		movss [edx + eax], xmm4
		movhps [edx + eax + 04h], xmm4

		add edx, 0Ch
		dec ecx
		jnz next_point

	done:
	}
}
#else
void matrix4x3_transform_points(real_matrix4x3 const *matrix, long point_count, real_point3d const *const points, real_point3d *const results)
{
	match_assert(THIS_FILE, 861, point_count <= 0 || points);

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		matrix4x3_transform_point(matrix, &points[point_index], &results[point_index]);
	}
}
#endif

void matrix4x3_inverse_transform_points(real_matrix4x3 const *matrix, long point_count, real_point3d const *const points, real_point3d *const results)
{
	for (long point_index = 0; point_index < point_count; point_index++)
	{
		matrix4x3_inverse_transform_point(matrix, &points[point_index], &results[point_index]);
	}
}

#ifdef _XBOX
__declspec(naked) void __fastcall matrix4x3_multiply(real_matrix4x3 const *a, real_matrix4x3 const *b, real_matrix4x3 *result)
{
	__asm
	{
		mov eax, [esp + 4]

		movss xmm7, [ecx]
		shufps xmm7, xmm7, 0
		movss xmm3, [edx]
		movss xmm0, [edx + 28h]
		movss xmm1, [edx + 2Ch]
		movss xmm2, [edx + 30h]
		shufps xmm0, xmm0, 0
		shufps xmm1, xmm1, 0
		shufps xmm2, xmm2, 0
		mulss xmm3, xmm7

		movss xmm4, [ecx + 04h]
		movhps xmm4, [ecx + 08h]
		movss xmm5, [ecx + 10h]
		movhps xmm5, [ecx + 14h]
		movss xmm6, [ecx + 1Ch]
		movhps xmm6, [ecx + 20h]

		mulps xmm0, xmm4
		mulps xmm1, xmm5
		mulps xmm2, xmm6
		addps xmm0, xmm1
		addps xmm0, xmm2
		mulps xmm0, xmm7
		movss xmm1, [ecx + 28h]
		movhps xmm1, [ecx + 2Ch]
		addps xmm0, xmm1
		movss xmm2, [edx + 24h]
		movss [eax + 28h], xmm0
		movhps [eax + 2Ch], xmm0

		movss xmm1, [edx + 20h]
		movss xmm0, [edx + 1Ch]
		shufps xmm2, xmm2, 0
		shufps xmm1, xmm1, 0
		shufps xmm0, xmm0, 0
		mulps xmm2, xmm6
		mulps xmm1, xmm5
		mulps xmm0, xmm4
		addps xmm1, xmm2
		addps xmm0, xmm1
		movss xmm2, [edx + 18h]
		movss [eax + 1Ch], xmm0
		movhps [eax + 20h], xmm0

		movss xmm1, [edx + 14h]
		movss xmm0, [edx + 10h]
		shufps xmm2, xmm2, 0
		shufps xmm1, xmm1, 0
		shufps xmm0, xmm0, 0
		mulps xmm2, xmm6
		mulps xmm1, xmm5
		mulps xmm0, xmm4
		addps xmm1, xmm2
		addps xmm0, xmm1
		movss xmm2, [edx + 0Ch]
		movss [eax + 10h], xmm0
		movhps [eax + 14h], xmm0

		movss xmm1, [edx + 08h]
		movss xmm0, [edx + 04h]
		shufps xmm2, xmm2, 0
		shufps xmm1, xmm1, 0
		shufps xmm0, xmm0, 0
		mulps xmm2, xmm6
		mulps xmm1, xmm5
		mulps xmm0, xmm4
		addps xmm1, xmm2
		addps xmm0, xmm1
		movss [eax + 04h], xmm0
		movhps [eax + 08h], xmm0

		movss [eax], xmm3

		ret 4
	}
}
#else
__declspec(naked) void __fastcall matrix4x3_multiply(real_matrix4x3 const *a, real_matrix4x3 const *b, real_matrix4x3 *result)
{
	__asm
	{
		mov eax, [esp + 04h]
		movss xmm2, [ecx + 24h]
		movhps xmm2, [ecx + 1Ch]
		movss xmm3, [edx + 04h]
		movss xmm4, [edx + 08h]
		movss xmm0, [ecx + 04h]
		movhps xmm0, [ecx + 08h]
		shufps xmm2, xmm2, 36h
		shufps xmm3, xmm3, 0
		movss xmm1, [ecx + 10h]
		movhps xmm1, [ecx + 14h]
		shufps xmm4, xmm4, 0
		mulps xmm3, xmm0
		movss xmm5, [edx + 0Ch]
		movss xmm6, [edx + 10h]
		mulps xmm4, xmm1
		shufps xmm5, xmm5, 0
		mulps xmm5, xmm2
		shufps xmm6, xmm6, 0
		mulps xmm6, xmm0
		addps xmm3, xmm4
		movss xmm7, [edx + 14h]
		movss xmm4, [edx + 20h]
		shufps xmm7, xmm7, 0
		addps xmm3, xmm5
		mulps xmm7, xmm1
		shufps xmm4, xmm4, 0
		movss xmm5, [edx + 18h]
		shufps xmm5, xmm5, 0
		mulps xmm4, xmm1
		mulps xmm5, xmm2
		addps xmm6, xmm7
		movss xmm7, [edx + 1Ch]
		movss [eax + 04h], xmm3
		movhps [eax + 08h], xmm3
		addps xmm6, xmm5
		shufps xmm7, xmm7, 0
		movss xmm5, [edx + 24h]
		mulps xmm7, xmm0
		shufps xmm5, xmm5, 0
		movss [eax + 10h], xmm6
		mulps xmm5, xmm2
		addps xmm7, xmm4
		movhps [eax + 14h], xmm6
		addps xmm7, xmm5
		shufps xmm7, xmm7, 8Fh
		movhps [eax + 1Ch], xmm7
		movss [eax + 24h], xmm7
		movss xmm3, [edx + 28h]
		movss xmm4, [edx + 2Ch]
		movss xmm5, [edx + 30h]
		shufps xmm3, xmm3, 0
		shufps xmm4, xmm4, 0
		shufps xmm5, xmm5, 0
		mulps xmm3, xmm0
		mulps xmm4, xmm1
		mulps xmm5, xmm2
		movss xmm6, [ecx + 28h]
		addps xmm3, xmm4
		movhps xmm6, [ecx + 2Ch]
		addps xmm3, xmm5
		movss xmm5, [ecx]
		movss xmm0, xmm5
		mulss xmm0, [edx]
		shufps xmm5, xmm5, 0
		mulps xmm3, xmm5
		addps xmm3, xmm6
		movss [eax + 28h], xmm3
		movhps [eax + 2Ch], xmm3
		movss [eax], xmm0
		ret 4
	}
}
#endif

real matrix3x3_determinant(real_matrix3x3 const *matrix)
{
	return matrix->n[0][0] * matrix->n[1][1] * matrix->n[2][2]
		+ matrix->n[0][1] * matrix->n[1][2] * matrix->n[2][0]
		+ matrix->n[0][2] * matrix->n[1][0] * matrix->n[2][1]
		- matrix->n[0][0] * matrix->n[1][2] * matrix->n[2][1]
		- matrix->n[0][1] * matrix->n[1][0] * matrix->n[2][2]
		- matrix->n[0][2] * matrix->n[1][1] * matrix->n[2][0];
}

real_matrix3x3 *matrix3x3_transpose(real_matrix3x3 const *matrix, real_matrix3x3 *result)
{
	if (matrix == result)
	{
		real swap;

		swap = matrix->n[0][1];
		result->n[0][1] = matrix->n[1][0];
		result->n[1][0] = swap;
		swap = matrix->n[0][2];
		result->n[0][2] = matrix->n[2][0];
		result->n[2][0] = swap;
		swap = matrix->n[1][2];
		result->n[1][2] = matrix->n[2][1];
		result->n[2][1] = swap;
	}
	else
	{
		result->n[0][0] = matrix->n[0][0];
		result->n[0][1] = matrix->n[1][0];
		result->n[0][2] = matrix->n[2][0];
		result->n[1][0] = matrix->n[0][1];
		result->n[1][1] = matrix->n[1][1];
		result->n[1][2] = matrix->n[2][1];
		result->n[2][0] = matrix->n[0][2];
		result->n[2][1] = matrix->n[1][2];
		result->n[2][2] = matrix->n[2][2];
	}

	return result;
}

real_matrix3x3 *matrix3x3_inverse(real_matrix3x3 const *matrix, real determinant, real_matrix3x3 *result)
{
	real_matrix3x3 copy;

	if (matrix == result)
	{
		copy = *matrix;
		matrix = &copy;
	}

	{
		match_assert_valid_real(THIS_FILE, 1255, determinant);

		real oodeterminant = 1.0f / determinant;

		match_assert_valid_real(THIS_FILE, 1261, oodeterminant);

		short i;
		short j;

		for (i = 0; i < 3; i++)
		{
			for (j = 0; j < 3; j++)
			{
				short i1 = i < 2 ? i + 1 : 0;
				short i2 = i > 0 ? i - 1 : 2;
				short j1 = j < 2 ? j + 1 : 0;
				short j2 = j > 0 ? j - 1 : 2;

				result->n[j][i] = oodeterminant * (matrix->n[i1][j1] * matrix->n[i2][j2] - matrix->n[i1][j2] * matrix->n[i2][j1]);
			}
		}
	}

	return result;
}

real_matrix3x3 *matrix3x3_from_forward_and_up(real_matrix3x3 *matrix, real_vector3d const *forward, real_vector3d const *up)
{
	matrix->forward = *forward;
	cross_product3d(up, forward, &matrix->left);
	matrix->up = *up;

	return matrix;
}

real_matrix3x3 *matrix3x3_from_axis_and_angle(real_matrix3x3 *matrix, real_vector3d const *axis, real sine, real cosine)
{
	real_vector3d axis_squared;
	real_vector3d axis_sine;

	axis_squared.i = axis->i * axis->i;
	axis_squared.j = axis->j * axis->j;
	axis_squared.k = axis->k * axis->k;
	axis_sine.i = sine * axis->i;
	axis_sine.j = sine * axis->j;
	axis_sine.k = sine * axis->k;

	matrix->n[0][0] = axis_squared.i + cosine * (1.0f - axis_squared.i);
	matrix->n[1][0] = matrix->n[0][1] = axis->i * axis->j * (1.0f - cosine);
	matrix->n[1][0] -= axis_sine.k;
	matrix->n[0][1] += axis_sine.k;
	matrix->n[1][1] = axis_squared.j + cosine * (1.0f - axis_squared.j);
	matrix->n[2][0] = matrix->n[0][2] = axis->k * axis->i * (1.0f - cosine);
	matrix->n[2][0] += axis_sine.j;
	matrix->n[0][2] -= axis_sine.j;
	matrix->n[2][2] = axis_squared.k + cosine * (1.0f - axis_squared.k);
	matrix->n[2][1] = matrix->n[1][2] = axis->j * axis->k * (1.0f - cosine);
	matrix->n[2][1] -= axis_sine.i;
	matrix->n[1][2] += axis_sine.i;

	return matrix;
}

void matrix3x3_from_angles(real_matrix3x3 *matrix, real yaw, real pitch, real roll)
{
	real a = cosine(roll);
	real b = sine(roll);
	real c = cosine(pitch);
	real d = sine(pitch);
	real e = cosine(yaw);
	real f = sine(yaw);
	real ae = a * e;
	real af = a * f;
	real be = b * e;
	real bf = b * f;

	matrix->n[0][0] = c * e;
	matrix->n[0][1] = c * f;
	matrix->n[0][2] = d;
	matrix->n[1][0] = -be * d - af;
	matrix->n[1][1] = -bf * d + ae;
	matrix->n[1][2] = b * c;
	matrix->n[2][0] = -ae * d + bf;
	matrix->n[2][1] = -af * d - be;
	matrix->n[2][2] = a * c;
}

real_matrix3x3 *matrix3x3_multiply(real_matrix3x3 const *a, real_matrix3x3 const *b, real_matrix3x3 *result)
{
	real_matrix3x3 copy;

	if (a == result)
	{
		copy = *a;
		a = &copy;
	}

	if (b == result)
	{
		copy = *b;
		b = &copy;
	}

	result->n[0][0] = a->n[0][0] * b->n[0][0] + a->n[1][0] * b->n[0][1] + a->n[2][0] * b->n[0][2];
	result->n[0][1] = a->n[0][1] * b->n[0][0] + a->n[1][1] * b->n[0][1] + a->n[2][1] * b->n[0][2];
	result->n[0][2] = a->n[0][2] * b->n[0][0] + a->n[1][2] * b->n[0][1] + a->n[2][2] * b->n[0][2];
	result->n[1][0] = a->n[0][0] * b->n[1][0] + a->n[1][0] * b->n[1][1] + a->n[2][0] * b->n[1][2];
	result->n[1][1] = a->n[0][1] * b->n[1][0] + a->n[1][1] * b->n[1][1] + a->n[2][1] * b->n[1][2];
	result->n[1][2] = a->n[0][2] * b->n[1][0] + a->n[1][2] * b->n[1][1] + a->n[2][2] * b->n[1][2];
	result->n[2][0] = a->n[0][0] * b->n[2][0] + a->n[1][0] * b->n[2][1] + a->n[2][0] * b->n[2][2];
	result->n[2][1] = a->n[0][1] * b->n[2][0] + a->n[1][1] * b->n[2][1] + a->n[2][1] * b->n[2][2];
	result->n[2][2] = a->n[0][2] * b->n[2][0] + a->n[1][2] * b->n[2][1] + a->n[2][2] * b->n[2][2];

	return result;
}

real_vector3d *matrix3x3_transform_vector(real_matrix3x3 const *matrix, real_vector3d const *vector, real_vector3d *result)
{
	real_vector3d copy;

	if (vector == result)
	{
		copy = *vector;
		vector = &copy;
	}

	result->i = vector->i * matrix->n[0][0] + vector->j * matrix->n[1][0] + vector->k * matrix->n[2][0];
	result->j = vector->i * matrix->n[0][1] + vector->j * matrix->n[1][1] + vector->k * matrix->n[2][1];
	result->k = vector->i * matrix->n[0][2] + vector->j * matrix->n[1][2] + vector->k * matrix->n[2][2];

	return result;
}

real_vector3d *matrix3x3_inverse_transform_vector(real_matrix3x3 const *matrix, real_vector3d const *vector, real_vector3d *result)
{
	real_vector3d copy;

	if (vector == result)
	{
		copy = *vector;
		vector = &copy;
	}

	result->i = vector->i * matrix->n[0][0] + vector->j * matrix->n[0][1] + vector->k * matrix->n[0][2];
	result->j = vector->i * matrix->n[1][0] + vector->j * matrix->n[1][1] + vector->k * matrix->n[1][2];
	result->k = vector->i * matrix->n[2][0] + vector->j * matrix->n[2][1] + vector->k * matrix->n[2][2];

	return result;
}

bool linear_equation_solve_3x3(double const a[3][3], double const b[3], double x[3])
{
	long x_pivot;
	long y_pivot;
	long row_index;
	long reduce_indices[2];
	double x_pivot_row[4];
	double y_pivot_row[3];
	double reduced_rows[2][3];
	double final_row[2];

	if (abs(a[1][0]) > abs(a[2][0]))
	{
		if (abs(a[0][0]) > abs(a[1][0]))
		{
			x_pivot = 0;
			reduce_indices[0] = 1;
			reduce_indices[1] = 2;
		}
		else
		{
			x_pivot = 1;
			reduce_indices[0] = 0;
			reduce_indices[1] = 2;
		}
	}
	else
	{
		if (abs(a[0][0]) > abs(a[2][0]))
		{
			x_pivot = 0;
			reduce_indices[0] = 1;
			reduce_indices[1] = 2;
		}
		else
		{
			x_pivot = 2;
			reduce_indices[0] = 0;
			reduce_indices[1] = 1;
		}
	}
	if (abs(a[x_pivot][0]) < k_real_epsilon)
	{
		return false;
	}
	x_pivot_row[0] = a[x_pivot][0];
	x_pivot_row[1] = a[x_pivot][1] / x_pivot_row[0];
	x_pivot_row[2] = a[x_pivot][2] / x_pivot_row[0];
	x_pivot_row[3] = b[x_pivot] / x_pivot_row[0];
	for (row_index = 0; row_index < 2; row_index++)
	{
		long row = reduce_indices[row_index];
		double multiplier = -a[row][0];
		reduced_rows[row_index][0] = a[row][1] + multiplier * x_pivot_row[1];
		reduced_rows[row_index][1] = a[row][2] + multiplier * x_pivot_row[2];
		reduced_rows[row_index][2] = b[row] + multiplier * x_pivot_row[3];
	}
	y_pivot = abs(reduced_rows[1][0]) > abs(reduced_rows[0][0]);
	if (abs(reduced_rows[y_pivot][0]) < k_real_epsilon)
	{
		return false;
	}
	y_pivot_row[0] = reduced_rows[y_pivot][0];
	y_pivot_row[1] = reduced_rows[y_pivot][1] / y_pivot_row[0];
	y_pivot_row[2] = reduced_rows[y_pivot][2] / y_pivot_row[0];
	{
		double multiplier = -reduced_rows[y_pivot == 0][0];
		final_row[0] = reduced_rows[y_pivot == 0][1] + multiplier * y_pivot_row[1];
		final_row[1] = reduced_rows[y_pivot == 0][2] + multiplier * y_pivot_row[2];
	}
	if (abs(final_row[0]) < k_real_epsilon)
	{
		return false;
	}
	x[2] = final_row[1] / final_row[0];
	x[1] = y_pivot_row[2] - y_pivot_row[1] * x[2];
	x[0] = x_pivot_row[3] - x_pivot_row[2] * x[2] - x_pivot_row[1] * x[1];
#ifdef _XBOX
	{
		double x_prime[3];
		real_vector3d solution_error;
		x_prime[0] = a[0][0] * x[0] + a[0][1] * x[1] + a[0][2] * x[2];
		x_prime[1] = a[1][0] * x[0] + a[1][1] * x[1] + a[1][2] * x[2];
		x_prime[2] = a[2][0] * x[0] + a[2][1] * x[1] + a[2][2] * x[2];
		solution_error.n[0] = (real)(x_prime[0] - b[0]);
		solution_error.n[1] = (real)(x_prime[1] - b[1]);
		solution_error.n[2] = (real)(x_prime[2] - b[2]);
		match_assert(THIS_FILE, 1550, magnitude3d(&solution_error) < k_real_epsilon);
	}
#endif
	return true;
}

bool linear_equation_solve_4x4(double const a[4][4], double const b[4], double x[4])
{
	long row_index;
	long x_pivot;
	long y_pivot;
	long z_pivot;
	double x_pivot_row[5];
	double y_pivot_row[4];
	double z_pivot_row[3];
	double final_row[2];
	long y_reduced_indices[3];
	long z_reduced_indices[2];
	double y_reduced_rows[3][4];
	double z_reduced_rows[2][3];

	{
		double pivot_magnitude = 0.0;
		x_pivot = NONE;
		for (row_index = 0; row_index < 4; row_index++)
		{
			double magnitude = abs(a[row_index][0]);
			if (magnitude > pivot_magnitude)
			{
				pivot_magnitude = magnitude;
				x_pivot = row_index;
			}
		}
		if (pivot_magnitude < k_real_epsilon)
		{
			return false;
		}
		else
		{
			for (row_index = 0; row_index < 3; row_index++)
			{
				y_reduced_indices[row_index] = (x_pivot + row_index + 1) % 4;
			}
		}
	}
	x_pivot_row[0] = a[x_pivot][0];
	x_pivot_row[1] = a[x_pivot][1] / x_pivot_row[0];
	x_pivot_row[2] = a[x_pivot][2] / x_pivot_row[0];
	x_pivot_row[3] = a[x_pivot][3] / x_pivot_row[0];
	x_pivot_row[4] = b[x_pivot] / x_pivot_row[0];
	for (row_index = 0; row_index < 3; row_index++)
	{
		long row = y_reduced_indices[row_index];
		double multiplier = -a[row][0];
		y_reduced_rows[row_index][0] = a[row][1] + multiplier * x_pivot_row[1];
		y_reduced_rows[row_index][1] = a[row][2] + multiplier * x_pivot_row[2];
		y_reduced_rows[row_index][2] = a[row][3] + multiplier * x_pivot_row[3];
		y_reduced_rows[row_index][3] = b[row] + multiplier * x_pivot_row[4];
	}
	{
		double pivot_magnitude = 0.0;
		y_pivot = NONE;
		for (row_index = 0; row_index < 3; row_index++)
		{
			double magnitude = abs(y_reduced_rows[row_index][0]);
			if (magnitude > pivot_magnitude)
			{
				pivot_magnitude = magnitude;
				y_pivot = row_index;
			}
		}
		if (pivot_magnitude < k_real_epsilon)
		{
			return false;
		}
		else
		{
			for (row_index = 0; row_index < 2; row_index++)
			{
				z_reduced_indices[row_index] = (y_pivot + row_index + 1) % 3;
			}
		}
	}
	y_pivot_row[0] = y_reduced_rows[y_pivot][0];
	y_pivot_row[1] = y_reduced_rows[y_pivot][1] / y_pivot_row[0];
	y_pivot_row[2] = y_reduced_rows[y_pivot][2] / y_pivot_row[0];
	y_pivot_row[3] = y_reduced_rows[y_pivot][3] / y_pivot_row[0];
	for (row_index = 0; row_index < 2; row_index++)
	{
		long row = z_reduced_indices[row_index];
		double multiplier = -y_reduced_rows[row][0];
		z_reduced_rows[row_index][0] = y_reduced_rows[row][1] + multiplier * y_pivot_row[1];
		z_reduced_rows[row_index][1] = y_reduced_rows[row][2] + multiplier * y_pivot_row[2];
		z_reduced_rows[row_index][2] = y_reduced_rows[row][3] + multiplier * y_pivot_row[3];
	}
	z_pivot = abs(z_reduced_rows[1][0]) > abs(z_reduced_rows[0][0]);
	if (abs(z_reduced_rows[z_pivot][0]) < k_real_epsilon)
	{
		return false;
	}
	z_pivot_row[0] = z_reduced_rows[z_pivot][0];
	z_pivot_row[1] = z_reduced_rows[z_pivot][1] / z_pivot_row[0];
	z_pivot_row[2] = z_reduced_rows[z_pivot][2] / z_pivot_row[0];
	{
		double multiplier = -z_reduced_rows[z_pivot == 0][0];
		final_row[0] = z_reduced_rows[z_pivot == 0][1] + multiplier * z_pivot_row[1];
		final_row[1] = z_reduced_rows[z_pivot == 0][2] + multiplier * z_pivot_row[2];
	}
	if (abs(final_row[0]) < k_real_epsilon)
	{
		return false;
	}
	x[3] = final_row[1] / final_row[0];
	x[2] = z_pivot_row[2] - z_pivot_row[1] * x[3];
	x[1] = y_pivot_row[3] - y_pivot_row[2] * x[3] - y_pivot_row[1] * x[2];
	x[0] = x_pivot_row[4] - x_pivot_row[3] * x[3] - x_pivot_row[2] * x[2] - x_pivot_row[1] * x[1];
#ifdef _XBOX
	{
		double x_prime[4];
		real_vector4d solution_error;
		x_prime[0] = a[0][0] * x[0] + a[0][1] * x[1] + a[0][2] * x[2] + a[0][3] * x[3];
		x_prime[1] = a[1][0] * x[0] + a[1][1] * x[1] + a[1][2] * x[2] + a[1][3] * x[3];
		x_prime[2] = a[2][0] * x[0] + a[2][1] * x[1] + a[2][2] * x[2] + a[2][3] * x[3];
		x_prime[3] = a[3][0] * x[0] + a[3][1] * x[1] + a[3][2] * x[2] + a[3][3] * x[3];
		solution_error.i = (real)(x_prime[0] - b[0]);
		solution_error.j = (real)(x_prime[1] - b[1]);
		solution_error.k = (real)(x_prime[2] - b[2]);
		solution_error.l = (real)(x_prime[3] - b[3]);
		match_assert(THIS_FILE, 1727, magnitude4d(&solution_error) < k_real_epsilon);
	}
#endif
	return true;
}

static double nr_pythag(double a, double b)
{
	double absa = abs(a);
	double absb = abs(b);

	if (absa > absb)
	{
		return absa * sqrt(1.0 + SQR(absb / absa));
	}
	else
	{
		return absb == 0.0 ? 0.0 : absb * sqrt(1.0 + SQR(absa / absb));
	}
}

bool singular_value_decomposition(double const *matrix, long row_count, long column_count, double *out_singular_values, double *out_range_basis_matrix, double *out_nullspace_basis_matrix)
{
	double a[k_maximum_svd_rows][k_maximum_svd_columns];
	double v[k_maximum_svd_columns][k_maximum_svd_columns];
	double w[k_maximum_svd_columns];
	long m;
	long n;

	match_assert(THIS_FILE, 1786, matrix);
	match_assert(THIS_FILE, 1787, out_singular_values);
	match_assert(THIS_FILE, 1788, out_range_basis_matrix);
	match_assert(THIS_FILE, 1789, out_nullspace_basis_matrix);

	if (row_count > k_maximum_svd_rows || column_count > k_maximum_svd_columns)
	{
		error(_error_silent, "### ERROR singular_value_decomposition: matrix (%dx%d) exceeds limits (%dx%d)",
			row_count, column_count, k_maximum_svd_rows, k_maximum_svd_columns);
		return false;
	}

#ifdef _XBOX
	csmemset(a, 0xFF, sizeof(a));
#endif
	{
		long row;

		for (row = 0; row < row_count; row++)
		{
			csmemcpy(a[row], &matrix[row * column_count], column_count * sizeof(double));
		}
	}

	m = row_count;
	n = column_count;

	/* Golub-Reinsch, from Numerical Recipes (svdcmp): a becomes u, and a = u * w * transpose(v) */
	{
		bool flag;
		double rv1[k_maximum_svd_rows];
		long i, its, j, jj, k, l, nm;
		double anorm, c, f, g, h, s, scale, x, y, z;

		/* Householder reduction to bidiagonal form */
		g = scale = anorm = 0.0;
		for (i = 0; i < n; i++)
		{
			l = i + 1;
			rv1[i] = scale * g;
			g = s = scale = 0.0;
			if (i < m)
			{
				for (k = i; k < m; k++)
				{
					scale += abs(a[k][i]);
				}
				if (scale)
				{
					for (k = i; k < m; k++)
					{
						a[k][i] /= scale;
						s += a[k][i] * a[k][i];
					}
					f = a[i][i];
					g = -nr_sign(sqrt(s), f);
					h = f * g - s;
					a[i][i] = f - g;
					for (j = l; j < n; j++)
					{
						for (s = 0.0, k = i; k < m; k++)
						{
							s += a[k][i] * a[k][j];
						}
						f = s / h;
						for (k = i; k < m; k++)
						{
							a[k][j] += f * a[k][i];
						}
					}
					for (k = i; k < m; k++)
					{
						a[k][i] *= scale;
					}
				}
			}
			w[i] = scale * g;
			g = s = scale = 0.0;
			if (i < m && i < n - 1)
			{
				for (k = l; k < n; k++)
				{
					scale += abs(a[i][k]);
				}
				if (scale)
				{
					for (k = l; k < n; k++)
					{
						a[i][k] /= scale;
						s += a[i][k] * a[i][k];
					}
					f = a[i][l];
					g = -nr_sign(sqrt(s), f);
					h = f * g - s;
					a[i][l] = f - g;
					for (k = l; k < n; k++)
					{
						rv1[k] = a[i][k] / h;
					}
					for (j = l; j < m; j++)
					{
						for (s = 0.0, k = l; k < n; k++)
						{
							s += a[j][k] * a[i][k];
						}
						for (k = l; k < n; k++)
						{
							a[j][k] += s * rv1[k];
						}
					}
					for (k = l; k < n; k++)
					{
						a[i][k] *= scale;
					}
				}
			}
			anorm = MAX(anorm, abs(w[i]) + abs(rv1[i]));
		}

		/* accumulation of right-hand transformations */
		for (i = n - 1; i >= 0; i--)
		{
			if (i < n - 1)
			{
				if (g)
				{
					for (j = l; j < n; j++)
					{
						v[j][i] = (a[i][j] / a[i][l]) / g;
					}
					for (j = l; j < n; j++)
					{
						for (s = 0.0, k = l; k < n; k++)
						{
							s += a[i][k] * v[k][j];
						}
						for (k = l; k < n; k++)
						{
							v[k][j] += s * v[k][i];
						}
					}
				}
				for (j = l; j < n; j++)
				{
					v[i][j] = v[j][i] = 0.0;
				}
			}
			v[i][i] = 1.0;
			g = rv1[i];
			l = i;
		}

		/* accumulation of left-hand transformations */
		for (i = MIN(m, n) - 1; i >= 0; i--)
		{
			l = i + 1;
			g = w[i];
			for (j = l; j < n; j++)
			{
				a[i][j] = 0.0;
			}
			if (g)
			{
				g = 1.0 / g;
				for (j = l; j < n; j++)
				{
					for (s = 0.0, k = l; k < m; k++)
					{
						s += a[k][i] * a[k][j];
					}
					f = (s / a[i][i]) * g;
					for (k = i; k < m; k++)
					{
						a[k][j] += f * a[k][i];
					}
				}
				for (j = i; j < m; j++)
				{
					a[j][i] *= g;
				}
			}
			else
			{
				for (j = i; j < m; j++)
				{
					a[j][i] = 0.0;
				}
			}
			++a[i][i];
		}

		/* diagonalization of the bidiagonal form */
		for (k = n - 1; k >= 0; k--)
		{
			for (its = 0; its < k_maximum_svd_iterations; its++)
			{
				flag = true;
				for (l = k; l >= 0; l--)
				{
					nm = l - 1;
					if (abs(rv1[l]) + anorm == anorm)
					{
						flag = false;
						break;
					}
					match_assert(THIS_FILE, 1920, nm>=0);
					if (abs(w[nm]) + anorm == anorm)
					{
						break;
					}
				}
				if (flag)
				{
					c = 0.0;
					s = 1.0;
					for (i = l; i <= k; i++)
					{
						f = s * rv1[i];
						rv1[i] = c * rv1[i];
						if (abs(f) + anorm == anorm)
						{
							break;
						}
						g = w[i];
						h = nr_pythag(f, g);
						w[i] = h;
						match_assert(THIS_FILE, 1933, h!=0);
						h = 1.0 / h;
						c = g * h;
						s = -f * h;
						for (j = 0; j < m; j++)
						{
							match_assert(THIS_FILE, 1938, nm>=0);
							y = a[j][nm];
							z = a[j][i];
							a[j][nm] = y * c + z * s;
							a[j][i] = z * c - y * s;
						}
					}
				}
				z = w[k];
				if (l == k)
				{
					/* converged: make the singular value nonnegative */
					if (z < 0.0)
					{
						w[k] = -z;
						for (j = 0; j < n; j++)
						{
							v[j][k] = -v[j][k];
						}
					}
					break;
				}
				if (its == k_maximum_svd_iterations - 1)
				{
					return false;
				}

				/* shift from the bottom 2x2 minor */
				x = w[l];
				nm = k - 1;
				match_assert(THIS_FILE, 1963, nm>=0);
				y = w[nm];
				g = rv1[nm];
				h = rv1[k];
				match_assert(THIS_FILE, 1967, h*y != 0);
				f = ((y - z) * (y + z) + (g - h) * (g + h)) / (2.0 * h * y);
				g = nr_pythag(f, 1.0);
				f = ((x - z) * (x + z) + h * ((y / (f + SIGN(g, f))) - h)) / x;

				/* next QR transformation */
				c = s = 1.0;
				for (j = l; j <= nm; j++)
				{
					i = j + 1;
					g = rv1[i];
					y = w[i];
					h = s * g;
					g = c * g;
					z = nr_pythag(f, h);
					match_assert(THIS_FILE, 1980, z!=0);
					rv1[j] = z;
					c = f / z;
					s = h / z;
					f = x * c + g * s;
					g = g * c - x * s;
					h = y * s;
					y *= c;
					for (jj = 0; jj < n; jj++)
					{
						x = v[jj][j];
						z = v[jj][i];
						v[jj][j] = x * c + z * s;
						v[jj][i] = z * c - x * s;
					}
					z = nr_pythag(f, h);
					w[j] = z;
					if (z)
					{
						z = 1.0 / z;
						c = f * z;
						s = h * z;
					}
					f = c * g + s * y;
					x = c * y - s * g;
					for (jj = 0; jj < m; jj++)
					{
						y = a[jj][j];
						z = a[jj][i];
						a[jj][j] = y * c + z * s;
						a[jj][i] = z * c - y * s;
					}
				}
				rv1[l] = 0.0;
				rv1[k] = f;
				w[k] = x;
			}
		}
	}

	csmemcpy(out_singular_values, w, column_count * sizeof(double));
	{
		long row;

		for (row = 0; row < row_count; row++)
		{
			csmemcpy(&out_range_basis_matrix[row * column_count], a[row], column_count * sizeof(double));
		}
		for (row = 0; row < column_count; row++)
		{
			csmemcpy(&out_nullspace_basis_matrix[row * column_count], v[row], column_count * sizeof(double));
		}
	}

	return true;
}

void matrix4x3_rotation_from_vectors(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up)
{
	matrix->scale = 1.0f;
	matrix->forward = *forward;
	cross_product3d(up, forward, &matrix->left);
	matrix->up = *up;
	set_real_point3d(&matrix->position, 0.0f, 0.0f, 0.0f);
}

void matrix4x3_rotation_between_vectors(real_matrix4x3 *matrix, real_vector3d const *from_vector, real_vector3d const *to_vector)
{
	real_quaternion q;

	match_assert(THIS_FILE, 157, matrix);
	match_assert(THIS_FILE, 158, valid_real_normal3d(from_vector));
	match_assert(THIS_FILE, 159, valid_real_normal3d(to_vector));

	real dot = dot_product3d(from_vector, to_vector);
	dot = CLAMP(dot, -1.0f, 1.0f);

	real cos_half_angle = sqrt((1.0f + dot) * 0.5f);
	real sin_half_angle = sqrt((1.0f - dot) * 0.5f);
	real sin_angle = 2.0f * sin_half_angle * cos_half_angle;

	if (sin_angle != 0.0f)
	{
		cross_product3d(from_vector, to_vector, &q.v);
		scale_vector3d(&q.v, sin_half_angle / sin_angle, &q.v);
		q.w = cos_half_angle;
	}
	else if (dot < 0.0f)
	{
		perpendicular3d(from_vector, &q.v);
		q.w = 0.0f;
	}
	else
	{
		q = *global_identity_quaternion;
	}

	*matrix = *global_identity4x3;
	quaternion_transform_point(&q, (real_point3d const *)&matrix->forward, (real_point3d *)&matrix->forward);
	quaternion_transform_point(&q, (real_point3d const *)&matrix->up, (real_point3d *)&matrix->up);
	quaternion_transform_point(&q, (real_point3d const *)&matrix->left, (real_point3d *)&matrix->left);

	if (!valid_real_vector3d_axes3(&matrix->forward, &matrix->left, &matrix->up))
	{
		normalize3d(&matrix->up);
		cross_product3d(&matrix->up, &matrix->forward, &matrix->left);
		normalize3d(&matrix->left);
		cross_product3d(&matrix->left, &matrix->up, &matrix->forward);
	}
}

void matrix4x3_rotation_from_angles(real_matrix4x3 *matrix, real yaw, real pitch, real roll)
{
	real a = cosine(roll);
	real b = sine(roll);
	real c = cosine(pitch);
	real d = sine(pitch);
	real e = cosine(yaw);
	real f = sine(yaw);
	real ad = a * d;
	real bd = b * d;

	matrix->scale = 1.0f;
	matrix->n[0][0] = c * e;
	matrix->n[0][1] = -bd * e + a * f;
	matrix->n[0][2] = ad * e + b * f;
	matrix->n[1][0] = -c * f;
	matrix->n[1][1] = bd * f + a * e;
	matrix->n[1][2] = -ad * f + b * e;
	matrix->n[2][0] = -d;
	matrix->n[2][1] = -b * c;
	matrix->n[2][2] = a * c;
	matrix->n[3][0] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][2] = 0.0f;
}

void matrix4x3_rotation_to_angles(real_matrix4x3 *matrix, real_euler_angles3d *angles)
{
	real tr_x;
	real tr_y;
	real C;

	angles->pitch = -arcsine(matrix->up.i);
	C = cosine(angles->pitch);

	if (C > 0.0001)
	{
		tr_x = matrix->up.k / C;
		tr_y = -matrix->up.j / C;
		angles->roll = arctangent(tr_y, tr_x);

		tr_x = matrix->forward.i / C;
		tr_y = -matrix->left.i / C;
		angles->yaw = arctangent(tr_y, tr_x);
	}
	else
	{
		angles->roll = 0.0f;

		tr_x = matrix->left.j;
		tr_y = matrix->forward.j;
		angles->yaw = arctangent(tr_y, tr_x);
	}
}

real_quaternion *matrix3x3_rotation_to_quaternion(real_matrix3x3 const *matrix, real_quaternion *quaternion)
{
	real trace = matrix->n[0][0] + matrix->n[1][1] + matrix->n[2][2];

	if (trace > 0.0f)
	{
		quaternion->w = 0.5f * square_root(trace + 1.0f);

		match_assert(THIS_FILE, 356, quaternion->w > k_real_epsilon);

		real s = 0.25f / quaternion->w;

		quaternion->v.i = (matrix->n[1][2] - matrix->n[2][1]) * s;
		quaternion->v.j = (matrix->n[2][0] - matrix->n[0][2]) * s;
		quaternion->v.k = (matrix->n[0][1] - matrix->n[1][0]) * s;
	}
	else
	{
		long i = 0;

		if (matrix->n[1][1] > matrix->n[0][0])
		{
			i = 1;
		}
		if (matrix->n[2][2] > matrix->n[i][i])
		{
			i = 2;
		}

		long j = (i + 1) % 3;
		long k = (i + 2) % 3;

		quaternion->v.n[i] = 0.5f * square_root(matrix->n[i][i] - matrix->n[j][j] - matrix->n[k][k] + 1.0f);

		match_assert(THIS_FILE, 380, quaternion->v.n[i] > k_real_epsilon);

		real s = 0.25f / quaternion->v.n[i];

		quaternion->w = (matrix->n[j][k] - matrix->n[k][j]) * s;
		quaternion->v.n[j] = (matrix->n[j][i] + matrix->n[i][j]) * s;
		quaternion->v.n[k] = (matrix->n[k][i] + matrix->n[i][k]) * s;
	}

	if (quaternion->w < 0.0f)
	{
		quaternion->w = -quaternion->w;
		negate_vector3d(&quaternion->v, &quaternion->v);
	}

	return quaternion;
}
