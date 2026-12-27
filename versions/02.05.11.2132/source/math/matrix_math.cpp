/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\math\\matrix_math.cpp"

enum
{
	k_maximum_svd_rows = 4096,
	k_maximum_svd_columns = 16,
	k_maximum_svd_iterations = 100
};

/* ---------- macros */

#define SIGN(a, b) ((b) >= 0.0f ? ((a) >= 0.0f ? (a) : -(a)) : ((a) >= 0.0f ? -(a) : (a)))

/* ---------- prototypes */

static real nr_pythag(real a, real b);

/* ---------- public code */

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
		real swap;
		real x = -matrix->origin.x;
		real y = -matrix->origin.y;
		real z = -matrix->origin.z;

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

	if (fabs(dot) < 0.99)
	{
		real cos_half_angle = sqrt((1.0f + dot) * 0.5f);
		real sin_half_angle = sqrt((1.0f - dot) * 0.5f);
		real sin_angle = 2.0f * sin_half_angle * cos_half_angle;

		cross_product3d(from_vector, to_vector, &q.v);
		scale_vector3d(&q.v, sin_half_angle / sin_angle, &q.v);
		q.w = cos_half_angle;
	}
	else
	{
		perpendicular3d(from_vector, &q.v);
		q.w = 0.0f;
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
	real C;
	real tr_x;
	real tr_y;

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

void matrix4x3_rotation_from_quaternion(real_matrix4x3 *matrix, real_quaternion const *quaternion)
{
	real n = quaternion->v.i * quaternion->v.i + quaternion->v.j * quaternion->v.j + quaternion->v.k * quaternion->v.k + quaternion->w * quaternion->w;
	real scale = n > k_real_epsilon ? 2.0f / n : 0.0f;
	real xs = scale * quaternion->v.i;
	real ys = scale * quaternion->v.j;
	real zs = scale * quaternion->v.k;
	real wx = xs * quaternion->w;
	real wy = ys * quaternion->w;
	real wz = zs * quaternion->w;
	real xx = xs * quaternion->v.i;
	real xy = ys * quaternion->v.i;
	real xz = zs * quaternion->v.i;
	real yy = ys * quaternion->v.j;
	real yz = zs * quaternion->v.j;
	real zz = zs * quaternion->v.k;

	matrix->forward.i = 1.0f - (yy + zz);
	matrix->left.i = xy - wz;
	matrix->up.i = xz + wy;
	matrix->forward.j = xy + wz;
	matrix->left.j = 1.0f - (xx + zz);
	matrix->up.j = yz - wx;
	matrix->forward.k = xz - wy;
	matrix->left.k = yz + wx;
	matrix->up.k = 1.0f - (xx + yy);
	matrix->origin.x = 0.0f;
	matrix->origin.y = 0.0f;
	matrix->origin.z = 0.0f;
	matrix->scale = 1.0f;
}

void matrix4x3_rotation_to_quaternion(real_matrix4x3 const *matrix, real_quaternion *quaternion)
{
	real trace = matrix->n[0][0] + matrix->n[1][1] + matrix->n[2][2];

	if (trace > 0.0f)
	{
		quaternion->w = 0.5f * square_root(trace + 1.0f);

		match_assert(THIS_FILE, 344, quaternion->w > _real_epsilon);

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

		match_assert(THIS_FILE, 368, quaternion->v.n[i] > _real_epsilon);

		real s = 0.25f / quaternion->v.n[i];

		quaternion->w = (matrix->n[k][j] - matrix->n[j][k]) * s;
		quaternion->v.n[j] = (matrix->n[j][i] + matrix->n[i][j]) * s;
		quaternion->v.n[k] = (matrix->n[k][i] + matrix->n[i][k]) * s;
	}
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

void matrix4x3_from_orientation(real_matrix4x3 *matrix, real_orientation const *orientation)
{
	matrix4x3_rotation_from_quaternion(matrix, &orientation->rotation);
	matrix->origin = orientation->translation;
	matrix->scale = orientation->scale;
}

void matrix4x3_to_orientation(real_matrix4x3 const *matrix, real_orientation *orientation)
{
	matrix4x3_rotation_to_quaternion(matrix, &orientation->rotation);
	orientation->translation = matrix->origin;
	orientation->scale = matrix->scale;
}

void matrix4x3_from_plane(real_matrix4x3 *matrix, real_plane3d const *plane)
{
	real_point3d origin;
	real_vector3d forward;

	match_assert(THIS_FILE, 434, valid_real_plane3d(plane));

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
	real_quaternion displacement_rotation_quaternion;
	real angle;
	real_matrix4x3 displacement_rotation_matrix;
	real_matrix4x3 b_inverse;

	matrix4x3_inverse(b, &b_inverse);
	matrix4x3_multiply(a, &b_inverse, &displacement_rotation_matrix);
	matrix4x3_rotation_to_quaternion(&displacement_rotation_matrix, &displacement_rotation_quaternion);
	displacement_rotation_quaternion.w = -displacement_rotation_quaternion.w;
	quaternion_to_angle_and_vector(&displacement_rotation_quaternion, &angle, rotation);
	scale_vector3d(rotation, angle, rotation);

	return rotation;
}

real_point3d *matrix4x3_transform_point(real_matrix4x3 const *matrix, real_point3d const *point, real_point3d *result)
{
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

real_plane3d *matrix4x3_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result)
{
	matrix4x3_transform_normal(matrix, &plane->n, &result->n);
	result->d = matrix->scale * plane->d + dot_product3d((real_vector3d const *)&matrix->position, &result->n);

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

real_plane3d *matrix4x3_inverse_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result)
{
	if (matrix->scale != 0.0f)
	{
		result->d = plane->d - dot_product3d((real_vector3d const *)&matrix->position, &plane->n);

		if (matrix->scale != 1.0f)
		{
			result->d /= matrix->scale;
		}
	}
	else
	{
		result->d = 0.0f;
	}

	matrix4x3_inverse_transform_vector(matrix, &plane->n, &result->n);

	return result;
}

void matrix4x3_transform_points(real_matrix4x3 const *matrix, long point_count, real_point3d const *const points, real_point3d *const results)
{
	for (long point_index = 0; point_index < point_count; point_index++)
	{
		matrix4x3_transform_point(matrix, &points[point_index], &results[point_index]);
	}
}

void matrix4x3_inverse_transform_points(real_matrix4x3 const *matrix, long point_count, real_point3d const *const points, real_point3d *const results)
{
	for (long point_index = 0; point_index < point_count; point_index++)
	{
		matrix4x3_inverse_transform_point(matrix, &points[point_index], &results[point_index]);
	}
}

void matrix4x3_multiply(real_matrix4x3 const *a, real_matrix4x3 const *b, real_matrix4x3 *result)
{
#ifdef _XBOX
	real const *An = a->n[0];
	real const *Bn = b->n[0];
	real *Rn = result->n[0];
	real const *Ascl = &a->scale;

	__asm
	{
		mov ecx, An
		mov edx, Bn
		mov eax, Rn

		movss xmm2, [ecx + 0x20]
		movhps xmm2, [ecx + 0x18]
		movss xmm3, [edx]
		movss xmm4, [edx + 0x4]
		movss xmm0, [ecx]
		movhps xmm0, [ecx + 0x4]
		shufps xmm2, xmm2, 0x36
		shufps xmm3, xmm3, 0x0
		movss xmm1, [ecx + 0xc]
		movhps xmm1, [ecx + 0x10]
		shufps xmm4, xmm4, 0x0
		mulps xmm3, xmm0
		movss xmm5, [edx + 0x8]
		movss xmm6, [edx + 0xc]
		mulps xmm4, xmm1
		shufps xmm5, xmm5, 0x0
		mulps xmm5, xmm2
		shufps xmm6, xmm6, 0x0
		mulps xmm6, xmm0
		addps xmm3, xmm4
		movss xmm7, [edx + 0x10]
		movss xmm4, [edx + 0x1c]
		shufps xmm7, xmm7, 0x0
		addps xmm3, xmm5
		mulps xmm7, xmm1
		shufps xmm4, xmm4, 0x0
		movss xmm5, [edx + 0x14]
		shufps xmm5, xmm5, 0x0
		mulps xmm4, xmm1
		mulps xmm5, xmm2
		addps xmm6, xmm7
		movss xmm7, [edx + 0x18]
		movss [eax], xmm3
		movhps [eax + 0x4], xmm3
		addps xmm6, xmm5
		shufps xmm7, xmm7, 0x0
		movss xmm5, [edx + 0x20]
		mulps xmm7, xmm0
		shufps xmm5, xmm5, 0x0
		movss [eax + 0xc], xmm6
		mulps xmm5, xmm2
		addps xmm7, xmm4
		movhps [eax + 0x10], xmm6
		addps xmm7, xmm5
		shufps xmm7, xmm7, 0x8f
		movhps [eax + 0x18], xmm7
		movss [eax + 0x20], xmm7

		movss xmm3, [edx + 0x24]
		movss xmm4, [edx + 0x28]
		movss xmm5, [edx + 0x2c]
		shufps xmm3, xmm3, 0x0
		shufps xmm4, xmm4, 0x0
		shufps xmm5, xmm5, 0x0
		mulps xmm3, xmm0
		mulps xmm4, xmm1
		mulps xmm5, xmm2
		movss xmm6, [ecx + 0x24]
		addps xmm3, xmm4
		movhps xmm6, [ecx + 0x28]
		addps xmm3, xmm5
		mov ecx, Ascl
		movss xmm5, [ecx]
		shufps xmm5, xmm5, 0x0
		mulps xmm3, xmm5
		addps xmm3, xmm6
		movss [eax + 0x24], xmm3
		movhps [eax + 0x28], xmm3
	}

	result->scale = a->scale * b->scale;
#else
	real_matrix4x3 copy;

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

	result->forward.i = a->forward.i * b->forward.i + a->left.i * b->forward.j + a->up.i * b->forward.k;
	result->forward.j = a->forward.j * b->forward.i + a->left.j * b->forward.j + a->up.j * b->forward.k;
	result->forward.k = a->forward.k * b->forward.i + a->left.k * b->forward.j + a->up.k * b->forward.k;
	result->left.i = a->forward.i * b->left.i + a->left.i * b->left.j + a->up.i * b->left.k;
	result->left.j = a->forward.j * b->left.i + a->left.j * b->left.j + a->up.j * b->left.k;
	result->left.k = a->forward.k * b->left.i + a->left.k * b->left.j + a->up.k * b->left.k;
	result->up.i = a->forward.i * b->up.i + a->left.i * b->up.j + a->up.i * b->up.k;
	result->up.j = a->forward.j * b->up.i + a->left.j * b->up.j + a->up.j * b->up.k;
	result->up.k = a->forward.k * b->up.i + a->left.k * b->up.j + a->up.k * b->up.k;
	result->position.x = a->scale * (a->forward.i * b->position.x + a->left.i * b->position.y + a->up.i * b->position.z) + a->position.x;
	result->position.y = a->scale * (a->forward.j * b->position.x + a->left.j * b->position.y + a->up.j * b->position.z) + a->position.y;
	result->position.z = a->scale * (a->forward.k * b->position.x + a->left.k * b->position.y + a->up.k * b->position.z) + a->position.z;
	result->scale = a->scale * b->scale;
#endif
}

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
		short i;
		short j;

		match_assert_valid_real(THIS_FILE, 885, determinant);

		real oodeterminant = 1.0f / determinant;

		match_assert_valid_real(THIS_FILE, 891, oodeterminant);

		for (i = 0; i < 3; i++)
		{
			for (j = 0; j < 3; j++)
			{
				short i1 = i < 2 ? i + 1 : 0;
				short i2 = i > 0 ? i - 1 : 2;
				short j1 = j < 2 ? j + 1 : 0;
				short j2 = j > 0 ? j - 1 : 2;

				result->n[j][i] = (matrix->n[i1][j1] * matrix->n[i2][j2] - matrix->n[i1][j2] * matrix->n[i2][j1]) * oodeterminant;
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

real_quaternion *matrix3x3_rotation_to_quaternion(real_matrix3x3 const *matrix, real_quaternion *quaternion)
{
	real trace = matrix->n[0][0] + matrix->n[1][1] + matrix->n[2][2];
	short i = 0;
	real factor;

	if (matrix->n[1][1] > matrix->n[0][0])
	{
		i = 1;
	}
	if (matrix->n[2][2] > matrix->n[i][i])
	{
		i = 2;
	}
	if (trace > matrix->n[i][i])
	{
		i = NONE;
	}

	switch (i)
	{
	case NONE:
		quaternion->w = 0.5 * square_root(trace + 1.0f);
		break;
	case 0:
		quaternion->v.i = 0.5f * square_root(matrix->n[0][0] - matrix->n[1][1] - matrix->n[2][2] + 1.0f);
		quaternion->w = (matrix->n[1][2] - matrix->n[2][1]) / (4.0f * quaternion->v.i);
		break;
	case 1:
		quaternion->v.j = -0.5f * square_root(-matrix->n[0][0] + matrix->n[1][1] - matrix->n[2][2] + 1.0f);
		quaternion->w = (matrix->n[2][0] - matrix->n[0][2]) / (4.0f * quaternion->v.j);
		break;
	case 2:
		quaternion->v.k = 0.5f * square_root(-matrix->n[0][0] - matrix->n[1][1] + matrix->n[2][2] + 1.0f);
		quaternion->w = (matrix->n[0][1] - matrix->n[1][0]) / (4.0f * quaternion->v.k);
		break;
	default:
		match_assert(THIS_FILE, 1088, false);
	}

	factor = 0.25f / quaternion->w;

	if (i != 0)
	{
		quaternion->v.i = (matrix->n[1][2] - matrix->n[2][1]) * factor;
	}
	if (i != 1)
	{
		quaternion->v.j = (matrix->n[2][0] - matrix->n[0][2]) * factor;
	}
	if (i != 2)
	{
		quaternion->v.k = (matrix->n[0][1] - matrix->n[1][0]) * factor;
	}

	return quaternion;
}

bool linear_equation_solve_3x3(real_matrix3x3 const *a, real_vector3d const *b, real_vector3d *x)
{
	long row_index;
	long x_pivot;
	long y_pivot;
	long reduce_indices[2];
	real x_pivot_row[4];
	real y_pivot_row[3];
	real final_row[2];
	real reduced_rows[2][3];

	if (fabs(a->n[1][0]) > fabs(a->n[2][0]))
	{
		if (fabs(a->n[0][0]) > fabs(a->n[1][0]))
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
		if (fabs(a->n[0][0]) > fabs(a->n[2][0]))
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
	if (fabs(a->n[x_pivot][0]) < _real_epsilon)
	{
		return false;
	}
	x_pivot_row[0] = a->n[x_pivot][0];
	x_pivot_row[1] = a->n[x_pivot][1] / x_pivot_row[0];
	x_pivot_row[2] = a->n[x_pivot][2] / x_pivot_row[0];
	x_pivot_row[3] = b->n[x_pivot] / x_pivot_row[0];
	for (row_index = 0; row_index < 2; row_index++)
	{
		long row = reduce_indices[row_index];
		real multiplier = -a->n[row][0];
		reduced_rows[row_index][0] = a->n[row][1] + multiplier * x_pivot_row[1];
		reduced_rows[row_index][1] = a->n[row][2] + multiplier * x_pivot_row[2];
		reduced_rows[row_index][2] = b->n[row] + multiplier * x_pivot_row[3];
	}
	y_pivot = fabs(reduced_rows[1][0]) > fabs(reduced_rows[0][0]);
	if (fabs(reduced_rows[y_pivot][0]) < _real_epsilon)
	{
		return false;
	}
	y_pivot_row[0] = reduced_rows[y_pivot][0];
	y_pivot_row[1] = reduced_rows[y_pivot][1] / y_pivot_row[0];
	y_pivot_row[2] = reduced_rows[y_pivot][2] / y_pivot_row[0];
	{
		real multiplier = -reduced_rows[y_pivot == 0][0];
		final_row[0] = reduced_rows[y_pivot == 0][1] + multiplier * y_pivot_row[1];
		final_row[1] = reduced_rows[y_pivot == 0][2] + multiplier * y_pivot_row[2];
	}
	if (fabs(final_row[0]) < _real_epsilon)
	{
		return false;
	}
	x->n[2] = final_row[1] / final_row[0];
	x->n[1] = y_pivot_row[2] - y_pivot_row[1] * x->n[2];
	x->n[0] = x_pivot_row[3] - x_pivot_row[2] * x->n[2] - x_pivot_row[1] * x->n[1];
#ifdef _XBOX
	{
		real_vector3d x_prime;
		real_vector3d error;

		matrix3x3_transform_vector(a, x, &x_prime);
		subtract_vectors3d(&x_prime, b, &error);
		match_assert(THIS_FILE, 1217, magnitude3d(&error) < _real_epsilon);
	}
#endif

	return true;
}

bool linear_equation_solve_4x4(real const a[4][4], real_vector4d const *b, real_vector4d *x)
{
	long row_index;
	long x_pivot;
	long y_pivot;
	long z_pivot;
	real x_pivot_row[5];
	real y_pivot_row[4];
	real z_pivot_row[3];
	real final_row[2];
	long y_reduced_indices[3];
	long z_reduced_indices[2];
	real y_reduced_rows[3][4];
	real z_reduced_rows[2][3];

	{
		real pivot_magnitude = 0.0;
		x_pivot = NONE;
		for (row_index = 0; row_index < 4; row_index++)
		{
			real magnitude = fabs(a[row_index][0]);
			if (magnitude > pivot_magnitude)
			{
				pivot_magnitude = magnitude;
				x_pivot = row_index;
			}
		}
		if (pivot_magnitude < _real_epsilon)
		{
			return false;
		}
	}
	for (row_index = 0; row_index < 3; row_index++)
	{
		y_reduced_indices[row_index] = (x_pivot + row_index + 1) % 4;
	}
	x_pivot_row[0] = a[x_pivot][0];
	x_pivot_row[1] = a[x_pivot][1] / x_pivot_row[0];
	x_pivot_row[2] = a[x_pivot][2] / x_pivot_row[0];
	x_pivot_row[3] = a[x_pivot][3] / x_pivot_row[0];
	x_pivot_row[4] = b->n[x_pivot] / x_pivot_row[0];
	for (row_index = 0; row_index < 3; row_index++)
	{
		long row = y_reduced_indices[row_index];
		real multiplier = -a[row][0];
		y_reduced_rows[row_index][0] = a[row][1] + multiplier * x_pivot_row[1];
		y_reduced_rows[row_index][1] = a[row][2] + multiplier * x_pivot_row[2];
		y_reduced_rows[row_index][2] = a[row][3] + multiplier * x_pivot_row[3];
		y_reduced_rows[row_index][3] = b->n[row] + multiplier * x_pivot_row[4];
	}
	{
		real pivot_magnitude = 0.0;
		y_pivot = NONE;
		for (row_index = 0; row_index < 3; row_index++)
		{
			real magnitude = fabs(y_reduced_rows[row_index][0]);
			if (magnitude > pivot_magnitude)
			{
				pivot_magnitude = magnitude;
				y_pivot = row_index;
			}
		}
		if (pivot_magnitude < _real_epsilon)
		{
			return false;
		}
	}
	for (row_index = 0; row_index < 2; row_index++)
	{
		z_reduced_indices[row_index] = (y_pivot + row_index + 1) % 3;
	}
	y_pivot_row[0] = y_reduced_rows[y_pivot][0];
	y_pivot_row[1] = y_reduced_rows[y_pivot][1] / y_pivot_row[0];
	y_pivot_row[2] = y_reduced_rows[y_pivot][2] / y_pivot_row[0];
	y_pivot_row[3] = y_reduced_rows[y_pivot][3] / y_pivot_row[0];
	for (row_index = 0; row_index < 2; row_index++)
	{
		long row = z_reduced_indices[row_index];
		real multiplier = -y_reduced_rows[row][0];
		z_reduced_rows[row_index][0] = y_reduced_rows[row][1] + multiplier * y_pivot_row[1];
		z_reduced_rows[row_index][1] = y_reduced_rows[row][2] + multiplier * y_pivot_row[2];
		z_reduced_rows[row_index][2] = y_reduced_rows[row][3] + multiplier * y_pivot_row[3];
	}
	z_pivot = fabs(z_reduced_rows[1][0]) > fabs(z_reduced_rows[0][0]);
	if (fabs(z_reduced_rows[z_pivot][0]) < _real_epsilon)
	{
		return false;
	}
	z_pivot_row[0] = z_reduced_rows[z_pivot][0];
	z_pivot_row[1] = z_reduced_rows[z_pivot][1] / z_pivot_row[0];
	z_pivot_row[2] = z_reduced_rows[z_pivot][2] / z_pivot_row[0];
	{
		real multiplier = -z_reduced_rows[z_pivot == 0][0];
		final_row[0] = z_reduced_rows[z_pivot == 0][1] + multiplier * z_pivot_row[1];
		final_row[1] = z_reduced_rows[z_pivot == 0][2] + multiplier * z_pivot_row[2];
	}
	if (fabs(final_row[0]) < _real_epsilon)
	{
		return false;
	}
	x->n[3] = final_row[1] / final_row[0];
	x->n[2] = z_pivot_row[2] - z_pivot_row[1] * x->n[3];
	x->n[1] = y_pivot_row[3] - y_pivot_row[2] * x->n[3] - y_pivot_row[1] * x->n[2];
	x->n[0] = x_pivot_row[4] - x_pivot_row[3] * x->n[3] - x_pivot_row[2] * x->n[2] - x_pivot_row[1] * x->n[1];
#ifdef _XBOX
	{
		real_vector4d x_prime;
		real_vector4d error;

		x_prime.n[0] = a[0][0] * x->n[0] + a[0][1] * x->n[1] + a[0][2] * x->n[2] + a[0][3] * x->n[3];
		x_prime.n[1] = a[1][0] * x->n[0] + a[1][1] * x->n[1] + a[1][2] * x->n[2] + a[1][3] * x->n[3];
		x_prime.n[2] = a[2][0] * x->n[0] + a[2][1] * x->n[1] + a[2][2] * x->n[2] + a[2][3] * x->n[3];
		x_prime.n[3] = a[3][0] * x->n[0] + a[3][1] * x->n[1] + a[3][2] * x->n[2] + a[3][3] * x->n[3];
		subtract_vectors4d(&x_prime, b, &error);
		match_assert(THIS_FILE, 1390, magnitude4d(&error) < _real_epsilon);
	}
#endif

	return true;
}

bool singular_value_decomposition(real const *matrix, long row_count, long column_count, real *out_singular_values, real *out_range_basis_matrix, real *out_nullspace_basis_matrix)
{
	real a[k_maximum_svd_rows][k_maximum_svd_columns];
	real v[k_maximum_svd_columns][k_maximum_svd_columns];
	real w[k_maximum_svd_columns];
	long m;
	long n;

	match_assert(THIS_FILE, 1441, matrix);
	match_assert(THIS_FILE, 1442, out_singular_values);
	match_assert(THIS_FILE, 1443, out_range_basis_matrix);
	match_assert(THIS_FILE, 1444, out_nullspace_basis_matrix);

	if (row_count > k_maximum_svd_rows || column_count > k_maximum_svd_columns)
	{
		error(_error_silent, "### ERROR singular_value_decomposition: matrix (%dx%d) exceeds limits (%dx%d)",
			row_count, column_count, k_maximum_svd_rows, k_maximum_svd_columns);
		return false;
	}

	csmemset(a, 0, sizeof(a));
	{
		long row;

		for (row = 0; row < row_count; row++)
		{
			csmemcpy(a[row], &matrix[row * column_count], column_count * sizeof(real));
		}
	}

	m = row_count;
	n = column_count;

	/* Golub-Reinsch, from Numerical Recipes (svdcmp): a becomes u, and a = u * w * transpose(v) */
	{
		bool flag;
		long i, its, j, jj, k, l, nm;
		real anorm, c, f, g, h, s, scale, x, y, z;
		real rv1[k_maximum_svd_rows];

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
					scale += fabs(a[k][i]);
				}
				if (scale != 0.0)
				{
					for (k = i; k < m; k++)
					{
						a[k][i] /= scale;
						s += a[k][i] * a[k][i];
					}
					f = a[i][i];
					g = -SIGN(sqrt(s), f);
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
					scale += fabs(a[i][k]);
				}
				if (scale != 0.0)
				{
					for (k = l; k < n; k++)
					{
						a[i][k] /= scale;
						s += a[i][k] * a[i][k];
					}
					f = a[i][l];
					g = -SIGN(sqrt(s), f);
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
			anorm = MAX(anorm, fabs(w[i]) + fabs(rv1[i]));
		}

		/* accumulation of right-hand transformations */
		for (i = n - 1; i >= 0; i--)
		{
			if (i < n - 1)
			{
				if (g != 0.0)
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
			if (g != 0.0)
			{
				g = (real)(1.0 / g);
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
					if ((real)(fabs(rv1[l]) + anorm) == anorm)
					{
						flag = false;
						break;
					}
					if ((real)(fabs(w[nm]) + anorm) == anorm)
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
						if ((real)(fabs(f) + anorm) == anorm)
						{
							break;
						}
						g = w[i];
						h = nr_pythag(f, g);
						w[i] = h;
						h = 1.0 / h;
						c = g * h;
						s = -f * h;
						for (j = 0; j < m; j++)
						{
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
				y = w[nm];
				g = rv1[nm];
				h = rv1[k];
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

	csmemcpy(out_singular_values, w, column_count * sizeof(real));
	{
		long row;

		for (row = 0; row < row_count; row++)
		{
			csmemcpy(&out_range_basis_matrix[row * column_count], a[row], column_count * sizeof(real));
		}
		for (row = 0; row < column_count; row++)
		{
			csmemcpy(&out_nullspace_basis_matrix[row * column_count], v[row], column_count * sizeof(real));
		}
	}

	return true;
}


/* ---------- private code */

static real nr_pythag(real a, real b)
{
	real absa = fabs(a);
	real absb = fabs(b);

	if (absa > absb)
	{
		return absa * sqrt(1.0 + SQR(absb / absa));
	}
	else
	{
		return absb == 0.0 ? 0.0 : absb * sqrt(1.0 + SQR(absa / absb));
	}
}
