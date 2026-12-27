/* ---------- headers */

#include "cseries/cseries.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\math\\real_math.cpp"

static long const k_vertices_per_cube_count = 8;
static long const k_edges_per_cube_count = 12;
static long const k_vertices_per_quadrilateral_count = 4;

/* ---------- globals */

static real_orientation const private_identity_orientation =
{
	{ { 0.0f, 0.0f, 0.0f }, 1.0f },
	{ 0.0f, 0.0f, 0.0f },
	1.0f
};

static real_matrix4x3 const private_identity4x3 =
{
	1.0f,
	{
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 1.0f,
		0.0f, 0.0f, 0.0f
	}
};

static real_matrix4x3 const private_negative_identity4x3 =
{
	1.0f,
	{
		-1.0f, 0.0f, 0.0f,
		0.0f, -1.0f, 0.0f,
		0.0f, 0.0f, -1.0f,
		0.0f, 0.0f, 0.0f
	}
};

static real_rectangle3d const private_null_rectangle =
{
	REAL_MAX, REAL_MIN,
	REAL_MAX, REAL_MIN,
	REAL_MAX, REAL_MIN
};

static real_rectangle3d const private_zero_rectangle =
{
	0.0f, 0.0f,
	0.0f, 0.0f,
	0.0f, 0.0f
};

short const global_projection3d_mappings[3][2][2] =
{
	{ { _z, _y }, { _y, _z } }, // _x
	{ { _x, _z }, { _z, _x } }, // _y
	{ { _y, _x }, { _x, _y } }  // _z
};

real_point2d const *global_origin2d = (real_point2d const *)&private_identity4x3.up;
real_point2d const *global_x_axis2d = (real_point2d const *)&private_identity4x3.forward;
real_point2d const *global_y_axis2d = (real_point2d const *)&private_identity4x3.left;
real_point2d const *global_negative_x_axis2d = (real_point2d const *)&private_negative_identity4x3.forward;
real_point2d const *global_negative_y_axis2d = (real_point2d const *)&private_negative_identity4x3.left;

real_vector2d const *global_zero_vector2d = (real_vector2d const *)&private_identity4x3.up;
real_vector2d const *global_forward2d = (real_vector2d const *)&private_identity4x3.forward;
real_vector2d const *global_left2d = (real_vector2d const *)&private_identity4x3.left;
real_vector2d const *global_backward2d = (real_vector2d const *)&private_negative_identity4x3.forward;
real_vector2d const *global_right2d = (real_vector2d const *)&private_negative_identity4x3.left;

real_point3d const *global_origin3d = &private_identity4x3.position;
real_point3d const *global_x_axis3d = (real_point3d const *)&private_identity4x3.forward;
real_point3d const *global_y_axis3d = (real_point3d const *)&private_identity4x3.left;
real_point3d const *global_z_axis3d = (real_point3d const *)&private_identity4x3.up;
real_point3d const *global_negative_x_axis3d = (real_point3d const *)&private_negative_identity4x3.forward;
real_point3d const *global_negative_y_axis3d = (real_point3d const *)&private_negative_identity4x3.left;
real_point3d const *global_negative_z_axis3d = (real_point3d const *)&private_negative_identity4x3.up;

real_vector3d const *global_zero_vector3d = (real_vector3d const *)&private_identity4x3.position;
real_vector3d const *global_forward3d = &private_identity4x3.forward;
real_vector3d const *global_left3d = &private_identity4x3.left;
real_vector3d const *global_up3d = &private_identity4x3.up;
real_vector3d const *global_backward3d = &private_negative_identity4x3.forward;
real_vector3d const *global_right3d = &private_negative_identity4x3.left;
real_vector3d const *global_down3d = &private_negative_identity4x3.up;

real_euler_angles2d const *global_zero_angles2d = (real_euler_angles2d const *)&private_identity4x3.up;
real_euler_angles3d const *global_zero_angles3d = (real_euler_angles3d const *)&private_identity4x3.up;

real_quaternion const *global_identity_quaternion = &private_identity_orientation.rotation;
real_matrix4x3 const *global_identity4x3 = &private_identity4x3;
real_matrix4x3 const *global_negative_identity4x3 = &private_negative_identity4x3;
real_orientation const *global_identity_orientation = &private_identity_orientation;

real_rectangle2d const *global_null_rectangle2d = (real_rectangle2d const *)&private_null_rectangle;
real_rectangle3d const *global_null_rectangle3d = &private_null_rectangle;
real_rectangle2d const *global_zero_rectangle2d = (real_rectangle2d const *)&private_zero_rectangle;
real_rectangle3d const *global_zero_rectangle3d = &private_zero_rectangle;

/* ---------- public code */

void real_math_initialize(void)
{
	real_math_reset_precision();
	random_math_initialize();
	periodic_functions_initialize();
}

void real_math_dispose(void)
{
	random_math_dispose();
	periodic_functions_dispose();
}

void real_math_reset_precision(void)
{
	unsigned long control_word = _CW_DEFAULT;

#if defined(_XBOX) && defined(DEBUG)
	control_word &= ~(_EM_INVALID | _EM_ZERODIVIDE | _EM_OVERFLOW);
#endif
	_control87(control_word, 0xFFFFF);

#if defined(_XBOX) && defined(DEBUG)
	__asm fwait
#endif
}

real signed_angle_between_vectors2d(real_vector2d const *a, real_vector2d const *b)
{
	real dot_product = dot_product2d(a, b);
	real result = arccosine(PIN(dot_product, -1.0f, 1.0f));

	if (cross_product2d(a, b) < 0.0f)
	{
		result = -result;
	}

	return result;
}

real angle_between_vectors2d(real_vector2d const *a, real_vector2d const *b)
{
	real angle = 0.0f;
	real aa_bb = (a->i * a->i + a->j * a->j) * (b->i * b->i + b->j * b->j);

	if (aa_bb != 0.0f)
	{
		real ab = a->i * b->i + a->j * b->j;
		real c = 2.0f * ab * ab / aa_bb - 1.0f;

		angle = arccosine(PIN(c, -1.0f, 1.0f)) * 0.5f;

		if (ab < 0.0f)
		{
			angle = _pi - angle;
		}
	}

	return angle;
}

real angle_between_vectors3d(real_vector3d const *a, real_vector3d const *b)
{
	real angle = 0.0f;
	real aa_bb = (a->i * a->i + a->j * a->j + a->k * a->k) * (b->i * b->i + b->j * b->j + b->k * b->k);

	if (aa_bb != 0.0f)
	{
		real ab = a->i * b->i + a->j * b->j + a->k * b->k;
		real c = 2.0f * ab * ab / aa_bb - 1.0f;

		angle = arccosine(PIN(c, -1.0f, 1.0f)) * 0.5f;

		if (ab < 0.0f)
		{
			angle = _pi - angle;
		}
	}

	return angle;
}

real angle_between_normals3d(real_vector3d const *a, real_vector3d const *b)
{
	real result;

	if (*(long const *)&a->i == *(long const *)&b->i
		&& *(long const *)&a->j == *(long const *)&b->j
		&& *(long const *)&a->k == *(long const *)&b->k)
	{
		result = 0.0f;
	}
	else
	{
		result = arccosine(PIN(dot_product3d(a, b), -1.0f, 1.0f));
	}

	return result;
}

real_vector2d *perpendicular2d(real_vector2d const *a, real_vector2d *result)
{
	result->i = -a->j;
	result->j = a->i;
	return result;
}

real_vector3d *perpendicular3d(real_vector3d const *a, real_vector3d *result)
{
	real i = fabs(a->i);
	real j = fabs(a->j);
	real k = fabs(a->k);

	if (i <= j && i <= k)
	{
		result->i = 0.0f;
		result->j = a->k;
		result->k = -a->j;
	}
	else if (j <= k)
	{
		result->i = -a->k;
		result->j = 0.0f;
		result->k = a->i;
	}
	else
	{
		result->i = a->j;
		result->j = -a->i;
		result->k = 0.0f;
	}

	return result;
}

real_vector4d *perpendicular4d(real_vector4d const *a, real_vector4d *result)
{
	result->i = a->k;
	result->j = a->l;
	result->k = -a->i;
	result->l = -a->j;
	return result;
}

void yaw_vectors(real_vector3d *forward, real_vector3d const *up, real sine, real cosine)
{
	real_vector3d cross;

	cross_product3d(up, forward, &cross);

	forward->i = cosine * forward->i + sine * cross.i;
	forward->j = cosine * forward->j + sine * cross.j;
	forward->k = cosine * forward->k + sine * cross.k;
}

void pitch_vectors(real_vector3d *forward, real_vector3d *up, real sine, real cosine)
{
	real_vector3d backward;

	negate_vector3d(forward, &backward);

	forward->i = cosine * forward->i + sine * up->i;
	forward->j = cosine * forward->j + sine * up->j;
	forward->k = cosine * forward->k + sine * up->k;

	up->i = cosine * up->i + sine * backward.i;
	up->j = cosine * up->j + sine * backward.j;
	up->k = cosine * up->k + sine * backward.k;
}

real_vector3d *rotate_vector_about_axis(real_vector3d *v, real_vector3d const *n, real sine, real cosine)
{
	real one_minus_cosine_times_v_dot_n = (1.0f - cosine) * (v->i * n->i + v->j * n->j + v->k * n->k);

	real v_cross_n_i = v->j * n->k - v->k * n->j;
	real v_cross_n_j = v->k * n->i - v->i * n->k;
	real v_cross_n_k = v->i * n->j - v->j * n->i;

	v->i = cosine * v->i + one_minus_cosine_times_v_dot_n * n->i - sine * v_cross_n_i;
	v->j = cosine * v->j + one_minus_cosine_times_v_dot_n * n->j - sine * v_cross_n_j;
	v->k = cosine * v->k + one_minus_cosine_times_v_dot_n * n->k - sine * v_cross_n_k;

	return v;
}

void approximate_normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
{
	real one_minus_t = 1.0f - t;
	result->i = one_minus_t * a->i + t * b->i;
	result->j = one_minus_t * a->j + t * b->j;
	result->k = one_minus_t * a->k + t * b->k;
	approximate_normalize3d(result);
}

void fast_normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
{
	real one_minus_t = 1.0f - t;
	result->i = one_minus_t * a->i + t * b->i;
	result->j = one_minus_t * a->j + t * b->j;
	result->k = one_minus_t * a->k + t * b->k;
	fast_normalize3d(result);
}

void normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
{
	real_vector3d c;
	real angle = angle_between_vectors3d(a, b);
	if (t <= 0.5f)
	{
		angle = angle * t;
		cross_product3d(a, b, &c);
		*result = *a;
	}
	else
	{
		angle = angle * (1.0f - t);
		cross_product3d(b, a, &c);
		*result = *b;
	}

	if (normalize3d(&c) != 0.0f)
	{
		rotate_vector_about_axis(result, &c, sine(angle), cosine(angle));
	}
}

void vectors_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
{
	real one_minus_t = 1.0f - t;
	result->i = one_minus_t * a->i + t * b->i;
	result->j = one_minus_t * a->j + t * b->j;
	result->k = one_minus_t * a->k + t * b->k;
}

void points_interpolate(real_point3d const *a, real_point3d const *b, real t, real_point3d *result)
{
	real one_minus_t = 1.0f - t;
	result->x = one_minus_t * a->x + t * b->x;
	result->y = one_minus_t * a->y + t * b->y;
	result->z = one_minus_t * a->z + t * b->z;
}

void scalars_interpolate(real a, real b, real t, real *result)
{
	*result = (1.0f - t) * a + t * b;
}

void scalars_interpolate_and_clamp_0_to_1(real a, real b, real t, real *result)
{
	*result = PIN((1.0f - t) * a + t * b, 0.0f, 1.0f);
}

bool pin_normal_to_cone3d(real_vector3d const *normal, real_vector3d const *direction, real sine, real cosine, real_vector3d *result)
{
	bool pinned;

	match_assert_valid_real_normal3d(THIS_FILE, 554, normal);
	match_assert_valid_real_normal3d(THIS_FILE, 555, direction);

	if (dot_product3d(normal, direction) >= cosine)
	{
		*result = *normal;
		pinned = false;
	}
	else
	{
		real_vector3d axis;

		cross_product3d(direction, normal, &axis);

		if (normalize3d(&axis) == 0.0f)
		{
			perpendicular3d(direction, &axis);
			normalize3d(&axis);
		}

		*result = *direction;
		rotate_vector_about_axis(result, &axis, sine, cosine);
		pinned = true;
	}

	match_assert_valid_real_normal3d(THIS_FILE, 579, result);

	return pinned;
}

real_vector3d *reflect_vector3d(real_vector3d const *incident, real_vector3d const *normal, real_vector3d *reflection)
{
	real incident_dot_normal = dot_product3d(incident, normal);
	real twice_incident_dot_normal = incident_dot_normal + incident_dot_normal;

	reflection->i = incident->i - twice_incident_dot_normal * normal->i;
	reflection->j = incident->j - twice_incident_dot_normal * normal->j;
	reflection->k = incident->k - twice_incident_dot_normal * normal->k;

	return reflection;
}

real_vector3d *refract_vector3d(real_vector3d const *incident, real_vector3d const *normal, real coefficient_of_refraction, real_vector3d *refraction)
{
	real refraction_scale;

	real incident_magnitude = magnitude3d(incident);
	real one_over_incident_magnitude = 1.0f / incident_magnitude;

	real sine_incident = cross_product_magnitude3d(incident, normal) * one_over_incident_magnitude;
	real cosine_incident = dot_product3d(incident, normal) * one_over_incident_magnitude;
	real sine_refraction = coefficient_of_refraction * sine_incident;
	real cosine_refraction = square_root(1.0f - sine_refraction * sine_refraction);

	real delta = (sine_incident * cosine_refraction + cosine_incident * sine_refraction) / sine_refraction;

	refraction->i = delta * normal->i + incident->i;
	refraction->j = delta * normal->j + incident->j;
	refraction->k = delta * normal->k + incident->k;

	refraction_scale = incident_magnitude / magnitude3d(refraction);

	refraction->i *= refraction_scale;
	refraction->j *= refraction_scale;
	refraction->k *= refraction_scale;

	return refraction;
}

void component_vectors_from_normal3d(real_vector3d const *vector, real_vector3d const *normal, real_vector3d *parallel, real_vector3d *perpendicular)
{
	real_vector3d storage;
	real vn = vector->i * normal->i + vector->j * normal->j + vector->k * normal->k;

	if (parallel == NULL)
	{
		parallel = &storage;
	}

	parallel->i = vn * normal->i;
	parallel->j = vn * normal->j;
	parallel->k = vn * normal->k;

	if (perpendicular != NULL)
	{
		perpendicular->i = vector->i - parallel->i;
		perpendicular->j = vector->j - parallel->j;
		perpendicular->k = vector->k - parallel->k;
	}
}

void component_vectors_from_direction3d(real_vector3d const *vector, real_vector3d const *direction, real_vector3d *parallel, real_vector3d *perpendicular)
{
	real dd = direction->i * direction->i + direction->j * direction->j + direction->k * direction->k;

	if (dd != 0.0f)
	{
		real vd_dd = (vector->i * direction->i + vector->j * direction->j + vector->k * direction->k) / dd;

		parallel->i = vd_dd * direction->i;
		parallel->j = vd_dd * direction->j;
		parallel->k = vd_dd * direction->k;
		perpendicular->i = vector->i - parallel->i;
		perpendicular->j = vector->j - parallel->j;
		perpendicular->k = vector->k - parallel->k;
	}
	else
	{
		parallel->i = 0.0f;
		parallel->j = 0.0f;
		parallel->k = 0.0f;
		*perpendicular = *vector;
	}
}

void quaternions_dot(real_quaternion const *q0, real_quaternion const *q1, real *result)
{
	*result = q0->v.i * q1->v.i + q0->v.j * q1->v.j + q0->v.k * q1->v.k + q0->w * q1->w;
}

void quaternion_inverse(real_quaternion *q)
{
	q->w = q->w * -1.0f;
}

void quaternion_normalize(real_quaternion *q)
{
	real magnitude_squared = q->v.i * q->v.i + q->v.j * q->v.j + q->v.k * q->v.k + q->w * q->w;

	if (magnitude_squared > 0.0f)
	{
		real one_over_magnitude = reciprocal_square_root(magnitude_squared);

		q->v.i *= one_over_magnitude;
		q->v.j *= one_over_magnitude;
		q->v.k *= one_over_magnitude;
		q->w *= one_over_magnitude;
	}
	else
	{
		q->v.i = 0.0f;
		q->v.j = 0.0f;
		q->v.k = 0.0f;
		q->w = 1.0f;
	}
}

void approximate_quaternion_normalize(real_quaternion *q)
{
	real magnitude_squared = q->v.i * q->v.i + q->v.j * q->v.j + q->v.k * q->v.k + q->w * q->w;

	if (magnitude_squared > 0.0f)
	{
		real one_over_magnitude = approximate_reciprocal_square_root(magnitude_squared);

		q->v.i *= one_over_magnitude;
		q->v.j *= one_over_magnitude;
		q->v.k *= one_over_magnitude;
		q->w *= one_over_magnitude;
	}
	else
	{
		q->v.i = 0.0f;
		q->v.j = 0.0f;
		q->v.k = 0.0f;
		q->w = 1.0f;
	}
}

void quaternion_from_angle_and_vector(real_quaternion *q, real a, real_vector3d const *v)
{
	real half_angle = 0.5f * a;
	real sine_half_angle = sine(half_angle);

	q->w = cosine(half_angle);
	q->v.i = sine_half_angle * v->i;
	q->v.j = sine_half_angle * v->j;
	q->v.k = sine_half_angle * v->k;
}

void quaternion_from_unit_vectors(real_quaternion *q, real_vector3d const *a, real_vector3d const *b)
{
	real scale = sqrt(2.0f * (1.0f + dot_product3d(a, b)));

	if (scale >= 0.01)
	{
		cross_product3d(a, b, &q->v);
		scale_vector3d(&q->v, 1.0f / scale, &q->v);
		q->w = scale / 2.0f;
	}
	else
	{
		perpendicular3d(a, &q->v);
		q->w = 0.0f;
	}
}

void quaternion_to_angle_and_vector(real_quaternion const *q, real *a, real_vector3d *v)
{
	*v = q->v;
	*a = 2.0f * arctangent(normalize3d(v), q->w);
	if (*a > _pi)
	{
		negate_vector3d(v, v);
		*a = 2.0f * _pi - *a;
	}
}

void quaternions_multiply(real_quaternion const *q0, real_quaternion const *q1, real_quaternion *result)
{
	real_quaternion temporary;
	if (q0 == result)
	{
		temporary = *q0;
		q0 = &temporary;
	}
	if (q1 == result)
	{
		temporary = *q1;
		q1 = &temporary;
	}

	result->v.i = q0->w * q1->v.i + q0->v.i * q1->w + q0->v.j * q1->v.k - q0->v.k * q1->v.j;
	result->v.j = q0->w * q1->v.j + q0->v.j * q1->w + q0->v.k * q1->v.i - q0->v.i * q1->v.k;
	result->v.k = q0->w * q1->v.k + q0->v.k * q1->w + q0->v.i * q1->v.j - q0->v.j * q1->v.i;
	result->w = q0->w * q1->w - q0->v.i * q1->v.i - q0->v.j * q1->v.j - q0->v.k * q1->v.k;
}

void quaternions_interpolate(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result)
{
	real v = 1.0f - t;
	real dot = q0->v.i * q1->v.i + q0->v.j * q1->v.j + q0->v.k * q1->v.k + q0->w * q1->w;

	if (dot < 0.0f)
	{
		t = -t;
	}

	result->v.i = v * q0->v.i + t * q1->v.i;
	result->v.j = v * q0->v.j + t * q1->v.j;
	result->v.k = v * q0->v.k + t * q1->v.k;
	result->w = v * q0->w + t * q1->w;
}

void quaternions_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result)
{
	quaternions_interpolate(q0, q1, t, result);
	quaternion_normalize(result);
}

void approximate_quaternions_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result)
{
	quaternions_interpolate(q0, q1, t, result);
	approximate_quaternion_normalize(result);
}

void quaternions_slerp_interpolate(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result)
{
	real v = 1.0f - t;
	real dot = q0->v.i * q1->v.i + q0->v.j * q1->v.j + q0->v.k * q1->v.k + q0->w * q1->w;

	if (dot > 1.0f)
	{
		dot = 1.0f;
	}
	if (dot < -1.0f)
	{
		dot = -1.0f;
	}

	real theta = acos(dot);
	real divisor = sin(theta);
	if (!realcmp(divisor, 0.0f))
	{
		divisor = 1.0f / divisor;
		t = sin(t * theta) * divisor;
		v = sin(v * theta) * divisor;
		/* an original bug: for the short way round theta must come from -dot too; as it is, the rotation does not advance evenly with t */
		if (dot < 0.0f)
		{
			t = -t;
		}
	}
	else
	{
		t = PIN((real)real_to_long_round(t), 0.0f, 1.0f);
		v = 1.0f - t;
	}

	result->v.i = v * q0->v.i + t * q1->v.i;
	result->v.j = v * q0->v.j + t * q1->v.j;
	result->v.k = v * q0->v.k + t * q1->v.k;
	result->w = v * q0->w + t * q1->w;
}

void quaternions_slerp_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result)
{
	quaternions_slerp_interpolate(q0, q1, t, result);
	quaternion_normalize(result);
}

void quaternion_transform_point(real_quaternion const *q, real_point3d const *p, real_point3d *result)
{
	real w_squared = q->w * q->w;
	real two_w_squared_minus_one = w_squared + w_squared - 1.0f;
	real v_dot_p = q->v.i * p->x + q->v.j * p->y + q->v.k * p->z;
	real two_v_dot_p = v_dot_p + v_dot_p;
	real two_w = q->w + q->w;
	real v_cross_r_i = q->v.j * p->z - q->v.k * p->y;
	real v_cross_r_j = q->v.k * p->x - q->v.i * p->z;
	real v_cross_r_k = q->v.i * p->y - q->v.j * p->x;

	result->x = two_w_squared_minus_one * p->x + two_v_dot_p * q->v.i + two_w * v_cross_r_i;
	result->y = two_w_squared_minus_one * p->y + two_v_dot_p * q->v.j + two_w * v_cross_r_j;
	result->z = two_w_squared_minus_one * p->z + two_v_dot_p * q->v.k + two_w * v_cross_r_k;
}

void orientations_interpolate(real_orientation const *a, real_orientation const *b, real t, real_orientation *result)
{
	quaternions_interpolate(&a->rotation, &b->rotation, t, &result->rotation);
	quaternion_normalize(&result->rotation);

	result->translation.x = a->translation.x * (1.0f - t) + b->translation.x * t;
	result->translation.y = a->translation.y * (1.0f - t) + b->translation.y * t;
	result->translation.z = a->translation.z * (1.0f - t) + b->translation.z * t;
	result->scale = a->scale * (1.0f - t) + b->scale * t;
}

void orientations_multiply(real_orientation const *a, real_orientation const *b, real_orientation *result)
{
	quaternions_multiply(&a->rotation, &b->rotation, &result->rotation);
	quaternion_transform_point(&a->rotation, &b->translation, &result->translation);

	if (1.0f != a->scale)
	{
		scale_vector3d((real_vector3d const *)&result->translation, a->scale, (real_vector3d *)&result->translation);
		result->scale = a->scale * b->scale;
	}
	else
	{
		result->scale = b->scale;
	}

	add_vectors3d((real_vector3d const *)&a->translation, (real_vector3d const *)&result->translation, (real_vector3d *)&result->translation);
}

void orientation_inverse(real_orientation const *a, real_orientation *result)
{
	result->rotation = a->rotation;
	result->rotation.w *= -1.0f;
	quaternion_transform_point(&result->rotation, &a->translation, &result->translation);

	if (1.0f != a->scale)
	{
		scale_vector3d((real_vector3d const *)&result->translation, 1.0f / a->scale, (real_vector3d *)&result->translation);
		result->scale = 1.0f / a->scale;
	}
	else
	{
		result->scale = 1.0f;
	}

	result->translation.x *= -1.0f;
	result->translation.y *= -1.0f;
	result->translation.z *= -1.0f;
}

real_euler_angles2d *euler_angles2d_from_vector3d(real_euler_angles2d *angles, real_vector3d const *vector)
{
	angles->yaw = arctangent(vector->j, vector->i);
	angles->pitch = arctangent(vector->k, square_root(vector->i * vector->i + vector->j * vector->j));
	return angles;
}

void vectors3d_from_euler_angles3d(real_vector3d *forward, real_vector3d *up, real_euler_angles3d const *angles)
{
	real_matrix4x3 matrix;
	real_point3d dummy;

	match_assert(THIS_FILE, 1047, forward);
	match_assert(THIS_FILE, 1048, up);
	match_assert(THIS_FILE, 1049, angles);

	matrix4x3_rotation_from_angles(&matrix, angles->yaw, angles->pitch, angles->roll);
	matrix4x3_to_point_and_vectors(&matrix, &dummy, forward, up);
}

real_vector3d *vector3d_from_euler_angles2d(real_vector3d *vector, real_euler_angles2d const *angles)
{
	real cosine_pitch = cosine(angles->pitch);
	vector->i = cosine(angles->yaw) * cosine_pitch;
	vector->j = sine(angles->yaw) * cosine_pitch;
	vector->k = sine(angles->pitch);
	return vector;
}

real_vector3d *vector3d_from_angle(real_vector3d *vector, real angle)
{
	set_real_vector3d(vector, cosine(angle), sine(angle), 0.0f);

	return vector;
}

bool point_in_pill2d(real_point2d const *point, real_point2d const *base, real_vector2d const *height, real width)
{
	real_vector2d v;
	real t;

	vector_from_points2d(base, point, &v);
	t = dot_product2d(&v, height) / magnitude_squared2d(height);
	point_from_line2d((real_point2d const *)&v, height, -PIN(t, 0.0f, 1.0f), (real_point2d *)&v);

	return magnitude_squared2d(&v) <= width * width;
}

real point_to_line_distance_squared3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height)
{
	real t;
	real distance_squared;
	real_vector3d v;

	if (magnitude_squared3d(height) > _real_epsilon)
	{
		match_assert(THIS_FILE, 1108, magnitude_squared3d(height) > 0.f);

		vector_from_points3d(base, point, &v);
		t = dot_product3d(&v, height) / magnitude_squared3d(height);
		point_from_line3d((real_point3d const *)&v, height, -PIN(t, 0.0f, 1.0f), (real_point3d *)&v);
		distance_squared = magnitude_squared3d(&v);
	}
	else
	{
		distance_squared = distance_squared3d(point, base);
	}

	return distance_squared;
}

real vector_to_line_distance_squared3d(real_point3d const *point, real_vector3d const *vector, real_point3d const *base, real_vector3d const *height)
{
	real t0;
	real t1;
	real_point3d p1;
	real nn;
	real_point3d p0;
	real_vector3d n;
	real_vector3d v;

	vector_from_points3d(point, base, &v);
	cross_product3d(vector, height, &n);
	nn = magnitude_squared3d(&n);

	if (!realcmp(nn, 0.0f))
	{
		bool pin_t0 = false;
		bool pin_t1 = false;

		scale_vector3d(&n, 1.0f / nn, &n);
		t0 = triple_product3d(&v, height, &n);
		t1 = triple_product3d(&v, vector, &n);

		pin_t0 = t0 < 0.0f || t0 > 1.0f;
		pin_t1 = t1 < 0.0f || t1 > 1.0f;

		if (pin_t0 || pin_t1)
		{
			real d0 = REAL_MAX;
			real d1 = REAL_MAX;

			if (pin_t0)
			{
				point_from_line3d(point, vector, t0 < 0.0f ? 0.0f : 1.0f, &p0);
				d0 = point_to_line_distance_squared3d(&p0, base, height);
			}

			if (pin_t1)
			{
				point_from_line3d(base, height, t1 < 0.0f ? 0.0f : 1.0f, &p1);
				d1 = point_to_line_distance_squared3d(&p1, point, vector);
			}

			match_assert(THIS_FILE, 1169, (d0 < REAL_MAX) || (d1 < REAL_MAX));

			return MIN(d0, d1);
		}
	}
	else
	{
		real vh = dot_product3d(vector, height);

		{
			real vv = magnitude_squared3d(vector);
			if (vv > _real_epsilon)
			{
				real oovv = 1.0f / vv;
				real tmin = dot_product3d(&v, vector) * oovv;
				real tmax = tmin + vh * oovv;

				t0 = (PIN(tmin, 0.0f, 1.0f) + PIN(tmax, 0.0f, 1.0f)) * 0.5f;
			}
			else
			{
				t0 = 0.0f;
			}
		}

		{
			real hh = magnitude_squared3d(height);
			if (hh > _real_epsilon)
			{
				real oohh = 1.0f / hh;
				real tmin = -dot_product3d(&v, height) * oohh;
				real tmax = tmin + vh * oohh;

				t1 = (PIN(tmin, 0.0f, 1.0f) + PIN(tmax, 0.0f, 1.0f)) * 0.5f;
			}
			else
			{
				t1 = 0.0f;
			}
		}
	}

	match_assert(THIS_FILE, 1213, (t0 >= 0.0f) && (t0 <= 1.0f));
	match_assert(THIS_FILE, 1214, (t1 >= 0.0f) && (t1 <= 1.0f));

	point_from_line3d(point, vector, t0, &p0);
	point_from_line3d(base, height, t1, &p1);

	return distance_squared3d(&p0, &p1);
}

bool sphere_test_vector3d(real_point3d const *center, real radius, real_point3d const *point, real_vector3d const *vector, real *t, real_vector3d *normal)
{
	real_vector3d x;
	vector_from_points3d(center, point, &x);

	real xv = dot_product3d(&x, vector);
	if (xv < 0.0f)
	{
		real xx = magnitude_squared3d(&x);
		real xx_rr = xx - radius * radius;

		if (xx_rr <= 0.0f)
		{
			*t = 0.0f;
			scale_vector3d(&x, reciprocal_square_root(xx), normal);
			return true;
		}
		else
		{
			real vv = magnitude_squared3d(vector);
			real d = xv * xv - vv * xx_rr;

			if (d >= 0.0f)
			{
				real n = -(square_root(d) + xv);

				if (n <= vv)
				{
					*t = n / vv;
					fast_normalize3d((real_vector3d *)point_from_line3d((real_point3d const *)&x, vector, *t, (real_point3d *)normal));
					return true;
				}
			}
		}
	}

	return false;
}

bool pill_test_vector3d(real_point3d const *base, real height, real width, real_point3d const *point, real_vector3d const *vector, real *t_reference, real_vector3d *normal)
{
	real t;
	real xv;
	bool hit = false;
	real xx_rr;
	real_vector2d x;

	vector_from_points2d((real_point2d const *)base, (real_point2d const *)point, &x);
	xv = dot_product2d(&x, (real_vector2d const *)vector);
	xx_rr = magnitude_squared2d(&x) - width * width;

	if (xx_rr <= 0.0f)
	{
		t = 0.0f;
		hit = true;
	}
	else
	{
		real vv = magnitude_squared2d((real_vector2d const *)vector);
		real d = xv * xv - vv * xx_rr;
		if (d >= 0.0f)
		{
			real n = -(square_root(d) + xv);
			if (n <= vv)
			{
				t = n / vv;
				hit = true;
			}
		}
	}

	if (hit)
	{
		/* An original bug: this should be divided by the height only once. */
		real u = ((point->z - base->z) + vector->k * t) / (height * height);
		if (u < 0.0f)
		{
			hit = sphere_test_vector3d(base, width, point, vector, t_reference, normal);
		}
		else if (u > 1.0f)
		{
			real_point3d p;
			set_real_point3d(&p, base->x, base->y, base->z + height);
			hit = sphere_test_vector3d(&p, width, point, vector, t_reference, normal);
		}
		else if (xv < 0.0f)
		{
			*t_reference = t;
			normal->i = vector->i * t + x.i;
			normal->j = vector->j * t + x.j;
			fast_normalize2d((real_vector2d *)normal);
			normal->k = 0.0f;
		}
		else
		{
			hit = false;
		}

		if (hit && dot_product3d(vector, normal) > 0.0f)
		{
			hit = false;
		}
	}

	return hit;
}

bool fast_vector_intersects_sphere(real_point3d const *point, real_vector3d const *vector, real_point3d const *center, real radius)
{
	real_point3d p;
	p.x = point->x - center->x;
	p.y = point->y - center->y;
	p.z = point->z - center->z;

	real c = p.x * p.x + p.y * p.y + p.z * p.z - radius * radius;
	if (c < 0.0f)
	{
		return true;
	}
	else
	{
		real_vector3d v = *vector;
		real b_over_2 = p.x * v.i + p.y * v.j + p.z * v.k;
		if (b_over_2 >= 0.0f)
		{
			return false;
		}
		else
		{
			real a = v.i * v.i + v.j * v.j + v.k * v.k;
			real disc_over_4 = b_over_2 * b_over_2 - a * c;
			if (disc_over_4 <= 0.0f)
			{
				return false;
			}
			else
			{
				real neg_a_minus_b_over_2 = -a - b_over_2;
				if (neg_a_minus_b_over_2 < 0.0f)
				{
					return true;
				}

				return neg_a_minus_b_over_2 * neg_a_minus_b_over_2 < disc_over_4;
			}
		}
	}
}

real fast_vector_intersection_with_sphere(real_point3d const *point, real_vector3d const *vector, real_point3d const *center, real radius)
{
	real_point3d p;
	p.x = point->x - center->x;
	p.y = point->y - center->y;
	p.z = point->z - center->z;

	real c = p.x * p.x + p.y * p.y + p.z * p.z - radius * radius;
	if (c < 0.0f)
	{
		return 0.0f;
	}
	else
	{
		real_vector3d v = *vector;
		real b_over_2 = p.x * v.i + p.y * v.j + p.z * v.k;
		if (b_over_2 >= 0.0f)
		{
			return REAL_MAX;
		}
		else
		{
			real a = v.i * v.i + v.j * v.j + v.k * v.k;
			real disc_over_4 = b_over_2 * b_over_2 - a * c;
			if (disc_over_4 <= 0.0f)
			{
				return REAL_MAX;
			}
			else
			{
				real t = (-b_over_2 - square_root(disc_over_4)) / a;
				return t;
			}
		}
	}
}

bool point_in_rectangle2d(real_point2d const *point, real_rectangle2d const *bounds)
{
	return point->n[0] >= bounds->n[0] && point->n[0] <= bounds->n[1]
		&& point->n[1] >= bounds->n[2] && point->n[1] <= bounds->n[3];
}

bool point_in_rectangle3d(real_point3d const *point, real_rectangle3d const *bounds)
{
	return point->n[0] >= bounds->n[0] && point->n[0] <= bounds->n[1]
		&& point->n[1] >= bounds->n[2] && point->n[1] <= bounds->n[3]
		&& point->n[2] >= bounds->n[4] && point->n[2] <= bounds->n[5];
}

bool point_in_triangle2d(real_point2d const *point, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2, real *s, real *t)
{
	real_vector2d u;
	real_vector2d p;

	vector_from_points2d(p0, p1, &u);
	vector_from_points2d(p0, point, &p);

	{
		real up = cross_product2d(&u, &p);

		if (up >= 0.0f)
		{
			real_vector2d v;
			vector_from_points2d(p0, p2, &v);

			real pv = cross_product2d(&p, &v);
			if (pv >= 0.0f)
			{
				real uv = cross_product2d(&u, &v);
				if (up + pv <= uv && uv != 0.0f)
				{
					real oouv = 1.0f / uv;
					*s = pv * oouv;
					*t = up * oouv;
					return true;
				}
			}
		}
	}

	return false;
}

bool point_in_triangle3d(real_point3d const *point, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real *s, real *t)
{
	real_vector3d x;
	real_vector3d e0;
	real_vector3d e1;
	real_vector3d n;

	vector_from_points3d(p0, point, &x);
	vector_from_points3d(p0, p1, &e0);
	vector_from_points3d(p0, p2, &e1);
	cross_product3d(&e0, &e1, &n);

	real dot = dot_product3d(&x, &n);
	if (dot * dot < magnitude_squared3d(&n) * _real_epsilon)
	{
		short projection_axis = projection_from_vector3d(&n);
		bool projection_sign = projection_sign_from_vector3d(&n, projection_axis);
		real_vector2d u;
		real_vector2d p;

		project_point3d((real_point3d const *)&e0, projection_axis, projection_sign, (real_point2d *)&u);
		project_point3d((real_point3d const *)&x, projection_axis, projection_sign, (real_point2d *)&p);

		{
			real up = cross_product2d(&u, &p);

			if (up >= 0.0f)
			{
				real_vector2d v2;
				project_point3d((real_point3d const *)&e1, projection_axis, projection_sign, (real_point2d *)&v2);

				real pv = cross_product2d(&p, &v2);
				if (pv >= 0.0f)
				{
					real uv = cross_product2d(&u, &v2);
					if (up + pv <= uv)
					{
						real oouv = 1.0f / uv;
						*s = pv * oouv;
						*t = up * oouv;
						return true;
					}
				}
			}
		}
	}

	return false;
}

bool point_in_cone2d(real_point2d const *point, real_point2d const *base, real_vector2d const *direction, real distance, real cosine)
{
	match_assert(THIS_FILE, 1599, cosine>=0.0f);

	real_vector2d v;
	vector_from_points2d(base, point, &v);

	real vd = dot_product2d(&v, direction);

	if (vd >= 0.0f && vd <= distance)
	{
		real vv = magnitude_squared2d(&v);

		if (vd * vd >= vv * cosine * cosine)
		{
			return true;
		}
	}

	return false;
}

bool point_in_cone3d(real_point3d const *point, real_point3d const *base, real_vector3d const *direction, real distance, real cosine)
{
	match_assert(THIS_FILE, 1628, cosine>=0.0f);

	real_vector3d v;
	vector_from_points3d(base, point, &v);

	real vd = dot_product3d(&v, direction);

	if (vd >= 0.0f && vd <= distance)
	{
		real vv = magnitude_squared3d(&v);

		if (vd * vd >= vv * cosine * cosine)
		{
			return true;
		}
	}

	return false;
}

bool point_in_sector2d(real_point2d const *point, real_point2d const *base, real_vector2d const *direction, real distance, real cosine)
{
	match_assert(THIS_FILE, 1657, cosine>=0.0f);

	real_vector2d v;
	vector_from_points2d(base, point, &v);

	real vv = magnitude_squared2d(&v);

	if (vv <= distance * distance)
	{
		real vd = dot_product2d(&v, direction);

		if (vd >= 0.0f && vd * vd >= vv * cosine * cosine)
		{
			return true;
		}
	}

	return false;
}

bool point_in_sector3d(real_point3d const *point, real_point3d const *base, real_vector3d const *direction, real distance, real cosine)
{
	match_assert(THIS_FILE, 1686, cosine>=0.0f);

	real_vector3d v;
	vector_from_points3d(base, point, &v);

	real vv = magnitude_squared3d(&v);

	if (vv <= distance * distance)
	{
		real vd = dot_product3d(&v, direction);

		if (vd >= 0.0f && vd * vd >= vv * cosine * cosine)
		{
			return true;
		}
	}

	return false;
}

bool vector_intersects_pill2d(real_point2d const *point, real_vector2d const *vector, real_point2d const *base, real_vector2d const *height, real width)
{
	real_vector2d v;
	real n;
	real t0;
	real t1;
	real_point2d p0;
	real_point2d p1;

	vector_from_points2d(point, base, &v);
	n = cross_product2d(vector, height);

	if (!realcmp(n, 0.0f))
	{
		real oon = 1.0f / n;
		t0 = cross_product2d(&v, height) * oon;
		t1 = cross_product2d(&v, vector) * oon;

		bool pin_t0 = t0 < 0.0f || t0 > 1.0f;
		bool pin_t1 = t1 < 0.0f || t1 > 1.0f;

		if (!pin_t0 && !pin_t1)
		{
			return true;
		}

		if (pin_t0)
		{
			point_from_line2d(point, vector, t0 < 0.0f ? 0.0f : 1.0f, &p0);
		}

		if (pin_t1)
		{
			point_from_line2d(base, height, t1 < 0.0f ? 0.0f : 1.0f, &p1);
		}

		return (pin_t0 && point_in_pill2d(&p0, base, height, width))
			|| (pin_t1 && point_in_pill2d(&p1, point, vector, width));
	}
	else
	{
		real vh = dot_product2d(vector, height);

		{
			real vv = magnitude_squared2d(vector);

			if (vv > _real_epsilon)
			{
				real oovv = 1.0f / vv;
				real tmin = dot_product2d(&v, vector) * oovv;
				real tmax = vh * oovv + tmin;

				t0 = (PIN(tmin, 0.0f, 1.0f) + PIN(tmax, 0.0f, 1.0f)) * 0.5f;
			}
			else
			{
				t0 = 0.0f;
			}
		}

		{
			real hh = magnitude_squared2d(height);

			if (hh > _real_epsilon)
			{
				real oohh = 1.0f / hh;
				real tmin = -dot_product2d(&v, height) * oohh;
				real tmax = vh * oohh + tmin;

				t1 = (PIN(tmin, 0.0f, 1.0f) + PIN(tmax, 0.0f, 1.0f)) * 0.5f;
			}
			else
			{
				t1 = 0.0f;
			}
		}

		point_from_line2d(point, vector, t0, &p0);
		point_from_line2d(base, height, t1, &p1);

		return distance_squared2d(&p0, &p1) <= width * width;
	}
}

bool vector_intersects_pill3d(real_point3d const *point, real_vector3d const *vector, real_point3d const *base, real_vector3d const *height, real width)
{
	real_vector3d v;
	real_vector3d n;
	real nn;
	real t0;
	real t1;
	real_point3d p0;
	real_point3d p1;

	vector_from_points3d(point, base, &v);
	cross_product3d(vector, height, &n);
	nn = magnitude_squared3d(&n);

	if (!realcmp(nn, 0.0f))
	{
		bool pin_t0 = false;
		bool pin_t1 = false;

		scale_vector3d(&n, 1.0f / nn, &n);
		t0 = triple_product3d(&v, height, &n);
		t1 = triple_product3d(&v, vector, &n);
		pin_t0 = t0 < 0.0f || t0 > 1.0f;
		pin_t1 = t1 < 0.0f || t1 > 1.0f;

		if (pin_t0 || pin_t1)
		{
			if (pin_t0)
			{
				point_from_line3d(point, vector, t0 < 0.0f ? 0.0f : 1.0f, &p0);
			}

			if (pin_t1)
			{
				point_from_line3d(base, height, t1 < 0.0f ? 0.0f : 1.0f, &p1);
			}

			return (pin_t0 && fast_vector_intersects_sphere(base, height, &p0, width))
				|| (pin_t1 && fast_vector_intersects_sphere(point, vector, &p1, width));
		}
	}
	else
	{
		real vh = dot_product3d(vector, height);

		{
			real vv = magnitude_squared3d(vector);

			if (vv > _real_epsilon)
			{
				real oovv = 1.0f / vv;
				real tmin = dot_product3d(&v, vector) * oovv;
				real tmax = vh * oovv + tmin;

				t0 = (PIN(tmin, 0.0f, 1.0f) + PIN(tmax, 0.0f, 1.0f)) * 0.5f;
			}
			else
			{
				t0 = 0.0f;
			}
		}

		{
			real hh = magnitude_squared3d(height);

			if (hh > _real_epsilon)
			{
				real oohh = 1.0f / hh;
				real tmin = -dot_product3d(&v, height) * oohh;
				real tmax = vh * oohh + tmin;

				t1 = (PIN(tmin, 0.0f, 1.0f) + PIN(tmax, 0.0f, 1.0f)) * 0.5f;
			}
			else
			{
				t1 = 0.0f;
			}
		}
	}

	point_from_line3d(point, vector, t0, &p0);
	point_from_line3d(base, height, t1, &p1);

	return distance_squared3d(&p0, &p1) <= width * width;
}

bool vector_intersects_rectangle2d(real_point2d const *point, real_vector2d const *vector, real_rectangle2d const *bounds)
{
	real t_in = REAL_MIN;
	real t_out = REAL_MAX;

	if (!realcmp(vector->i, 0.0f))
	{
		real ooi = 1.0f / vector->i;
		real t0 = (bounds->x0 - point->x) * ooi;
		real t1 = (bounds->x1 - point->x) * ooi;

		if (vector->i > 0.0f)
		{
			if (t_in < t0)
			{
				t_in = t0;
			}

			if (t_out > t1)
			{
				t_out = t1;
			}
		}
		else
		{
			if (t_in < t1)
			{
				t_in = t1;
			}

			if (t_out > t0)
			{
				t_out = t0;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (point->x < bounds->x0 || point->x > bounds->x1)
	{
		return false;
	}

	if (!realcmp(vector->j, 0.0f))
	{
		real ooj = 1.0f / vector->j;
		real t0 = (bounds->y0 - point->y) * ooj;
		real t1 = (bounds->y1 - point->y) * ooj;

		if (vector->j > 0.0f)
		{
			if (t_in < t0)
			{
				t_in = t0;
			}

			if (t_out > t1)
			{
				t_out = t1;
			}
		}
		else
		{
			if (t_in < t1)
			{
				t_in = t1;
			}

			if (t_out > t0)
			{
				t_out = t0;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (point->y < bounds->y0 || point->y > bounds->y1)
	{
		return false;
	}

	return t_out >= 0.0f && t_in <= 1.0f;
}

bool vector_intersects_rectangle3d(real_point3d const *point, real_vector3d const *vector, real_rectangle3d const *bounds)
{
	real t_in = REAL_MIN;
	real t_out = REAL_MAX;

	if (!realcmp(vector->i, 0.0f))
	{
		real ooi = 1.0f / vector->i;
		real t0 = (bounds->x0 - point->x) * ooi;
		real t1 = (bounds->x1 - point->x) * ooi;

		if (vector->i > 0.0f)
		{
			if (t_in < t0)
			{
				t_in = t0;
			}

			if (t_out > t1)
			{
				t_out = t1;
			}
		}
		else
		{
			if (t_in < t1)
			{
				t_in = t1;
			}

			if (t_out > t0)
			{
				t_out = t0;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (point->x < bounds->x0 || point->x > bounds->x1)
	{
		return false;
	}

	if (!realcmp(vector->j, 0.0f))
	{
		real ooj = 1.0f / vector->j;
		real t0 = (bounds->y0 - point->y) * ooj;
		real t1 = (bounds->y1 - point->y) * ooj;

		if (vector->j > 0.0f)
		{
			if (t_in < t0)
			{
				t_in = t0;
			}

			if (t_out > t1)
			{
				t_out = t1;
			}
		}
		else
		{
			if (t_in < t1)
			{
				t_in = t1;
			}

			if (t_out > t0)
			{
				t_out = t0;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (point->y < bounds->y0 || point->y > bounds->y1)
	{
		return false;
	}

	if (!realcmp(vector->k, 0.0f))
	{
		real ook = 1.0f / vector->k;
		real t0 = (bounds->z0 - point->z) * ook;
		real t1 = (bounds->z1 - point->z) * ook;

		if (vector->k > 0.0f)
		{
			if (t_in < t0)
			{
				t_in = t0;
			}

			if (t_out > t1)
			{
				t_out = t1;
			}
		}
		else
		{
			if (t_in < t1)
			{
				t_in = t1;
			}

			if (t_out > t0)
			{
				t_out = t0;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (point->z < bounds->z0 || point->z > bounds->z1)
	{
		return false;
	}

	return t_out >= 0.0f && t_in <= 1.0f;
}

bool vector_intersects_triangle2d(real_point2d const *point, real_vector2d const *vector, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2)
{
	real_vector2d v;
	real_vector2d e;
	real x;
	real c;
	real t_in = 0.0f;
	real t_out = 1.0f;

	vector_from_points2d(p0, point, &v);
	vector_from_points2d(p0, p1, &e);
	x = cross_product2d(&v, &e);
	c = cross_product2d(&e, vector);

	if (!realcmp(c, 0.0f))
	{
		real t = x / c;

		if (c > 0.0f)
		{
			if (t_in < t)
			{
				t_in = t;
			}
		}
		else
		{
			if (t_out > t)
			{
				t_out = t;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (x > 0.0f)
	{
		return false;
	}

	vector_from_points2d(p1, point, &v);
	vector_from_points2d(p1, p2, &e);
	x = cross_product2d(&v, &e);
	c = cross_product2d(&e, vector);

	if (!realcmp(c, 0.0f))
	{
		real t = x / c;

		if (c > 0.0f)
		{
			if (t_in < t)
			{
				t_in = t;
			}
		}
		else
		{
			if (t_out > t)
			{
				t_out = t;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (x > 0.0f)
	{
		return false;
	}

	vector_from_points2d(p2, point, &v);
	vector_from_points2d(p2, p0, &e);
	x = cross_product2d(&v, &e);
	c = cross_product2d(&e, vector);

	if (!realcmp(c, 0.0f))
	{
		real t = x / c;

		if (c > 0.0f)
		{
			if (t_in < t)
			{
				t_in = t;
			}
		}
		else
		{
			if (t_out > t)
			{
				t_out = t;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (x > 0.0f)
	{
		return false;
	}

	return true;
}

bool vector_intersects_triangle3d(real_point3d const *point, real_vector3d const *vector, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real *t_reference, real *u_reference, real *v_reference)
{
	real_vector3d e0;
	real_vector3d e1;
	real_vector3d n;
	real d;
	bool hit = false;

	vector_from_points3d(p0, p1, &e0);
	vector_from_points3d(p0, p2, &e1);
	cross_product3d(&e0, &e1, &n);
	d = dot_product3d(vector, &n);

	if (!realcmp(d, 0.0f))
	{
		real ood = 1.0f / d;
		real_vector3d x;
		real t;

		vector_from_points3d(point, p0, &x);
		t = dot_product3d(&x, &n) * ood;

		if (t >= 0.0f && t <= 1.0f)
		{
			real_vector3d w;
			real u;

			cross_product3d(&x, vector, &w);
			u = dot_product3d(&e1, &w) * ood;

			if (u >= 0.0f && u <= 1.0f)
			{
				real v = -dot_product3d(&e0, &w) * ood;

				if (v >= 0.0f && u + v <= 1.0f)
				{
					*t_reference = t;

					if (u_reference != NULL)
					{
						*u_reference = u;
					}

					if (v_reference != NULL)
					{
						*v_reference = v;
					}

					hit = true;
				}
			}
		}
	}

	return hit;
}

bool circle_intersects_rectangle2d(real_point2d const *center, real radius, real_rectangle2d const *bounds)
{
	real_vector2d v;

	v.i = center->x <= bounds->x1 ? (center->x < bounds->x0 ? bounds->x0 - center->x : 0.0f) : center->x - bounds->x1;
	v.j = center->y <= bounds->y1 ? (center->y < bounds->y0 ? bounds->y0 - center->y : 0.0f) : center->y - bounds->y1;

	return magnitude_squared2d(&v) <= radius * radius;
}

bool sphere_intersects_rectangle3d(real_point3d const *center, real radius, real_rectangle3d const *bounds)
{
	real_vector3d v;

	v.i = center->x <= bounds->x1 ? (center->x < bounds->x0 ? bounds->x0 - center->x : 0.0f) : center->x - bounds->x1;
	v.j = center->y <= bounds->y1 ? (center->y < bounds->y0 ? bounds->y0 - center->y : 0.0f) : center->y - bounds->y1;
	v.k = center->z <= bounds->z1 ? (center->z < bounds->z0 ? bounds->z0 - center->z : 0.0f) : center->z - bounds->z1;

	return magnitude_squared3d(&v) < radius * radius;
}

bool circle_intersects_triangle2d(real_point2d const *center, real radius, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2)
{
	real_vector2d v;
	real_vector2d e;
	bool in = true;

	vector_from_points2d(p0, center, &v);
	vector_from_points2d(p0, p1, &e);

	if (cross_product2d(&v, &e) > 0.0f)
	{
		if (point_in_pill2d(center, p0, &e, radius))
		{
			return true;
		}

		in = false;
	}

	vector_from_points2d(p1, center, &v);
	vector_from_points2d(p1, p2, &e);

	/* An original bug: the other two edges are tested the other way round. */
	if (cross_product2d(&v, &e) < 0.0f)
	{
		if (point_in_pill2d(center, p1, &e, radius))
		{
			return true;
		}

		in = false;
	}

	vector_from_points2d(p2, center, &v);
	vector_from_points2d(p2, p0, &e);

	if (cross_product2d(&v, &e) > 0.0f)
	{
		if (point_in_pill2d(center, p2, &e, radius))
		{
			return true;
		}

		in = false;
	}

	return in;
}

bool sphere_intersects_triangle3d(real_point3d const *center, real radius, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2)
{
	real_vector3d v;
	real_vector3d e0;
	real_vector3d e1;
	real_vector3d e2;
	real_vector3d n;
	real vn;
	bool in = true;

	vector_from_points3d(p0, center, &v);
	vector_from_points3d(p0, p1, &e0);
	vector_from_points3d(p1, p2, &e1);
	cross_product3d(&e0, &e1, &n);
	vn = dot_product3d(&v, &n);

	if (vn * vn > radius * radius * magnitude_squared3d(&n))
	{
		return false;
	}

	if (triple_product3d(&v, &e0, &n) > 0.0f)
	{
		if (fast_vector_intersects_sphere(p0, &e0, center, radius))
		{
			return true;
		}

		in = false;
	}

	vector_from_points3d(p1, center, &v);

	if (triple_product3d(&v, &e1, &n) > 0.0f)
	{
		if (fast_vector_intersects_sphere(p1, &e1, center, radius))
		{
			return true;
		}

		in = false;
	}

	vector_from_points3d(p2, center, &v);
	vector_from_points3d(p2, p0, &e2);

	/* An original bug: the other two edges are tested the other way round. */
	if (triple_product3d(&v, &e2, &n) < 0.0f)
	{
		if (fast_vector_intersects_sphere(p2, &e2, center, radius))
		{
			return true;
		}

		in = false;
	}

	return in;
}

bool circle_intersects_cone2d(real_point2d const *center, real radius, real_point2d const *base, real_vector2d const *direction, real distance, real sine, real cosine)
{
	match_assert(THIS_FILE, 2399, sine>0.0f && cosine>=0.0f);
	match_assert_valid_real_sine_cosine(THIS_FILE, 2400, sine, cosine);

	real_vector2d v;
	vector_from_points2d(base, center, &v);

	real vd = dot_product2d(&v, direction);

	if (vd >= -radius && vd <= distance + radius)
	{
		real vv = magnitude_squared2d(&v);

		if (vd * vd + 2.0f * radius * sine * vd + radius * radius >= vv * cosine * cosine)
		{
			return true;
		}
	}

	return false;
}

bool sphere_intersects_cone3d(real_point3d const *center, real radius, real_point3d const *base, real_vector3d const *direction, real distance, real sine, real cosine)
{
	match_assert(THIS_FILE, 2431, sine>0.0f && cosine>=0.0f);
	match_assert_valid_real_sine_cosine(THIS_FILE, 2432, sine, cosine);

	real_vector3d v;
	vector_from_points3d(base, center, &v);

	real vd = dot_product3d(&v, direction);

	if (vd >= -radius && vd <= distance + radius)
	{
		real vv = magnitude_squared3d(&v);

		if (vd * vd + 2.0f * radius * sine * vd + radius * radius >= vv * cosine * cosine)
		{
			return true;
		}
	}

	return false;
}

bool circle_intersects_sector2d(real_point2d const *center, real radius, real_point2d const *base, real_vector2d const *direction, real distance, real sine, real cosine)
{
	match_assert(THIS_FILE, 2463, sine>0.0f && cosine>=0.0f);
	match_assert_valid_real_sine_cosine(THIS_FILE, 2464, sine, cosine);

	real_vector2d v;
	vector_from_points2d(base, center, &v);

	real vd = dot_product2d(&v, direction);

	if (vd >= -radius && vd <= distance + radius)
	{
		real offset_radius = radius / sine;
		real_point2d offset_base;
		real offset_distance;

		point_from_line2d(base, direction, -offset_radius, &offset_base);
		offset_distance = offset_radius + distance + radius;

		if (point_in_sector2d(center, &offset_base, direction, offset_distance, cosine))
		{
			return true;
		}
	}

	return false;
}

bool sphere_intersects_sector3d(real_point3d const *center, real radius, real_point3d const *base, real_vector3d const *direction, real distance, real sine, real cosine)
{
	real_vector3d v;
	real vd;

	match_assert(THIS_FILE, 2501, sine>0.0f && cosine>=0.0f);
	match_assert_valid_real_sine_cosine(THIS_FILE, 2502, sine, cosine);

	vector_from_points3d(base, center, &v);
	vd = dot_product3d(&v, direction);

	if (vd >= -radius && vd <= distance + radius)
	{
		real offset_radius = radius / sine;
		real_point3d offset_base;
		real offset_distance;

		point_from_line3d(base, direction, -offset_radius, &offset_base);
		offset_distance = offset_radius + distance + radius;

		if (point_in_sector3d(center, &offset_base, direction, offset_distance, cosine))
		{
			return true;
		}
	}

	return false;
}

bool pill_intersects_rectangle2d(real_point2d const *base, real_vector2d const *height, real width, real_rectangle2d const *bounds)
{
	real_vector2d e;
	bool in = true;
	real_point2d p;

	if (base->x < bounds->x0)
	{
		set_real_point2d(&p, bounds->x0, bounds->y0);
		set_real_vector2d(&e, 0.0f, bounds->y1 - bounds->y0);

		if (vector_intersects_pill2d(&p, &e, base, height, width))
		{
			return true;
		}

		in = false;
	}

	if (base->y < bounds->y0)
	{
		set_real_point2d(&p, bounds->x0, bounds->y0);
		set_real_vector2d(&e, bounds->x1 - bounds->x0, 0.0f);

		if (vector_intersects_pill2d(&p, &e, base, height, width))
		{
			return true;
		}

		in = false;
	}

	if (base->x > bounds->x1)
	{
		set_real_point2d(&p, bounds->x1, bounds->y0);
		set_real_vector2d(&e, 0.0f, bounds->y1 - bounds->y0);

		if (vector_intersects_pill2d(&p, &e, base, height, width))
		{
			return true;
		}

		in = false;
	}

	if (base->y > bounds->y1)
	{
		set_real_point2d(&p, bounds->x0, bounds->y1);
		set_real_vector2d(&e, bounds->x1 - bounds->x0, 0.0f);

		if (vector_intersects_pill2d(&p, &e, base, height, width))
		{
			return true;
		}

		in = false;
	}

	return in;
}

bool pill_intersects_rectangle3d(real_point3d const *base, real_vector3d const *height, real width, real_rectangle3d const *bounds)
{
	return false;
}

bool pill_intersects_triangle2d(real_point2d const *base, real_vector2d const *height, real width, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2)
{
	real_vector2d e;
	bool in = true;
	real_vector2d v;

	vector_from_points2d(p0, base, &v);
	vector_from_points2d(p0, p1, &e);

	if (cross_product2d(&v, &e) > 0.0f)
	{
		if (vector_intersects_pill2d(p0, &e, base, height, width))
		{
			return true;
		}

		in = false;
	}

	vector_from_points2d(p1, base, &v);
	vector_from_points2d(p1, p2, &e);

	if (cross_product2d(&v, &e) > 0.0f)
	{
		if (vector_intersects_pill2d(p1, &e, base, height, width))
		{
			return true;
		}

		in = false;
	}

	vector_from_points2d(p2, base, &v);
	vector_from_points2d(p2, p0, &e);

	if (cross_product2d(&v, &e) > 0.0f)
	{
		if (vector_intersects_pill2d(p2, &e, base, height, width))
		{
			return true;
		}

		in = false;
	}

	return in;
}

bool pill_intersects_triangle3d(real_point3d const *base, real_vector3d const *height, real width, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2)
{
	bool outside = false;
	real t;
	real_vector3d e1;
	real_vector3d e0;
	real_vector3d n;
	real_vector3d e2;
	real_vector3d v;
	real vn;
	real_point3d p;

	vector_from_points3d(p0, p1, &e0);
	vector_from_points3d(p1, p2, &e1);
	vector_from_points3d(base, p0, &v);
	cross_product3d(&e0, &e1, &n);

	t = dot_product3d(&v, &n) / dot_product3d(height, &n);
	point_from_line3d(base, height, PIN(t, 0.0f, 1.0f), &p);

	vector_from_points3d(p0, &p, &v);

	if (triple_product3d(&e0, &v, &n) < 0.0f)
	{
		if (vector_intersects_pill3d(p0, &e0, base, height, width))
		{
			return true;
		}

		outside = true;
	}

	vector_from_points3d(p1, &p, &v);

	if (triple_product3d(&e1, &v, &n) < 0.0f)
	{
		if (vector_intersects_pill3d(p1, &e1, base, height, width))
		{
			return true;
		}

		outside = true;
	}

	vector_from_points3d(p2, p0, &e2);
	vector_from_points3d(p2, &p, &v);

	if (triple_product3d(&e2, &v, &n) < 0.0f)
	{
		if (vector_intersects_pill3d(p2, &e2, base, height, width))
		{
			return true;
		}

		outside = true;
	}

	if (outside)
	{
		return false;
	}

	if (t > 0.0f && t < 1.0f)
	{
		return true;
	}

	vn = dot_product3d(&v, &n);

	return vn * vn <= width * width * magnitude_squared3d(&n);
}

bool point_from_lines2d(real_point2d const *p0, real_vector2d const *v0, real_point2d const *p1, real_vector2d const *v1, real *s, real *t)
{
	real s_numerator = (p0->y - p1->y) * v1->i - (p0->x - p1->x) * v1->j;
	real denominator = v0->i * v1->j - v0->j * v1->i;
	bool lines_intersect = true;

	if (denominator == 0.0f)
	{
		lines_intersect = false;

		if (s_numerator == 0.0f)
		{
			// the lines are the same
		}
	}
	else
	{
		real t_numerator = (p0->y - p1->y) * v0->i - (p0->x - p1->x) * v0->j;

		if (s)
		{
			*s = s_numerator / denominator;
		}

		if (t)
		{
			*t = t_numerator / denominator;
		}
	}

	return lines_intersect;
}

bool point_from_planes3d(real_plane3d const *plane0, real_plane3d const *plane1, real_plane3d const *plane2, real_point3d *point)
{
	real t = triple_product3d(&plane0->n, &plane1->n, &plane2->n);

	if (!realcmp(t, 0.0f))
	{
		real_vector3d cross;

		cross_product3d(&plane1->n, &plane2->n, &cross);
		scale_vector3d(&cross, plane0->d, (real_vector3d *)point);

		cross_product3d(&plane2->n, &plane0->n, &cross);
		point_from_line3d(point, &cross, (plane1->d), point);

		cross_product3d(&plane0->n, &plane1->n, &cross);
		point_from_line3d(point, &cross, (plane2->d), point);

		scale_vector3d((real_vector3d *)point, 1.0f / t, (real_vector3d *)point);

		return true;
	}

	return false;
}

bool line_from_planes3d(real_plane3d const *plane0, real_plane3d const *plane1, real_point3d *point, real_vector3d *vector)
{
	real vv;

	cross_product3d(&plane0->n, &plane1->n, vector);
	vv = magnitude_squared3d(vector);

	if (!realcmp(vv, 0.0f))
	{
		real_vector3d cross;

		cross_product3d(&plane1->n, vector, &cross);
		scale_vector3d(&cross, plane0->d, (real_vector3d *)point);

		cross_product3d(vector, &plane0->n, &cross);
		point_from_line3d(point, &cross, (plane1->d), point);

		scale_vector3d((real_vector3d *)point, 1.0f / vv, (real_vector3d *)point);

		return true;
	}

	return false;
}

void accelerate_to_velocity(real *position_reference, real *velocity_reference, real acceleration_maximum, real velocity_desired, real position_lower_bound, real position_upper_bound, bool circular_position)
{
	if (circular_position)
	{
		real position = *position_reference;
		real velocity = *velocity_reference;
		real velocity_delta = velocity_desired - velocity;

		if (fabs(velocity_delta) > acceleration_maximum)
		{
			velocity_delta = velocity_delta < 0.0f ? -acceleration_maximum : acceleration_maximum;
		}

		velocity += velocity_delta;
		position += 0.5f * velocity_delta + velocity;

		if (position < position_lower_bound || position > position_upper_bound)
		{
			position = fmod(position - position_lower_bound, position_upper_bound - position_lower_bound) - position_lower_bound;
		}

		*position_reference = position;
		*velocity_reference = velocity;
	}
	else
	{
		accelerate_to_position(position_reference, velocity_reference, velocity_desired < 0.0f ? position_lower_bound : position_upper_bound, acceleration_maximum, fabs(velocity_desired), position_lower_bound, position_upper_bound, false);
	}
}

bool accelerate_to_position(real *position_reference, real *velocity_reference, real position_desired, real acceleration_maximum, real velocity_maximum, real position_lower_bound, real position_upper_bound, bool circular_position)
{
	real position = *position_reference;
	real velocity = *velocity_reference;
	real velocity_maximum_squared = velocity_maximum * velocity_maximum;
	real position_delta_desired = position_desired - position;
	bool done = false;

	if (circular_position)
	{
		real position_midpoint = (position_upper_bound - position_lower_bound) * 0.5f;

		if (position_delta_desired > position_midpoint)
		{
			position_delta_desired -= 2.0f * position_midpoint;
		}
		else if (-position_midpoint > position_delta_desired)
		{
			position_delta_desired += 2.0f * position_midpoint;
		}
	}

	if (fabs(position_delta_desired - velocity) <= MIN(acceleration_maximum, velocity_maximum))
	{
		velocity = 0.0f;
		position = position_desired;

		if (position < position_lower_bound)
		{
			position = position_lower_bound;
		}
		else if (position > position_upper_bound)
		{
			position = position_upper_bound;
		}

		done = true;
	}
	else
	{
		real velocity_desired = 2.0f * acceleration_maximum * fabs(position_delta_desired);
		real acceleration;

		velocity_desired = velocity_desired >= velocity_maximum_squared ? velocity_maximum : square_root(velocity_desired);

		if (position_delta_desired < 0.0f)
		{
			velocity_desired = -velocity_desired;
		}

		acceleration = velocity_desired - velocity;

		if (fabs(acceleration) > acceleration_maximum)
		{
			acceleration = acceleration < 0.0f ? -acceleration_maximum : acceleration_maximum;
		}

		velocity += acceleration;
		position += 0.5f * acceleration + velocity;

		if (circular_position)
		{
			if (position < position_lower_bound)
			{
				position += position_upper_bound - position_lower_bound;
			}
			else if (position > position_upper_bound)
			{
				position -= position_upper_bound - position_lower_bound;
			}
		}

		if (position < position_lower_bound)
		{
			position = position_lower_bound;
		}
		else if (position > position_upper_bound)
		{
			position = position_upper_bound;
		}
	}

	*velocity_reference = velocity;
	*position_reference = position;

	return done;
}

void angular_accelerate_to_position(real_vector3d *position, real_vector3d const *position_desired, real_vector3d *angular_velocity, real angular_velocity_magnitude_maximum, real angular_acceleration_magnitude_maximum)
{
	if (angular_acceleration_magnitude_maximum <= 0.0f && angular_velocity_magnitude_maximum <= 0.0f)
	{
		*angular_velocity = *global_zero_vector3d;
		*position = *position_desired;
	}
	else
	{
		real angle;
		real angular_velocity_magnitude_desired;
		real_vector3d angular_velocity_desired;
		real_vector3d angular_acceleration_desired;
		real instantaneous_acceleration_magnitude_desired_squared;
		bool exact = false;

		{
			real dot_product = dot_product3d(position, position_desired);

			if (dot_product < -1.0f)
			{
				dot_product = -1.0f;
			}

			if (dot_product > 1.0f)
			{
				dot_product = 1.0f;
			}

			angle = arccosine(dot_product);
		}

		angular_velocity_magnitude_desired = 2.0f * angular_acceleration_magnitude_maximum * angle;
		angular_velocity_magnitude_desired = angular_velocity_magnitude_desired >= angular_velocity_magnitude_maximum * angular_velocity_magnitude_maximum ? angular_velocity_magnitude_maximum : square_root(angular_velocity_magnitude_desired);

		cross_product3d(position, position_desired, &angular_velocity_desired);
		normalize3d(&angular_velocity_desired);
		scale_vector3d(&angular_velocity_desired, angular_velocity_magnitude_desired, &angular_velocity_desired);
		subtract_vectors3d(&angular_velocity_desired, angular_velocity, &angular_acceleration_desired);
		instantaneous_acceleration_magnitude_desired_squared = magnitude_squared3d(&angular_acceleration_desired);

		if (instantaneous_acceleration_magnitude_desired_squared < angular_acceleration_magnitude_maximum * angular_acceleration_magnitude_maximum)
		{
			if (angular_velocity_magnitude_desired < 0.001f * 0.001f)
			{
				*angular_velocity = *global_zero_vector3d;
				*position = *position_desired;
				exact = true;
			}
			else
			{
				*angular_velocity = angular_velocity_desired;
			}
		}
		else
		{
			instantaneous_acceleration_magnitude_desired_squared = square_root(instantaneous_acceleration_magnitude_desired_squared);

			point_from_line3d((real_point3d *)angular_velocity, &angular_acceleration_desired, angular_acceleration_magnitude_maximum / instantaneous_acceleration_magnitude_desired_squared, (real_point3d *)angular_velocity);
		}

		if (!exact)
		{
			real_vector3d velocity_axis = *angular_velocity;
			real velocity_angle = normalize3d(&velocity_axis);

			if (velocity_angle != 0.0f)
			{
				rotate_vector_about_axis(position, &velocity_axis, sine(velocity_angle), cosine(velocity_angle));
				normalize3d(position);
			}
		}
	}
}

bool accelerate_to_velocity3d(real_vector3d *velocity, real_vector3d const *velocity_desired, real acceleration_maximum)
{
	real_vector3d acceleration;

	subtract_vectors3d(velocity_desired, velocity, &acceleration);

	if (limit3d(&acceleration, acceleration_maximum))
	{
		add_vectors3d(velocity, &acceleration, velocity);

		return false;
	}

	*velocity = *velocity_desired;

	return true;
}

bool accerate_to_position3d(real_point3d *position, real_vector3d *velocity, real_point3d *position_desired, real velocity_maximum, real acceleration_maximum)
{
	real_vector3d velocity_desired;
	real distance;

	vector_from_points3d(position, position_desired, &velocity_desired);
	distance = normalize3d(&velocity_desired);

	if (distance == 0.0f)
	{
		set_real_vector3d(&velocity_desired, 0.0f, 0.0f, 0.0f);
	}
	else
	{
		scale_vector3d(&velocity_desired, square_root(2.0f * acceleration_maximum * distance), &velocity_desired);
	}

	if (accelerate_to_velocity3d(velocity, &velocity_desired, acceleration_maximum) && distance == 0.0f)
	{
		*position = *position_desired;

		return true;
	}

	add_vectors3d((real_vector3d *)position, velocity, (real_vector3d *)position);

	return false;
}

unsigned char quantize_real_to_byte_lower_bound(real min, real max, real value)
{
	unsigned char test;

	match_vassert(THIS_FILE, 3081, min-_real_epsilon<=value && max+_real_epsilon>=value, csprintf(temporary, "%lf is not between %lf and %lf", value, min, max));

	if (max - min > _real_epsilon)
	{
		test = (unsigned char)((value - min) / (max - min) * UNSIGNED_CHAR_MAX);

		while (test > 0 && value < dequantize_byte_to_real(min, max, test))
		{
			test--;
		}

		match_assert(THIS_FILE, 3092, dequantize_byte_to_real(min, max, test)<=value || (test==0 && dequantize_byte_to_real(min, max, test)<=value+_real_epsilon));
	}
	else
	{
		test = 0;
	}

	return test;
}

unsigned char quantize_real_to_byte_upper_bound(real min, real max, real value)
{
	unsigned char test;

	match_vassert(THIS_FILE, 3110, min-_real_epsilon<=value && max+_real_epsilon>=value, csprintf(temporary, "%lf is not between %lf and %lf", value, min, max));

	if (max - min > _real_epsilon)
	{
		test = (unsigned char)((value - min) / (max - min) * UNSIGNED_CHAR_MAX);

		while (test < UNSIGNED_CHAR_MAX && value > dequantize_byte_to_real(min, max, test))
		{
			test++;
		}

		match_assert(THIS_FILE, 3121, dequantize_byte_to_real(min, max, test)>=value || (test==UNSIGNED_CHAR_MAX && dequantize_byte_to_real(min, max, test)>=value-_real_epsilon));
	}
	else
	{
		test = UNSIGNED_CHAR_MAX;
	}

	return test;
}

byte_rectangle3d *quantize_real_to_byte_rectangle3d(real_rectangle3d const *parent, real_rectangle3d const *rectangle, byte_rectangle3d *result)
{
	if (rectangle->x0 == REAL_MAX)
	{
		match_assert(THIS_FILE, 3142, rectangle->x1==REAL_MIN && rectangle->y0==REAL_MAX && rectangle->y1==REAL_MIN && rectangle->z0==REAL_MAX && rectangle->z1==REAL_MIN);

		csmemset(result, 0, sizeof(byte_rectangle3d));
	}
	else
	{
		result->x0 = quantize_real_to_byte_lower_bound(parent->x0, parent->x1, rectangle->x0);
		result->x1 = quantize_real_to_byte_upper_bound(parent->x0, parent->x1, rectangle->x1);
		result->y0 = quantize_real_to_byte_lower_bound(parent->y0, parent->y1, rectangle->y0);
		result->y1 = quantize_real_to_byte_upper_bound(parent->y0, parent->y1, rectangle->y1);
		result->z0 = quantize_real_to_byte_lower_bound(parent->z0, parent->z1, rectangle->z0);
		result->z1 = quantize_real_to_byte_upper_bound(parent->z0, parent->z1, rectangle->z1);
	}

	return result;
}

bool real_rectangle2d_compute_intersection(real_rectangle2d const *a, real_rectangle2d const *b, real_rectangle2d *result)
{
	bool valid_intersection = true;
	real_rectangle2d temporary_storage;

	match_assert(THIS_FILE, 3167, a);
	match_assert(THIS_FILE, 3168, b);

	temporary_storage.x0 = MAX(a->x0, b->x0);
	temporary_storage.x1 = MIN(a->x1, b->x1);
	temporary_storage.y0 = MAX(a->y0, b->y0);
	temporary_storage.y1 = MIN(a->y1, b->y1);

	if (temporary_storage.x0 > temporary_storage.x1 || temporary_storage.y0 > temporary_storage.y1)
	{
		valid_intersection = false;
	}
	else if (result != NULL)
	{
		*result = temporary_storage;
	}

	return valid_intersection;
}

bool real_rectangle3d_compute_intersection(real_rectangle3d const *a, real_rectangle3d const *b, real_rectangle3d *result)
{
	bool valid_intersection = true;
	real_rectangle3d temporary_storage;

	match_assert(THIS_FILE, 3196, a);
	match_assert(THIS_FILE, 3197, b);

	temporary_storage.x0 = MAX(a->x0, b->x0);
	temporary_storage.x1 = MIN(a->x1, b->x1);
	temporary_storage.y0 = MAX(a->y0, b->y0);
	temporary_storage.y1 = MIN(a->y1, b->y1);
	temporary_storage.z0 = MAX(a->z0, b->z0);
	temporary_storage.z1 = MIN(a->z1, b->z1);

	if (temporary_storage.x0 > temporary_storage.x1 || temporary_storage.y0 > temporary_storage.y1 || temporary_storage.z0 > temporary_storage.z1)
	{
		valid_intersection = false;
	}
	else if (result != NULL)
	{
		*result = temporary_storage;
	}

	return valid_intersection;
}

real real_rectangle2d_area(real_rectangle2d const *bounds)
{
	return (bounds->x1 - bounds->x0) * (bounds->y1 - bounds->y0);
}

void real_rectangle2d_clamp_bounds(real_rectangle2d *clampee, real_rectangle2d const *clamper)
{
	for (long n = 0; n < 4; n++)
	{
		if (n & 1)
		{
			if (clamper->n[n] < clampee->n[n])
			{
				clampee->n[n] = clamper->n[n];
			}
		}
		else
		{
			if (clamper->n[n] > clampee->n[n])
			{
				clampee->n[n] = clamper->n[n];
			}
		}
	}
}

real_rectangle2d *real_rectangle2d_enclose_points(real_rectangle2d *bounds, long point_count, real_point2d const *const points)
{
	match_assert(THIS_FILE, 3258, valid_polygon2d(point_count, points));

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		real_rectangle2d_enclose_point(bounds, &points[point_index]);
	}

	return bounds;
}

real_rectangle3d *real_rectangle3d_enclose_points(real_rectangle3d *bounds, long point_count, real_point3d const *const points)
{
	match_assert(THIS_FILE, 3275, valid_polygon3d(point_count, points));

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		real_rectangle3d_enclose_point(bounds, &points[point_index]);
	}

	return bounds;
}

real_rectangle2d *real_rectangle2d_enclose_rectangle(real_rectangle2d *bounds, real_rectangle2d const *rectangle)
{
	for (long dimension_index = 0; dimension_index < 2; dimension_index++)
	{
		bounds->m[dimension_index][0] = MIN(bounds->m[dimension_index][0], rectangle->m[dimension_index][0]);
		bounds->m[dimension_index][1] = MAX(bounds->m[dimension_index][1], rectangle->m[dimension_index][1]);
	}

	return bounds;
}

real_rectangle3d *real_rectangle3d_enclose_rectangle(real_rectangle3d *bounds, real_rectangle3d const *rectangle)
{
	for (long dimension_index = 0; dimension_index < 3; dimension_index++)
	{
		bounds->m[dimension_index][0] = MIN(bounds->m[dimension_index][0], rectangle->m[dimension_index][0]);
		bounds->m[dimension_index][1] = MAX(bounds->m[dimension_index][1], rectangle->m[dimension_index][1]);
	}

	return bounds;
}

void rectangle2d_compute_nearest_point(real_rectangle2d const *bounds, real_point2d const *point, real_point2d *closest_point)
{
	match_assert(THIS_FILE, 3322, bounds);
	match_assert(THIS_FILE, 3323, point);
	match_assert(THIS_FILE, 3324, closest_point);

	for (long dimension_index = 0; dimension_index < 3; dimension_index++)
	{
		if (bounds->m[dimension_index][0] > point->n[dimension_index])
		{
			closest_point->n[dimension_index] = bounds->m[dimension_index][0];
		}
		else if (bounds->m[dimension_index][1] < point->n[dimension_index])
		{
			closest_point->n[dimension_index] = bounds->m[dimension_index][1];
		}
		else
		{
			closest_point->n[dimension_index] = point->n[dimension_index];
		}
	}
}

void rectangle3d_compute_nearest_point(real_rectangle3d const *bounds, real_point3d const *point, real_point3d *closest_point)
{
	match_assert(THIS_FILE, 3352, bounds);
	match_assert(THIS_FILE, 3353, point);
	match_assert(THIS_FILE, 3354, closest_point);

	for (long dimension_index = 0; dimension_index < 3; dimension_index++)
	{
		if (bounds->m[dimension_index][0] > point->n[dimension_index])
		{
			closest_point->n[dimension_index] = bounds->m[dimension_index][0];
		}
		else if (bounds->m[dimension_index][1] < point->n[dimension_index])
		{
			closest_point->n[dimension_index] = bounds->m[dimension_index][1];
		}
		else
		{
			closest_point->n[dimension_index] = point->n[dimension_index];
		}
	}
}

long rectangle3d_build_vertices(real_rectangle3d const *bounds, long maximum_vertex_count, real_point3d *const vertices)
{
	match_assert(THIS_FILE, 3382, bounds);
	match_assert(THIS_FILE, 3383, maximum_vertex_count >= k_vertices_per_cube_count);
	match_assert(THIS_FILE, 3384, vertices);

	vertices[0].n[0] = bounds->n[0];
	vertices[0].n[1] = bounds->n[2];
	vertices[0].n[2] = bounds->n[4];
	vertices[1].n[0] = bounds->n[1];
	vertices[1].n[1] = bounds->n[2];
	vertices[1].n[2] = bounds->n[4];
	vertices[2].n[0] = bounds->n[0];
	vertices[2].n[1] = bounds->n[3];
	vertices[2].n[2] = bounds->n[4];
	vertices[3].n[0] = bounds->n[1];
	vertices[3].n[1] = bounds->n[3];
	vertices[3].n[2] = bounds->n[4];
	vertices[4].n[0] = bounds->n[0];
	vertices[4].n[1] = bounds->n[2];
	vertices[4].n[2] = bounds->n[5];
	vertices[5].n[0] = bounds->n[1];
	vertices[5].n[1] = bounds->n[2];
	vertices[5].n[2] = bounds->n[5];
	vertices[6].n[0] = bounds->n[0];
	vertices[6].n[1] = bounds->n[3];
	vertices[6].n[2] = bounds->n[5];
	vertices[7].n[0] = bounds->n[1];
	vertices[7].n[1] = bounds->n[3];
	vertices[7].n[2] = bounds->n[5];
	return k_vertices_per_cube_count;
}

long rectangle3d_build_edges(real_rectangle3d const *bounds, long maximum_edge_count, real_point3d (*const edges)[2])
{
	real_point3d vertices[k_vertices_per_cube_count];
	long edge_index;
	long const line_vertex_indices[k_edges_per_cube_count][2] =
	{
		{ 0, 2 },
		{ 2, 3 },
		{ 3, 1 },
		{ 1, 0 },
		{ 0, 4 },
		{ 1, 5 },
		{ 2, 6 },
		{ 3, 7 },
		{ 4, 5 },
		{ 5, 7 },
		{ 7, 6 },
		{ 6, 4 }
	};

	match_assert(THIS_FILE, 3413, bounds);
	match_assert(THIS_FILE, 3414, maximum_edge_count >= k_edges_per_cube_count);
	match_assert(THIS_FILE, 3415, edges);

	rectangle3d_build_vertices(bounds, NUMBEROF(vertices), vertices);

	for (edge_index = 0; edge_index < k_edges_per_cube_count; edge_index++)
	{
		match_assert(THIS_FILE, 3421, (line_vertex_indices[edge_index][0] >= 0) && (line_vertex_indices[edge_index][0] < k_vertices_per_cube_count));
		match_assert(THIS_FILE, 3422, (line_vertex_indices[edge_index][1] >= 0) && (line_vertex_indices[edge_index][1] < k_vertices_per_cube_count));

		edges[edge_index][0] = vertices[line_vertex_indices[edge_index][0]];
		edges[edge_index][1] = vertices[line_vertex_indices[edge_index][1]];
	}

	return k_edges_per_cube_count;
}

long rectangle3d_build_faces(real_rectangle3d const *bounds, long maximum_face_count, real_point3d (*const faces)[4])
{
	real_point3d vertices[k_vertices_per_cube_count];
	long face_index;
	long const face_vertex_indices[k_faces_per_cube_count][4] =
	{
		{ 0, 2, 3, 1 },
		{ 0, 1, 5, 4 },
		{ 1, 3, 7, 5 },
		{ 2, 6, 7, 3 },
		{ 0, 4, 6, 2 },
		{ 4, 5, 7, 6 }
	};

	match_assert(THIS_FILE, 3449, bounds);
	match_assert(THIS_FILE, 3450, maximum_face_count >= k_faces_per_cube_count);
	match_assert(THIS_FILE, 3451, faces);

	rectangle3d_build_vertices(bounds, NUMBEROF(vertices), vertices);

	for (face_index = 0; face_index < k_faces_per_cube_count; face_index++)
	{
		for (long vertex_index = 0; vertex_index < k_vertices_per_quadrilateral_count; vertex_index++)
		{
			match_assert(THIS_FILE, 3461, (face_vertex_indices[face_index][vertex_index] >= 0) && (face_vertex_indices[face_index][vertex_index] < k_vertices_per_cube_count));

			faces[face_index][vertex_index] = vertices[face_vertex_indices[face_index][vertex_index]];
		}
	}

	return k_faces_per_cube_count;
}

bool valid_polygon2d(long point_count, real_point2d const *const points)
{
	match_assert(THIS_FILE, 3477, point_count>=0);
	match_assert(THIS_FILE, 3478, point_count==0 || points);

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		if (!valid_real_point2d(&points[point_index]))
		{
			return false;
		}
	}

	return true;
}

bool valid_polygon3d(long point_count, real_point3d const *const points)
{
	match_assert(THIS_FILE, 3499, point_count>=0);
	match_assert(THIS_FILE, 3500, point_count==0 || points);

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		if (!valid_real_point3d(&points[point_index]))
		{
			return false;
		}
	}

	return true;
}

long polygon2d_from_bounds(real_rectangle2d const *bounds, long maximum_count, real_point2d *const points)
{
	match_assert(THIS_FILE, 3519, k_vertices_per_quadrilateral_count<=maximum_count);

	points[0].n[0] = bounds->n[0];
	points[0].n[1] = bounds->n[2];
	points[1].n[0] = bounds->n[1];
	points[1].n[1] = bounds->n[2];
	points[2].n[0] = bounds->n[1];
	points[2].n[1] = bounds->n[3];
	points[3].n[0] = bounds->n[0];
	points[3].n[1] = bounds->n[3];
	return k_vertices_per_quadrilateral_count;
}

real polygon2d_perimeter(long point_count, real_point2d const *const points)
{
	real perimeter = 0.0f;

	match_assert(THIS_FILE, 3535, valid_polygon2d(point_count, points));

	if (point_count >= 2)
	{
		perimeter = distance2d(&points[point_count - 1], &points[0]);

		for (long point_index = 1; point_index < point_count; point_index++)
		{
			perimeter += distance2d(&points[point_index - 1], &points[point_index]);
		}
	}

	return perimeter;
}

real polygon3d_perimeter(long point_count, real_point3d const *const points)
{
	real perimeter = 0.0f;

	match_assert(THIS_FILE, 3558, valid_polygon3d(point_count, points));

	if (point_count >= 2)
	{
		perimeter = distance3d(&points[point_count - 1], &points[0]);

		for (long point_index = 1; point_index < point_count; point_index++)
		{
			perimeter += distance3d(&points[point_index - 1], &points[point_index]);
		}
	}

	return perimeter;
}

real polygon2d_area(long point_count, real_point2d const *const points)
{
	long point_index;
	real area = 0.0f;

	match_assert(THIS_FILE, 3584, valid_polygon2d(point_count, points));

	for (point_index = 2; point_index < point_count; point_index++)
	{
		real_vector2d v0;
		real_vector2d v1;

		vector_from_points2d(&points[0], &points[point_index - 1], &v0);
		vector_from_points2d(&points[0], &points[point_index], &v1);
		area += cross_product2d(&v0, &v1) * 0.5f;
	}

	return area;
}

real polygon3d_area(long point_count, real_point3d const *const points, real_vector3d const *normal)
{
	long point_index;
	real area = 0.0f;

	match_assert(THIS_FILE, 3607, valid_polygon3d(point_count, points));
	match_assert_valid_real_normal3d(THIS_FILE, 3608, normal);

	for (point_index = 2; point_index < point_count; point_index++)
	{
		real_vector3d v0;
		real_vector3d v1;

		vector_from_points3d(&points[0], &points[point_index - 1], &v0);
		vector_from_points3d(&points[0], &points[point_index], &v1);
		area += triple_product3d(&v0, &v1, normal) * 0.5f;
	}

	return area;
}

void plane2d_distance_to_polygon(real_plane2d const *plane, long point_count, real_point2d const *const points, real *min, real *max)
{
	match_assert_valid_real_plane2d(THIS_FILE, 3631, plane);
	match_assert(THIS_FILE, 3632, valid_polygon2d(point_count, points));

	*min = REAL_MAX;
	*max = REAL_MIN;

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		real distance = plane2d_distance_to_point(plane, &points[point_index]);

		if (*min > distance)
		{
			*min = distance;
		}

		if (*max < distance)
		{
			*max = distance;
		}
	}
}

void plane3d_distance_to_polygon(real_plane3d const *plane, long point_count, real_point3d const *const points, real *min, real *max)
{
	match_assert_valid_real_plane3d(THIS_FILE, 3657, plane);
	match_assert(THIS_FILE, 3658, valid_polygon3d(point_count, points));

	*min = REAL_MAX;
	*max = REAL_MIN;

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		real distance = plane3d_distance_to_point(plane, &points[point_index]);

		if (*min > distance)
		{
			*min = distance;
		}

		if (*max < distance)
		{
			*max = distance;
		}
	}
}

long plane2d_clip_polygon(real_plane2d const *plane, bool clip_above, real epsilon, long point_count, real_point2d const *const points, long maximum_clipped_point_count, real_point2d *const clipped_points)
{
	long clipped_point_count = 0;

	match_assert(THIS_FILE, 3715, valid_polygon2d(point_count, points));
	match_assert(THIS_FILE, 3716, maximum_clipped_point_count>=0);
	match_assert(THIS_FILE, 3717, maximum_clipped_point_count==0 || clipped_points);
	match_assert(THIS_FILE, 3718, points==NULL || points!=clipped_points);

	if (point_count > 0)
	{
		real offset = clip_above ? epsilon : -epsilon;
		real_point2d const *last_point = &points[point_count - 1];
		real last_distance = plane2d_distance_to_point(plane, last_point) - offset;
		bool last_above = last_distance >= 0.0f;

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			real_point2d const *point = &points[point_index];
			real distance = plane2d_distance_to_point(plane, point) - offset;
			bool above = distance >= 0.0f;

			if (above != last_above)
			{
				match_assert(THIS_FILE, 3738, clipped_point_count<maximum_clipped_point_count);

				if (clipped_point_count >= maximum_clipped_point_count)
				{
					break;
				}

				intersection_point2d(last_point, point, last_distance, distance, &clipped_points[clipped_point_count++]);
			}

			if (above == clip_above)
			{
				match_assert(THIS_FILE, 3745, clipped_point_count<maximum_clipped_point_count);

				if (clipped_point_count >= maximum_clipped_point_count)
				{
					break;
				}

				clipped_points[clipped_point_count++] = *point;
			}

			last_point = point;
			last_distance = distance;
			last_above = above;
		}
	}

	match_assert(THIS_FILE, 3756, valid_polygon2d(clipped_point_count, clipped_points));

	return clipped_point_count;
}

long plane3d_clip_polygon(real_plane3d const *plane, bool clip_above, real epsilon, long point_count, real_point3d const *const points, long maximum_clipped_point_count, real_point3d *const clipped_points)
{
	long clipped_point_count = 0;

	match_assert(THIS_FILE, 3772, valid_polygon3d(point_count, points));
	match_assert(THIS_FILE, 3773, maximum_clipped_point_count>=0);
	match_assert(THIS_FILE, 3774, maximum_clipped_point_count==0 || clipped_points);
	match_assert(THIS_FILE, 3775, points==NULL || points!=clipped_points);

	if (point_count > 0)
	{
		real offset = clip_above ? epsilon : -epsilon;
		real_point3d const *last_point = &points[point_count - 1];
		real last_distance = plane3d_distance_to_point(plane, last_point) - offset;
		bool last_above = last_distance >= 0.0f;

		for (long point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d const *point = &points[point_index];
			real distance = plane3d_distance_to_point(plane, point) - offset;
			bool above = distance >= 0.0f;

			if (above != last_above)
			{
				match_assert(THIS_FILE, 3795, clipped_point_count<maximum_clipped_point_count);
				if (clipped_point_count >= maximum_clipped_point_count)
				{
					break;
				}

				intersection_point3d(last_point, point, last_distance, distance, &clipped_points[clipped_point_count++]);
			}

			if (above == clip_above)
			{
				match_assert(THIS_FILE, 3802, clipped_point_count<maximum_clipped_point_count);
				if (clipped_point_count >= maximum_clipped_point_count)
				{
					break;
				}

				clipped_points[clipped_point_count++] = *point;
			}

			last_point = point;
			last_distance = distance;
			last_above = above;
		}
	}

	match_assert(THIS_FILE, 3813, valid_polygon3d(clipped_point_count, clipped_points));

	return clipped_point_count;
}

void project_polygon2d(long point_count, real_point2d const *const points, real_plane3d const *plane, long projection_axis, bool projection_sign, real_point3d *const projected_points)
{
	match_assert(THIS_FILE, 3828, valid_polygon2d(point_count, points));
	match_assert_valid_real_plane3d(THIS_FILE, 3829, plane);
	match_assert(THIS_FILE, 3830, point_count==0 || projected_points);

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		project_point2d(&points[point_index], plane, (short)projection_axis, projection_sign, &projected_points[point_index]);
	}

	match_assert(THIS_FILE, 3837, valid_polygon3d(point_count, projected_points));
}

void project_polygon3d(long point_count, real_point3d const *const points, long projection_axis, bool projection_sign, real_point2d *const projected_points)
{
	match_assert(THIS_FILE, 3851, valid_polygon3d(point_count, points));
	match_assert(THIS_FILE, 3852, point_count==0 || projected_points);

	for (long point_index = 0; point_index < point_count; point_index++)
	{
		project_point3d(&points[point_index], (short)projection_axis, projection_sign, &projected_points[point_index]);
	}

	match_assert(THIS_FILE, 3859, valid_polygon2d(point_count, projected_points));
}

static real const _plane_normal_cross_epsilon = 0.001f;

bool find_closest_point_on_1plane(real_point3d const *point, real_plane3d const *plane0, real *out_d, real_point3d *result)
{
	real d = dot_product3d((real_vector3d const *)point, &plane0->n) - plane0->d;

	point_from_line3d(point, &plane0->n, -d, result);

	if (out_d)
	{
		*out_d = d;
	}

	return true;
}

bool find_closest_point_on_2planes(real_point3d const *point, real_plane3d const *plane0, real_plane3d const *plane1, real *out_d0, real *out_d1, real_point3d *result)
{
	real_vector3d l;

	cross_product3d(&plane0->n, &plane1->n, &l);

	if (magnitude_squared3d(&l) < (real)(_plane_normal_cross_epsilon * _plane_normal_cross_epsilon))
	{
		*result = *point;
		return false;
	}
	else
	{
		long ax_p;
		long ax_s0;
		long ax_s1;

		if (fabs(l.j) > fabs(l.k))
		{
			if (fabs(l.i) > fabs(l.j))
			{
				ax_p = _x;
				ax_s0 = _y;
				ax_s1 = _z;
			}
			else
			{
				ax_p = _y;
				ax_s0 = _z;
				ax_s1 = _x;
			}
		}
		else
		{
			if (fabs(l.i) > fabs(l.k))
			{
				ax_p = _x;
				ax_s0 = _y;
				ax_s1 = _z;
			}
			else
			{
				ax_p = _z;
				ax_s0 = _x;
				ax_s1 = _y;
			}
		}

		real denominator = l.n[ax_p];
		real d0 = plane0->d - dot_product3d((real_vector3d const *)point, &plane0->n);
		real d1 = plane1->d - dot_product3d((real_vector3d const *)point, &plane1->n);
		real_point3d p;

		p.n[ax_p] = 0.0f;
		p.n[ax_s0] = -(d1 * plane0->n.n[ax_s1] - d0 * plane1->n.n[ax_s1]) / denominator;
		p.n[ax_s1] = (d1 * plane0->n.n[ax_s0] - d0 * plane1->n.n[ax_s0]) / denominator;

		match_assert(THIS_FILE, 3959, fabs(dot_product3d((const real_vector3d *) &p, &plane0->n) - d0) < _real_epsilon);
		match_assert(THIS_FILE, 3960, fabs(dot_product3d((const real_vector3d *) &p, &plane1->n) - d1) < _real_epsilon);

		real_point3d q;
		point_from_line3d(point, (real_vector3d const *)&p, 1.0f, &q);
		match_assert(THIS_FILE, 3964, plane3d_passes_through_point(plane0, &q, _real_epsilon));
		match_assert(THIS_FILE, 3965, plane3d_passes_through_point(plane1, &q, _real_epsilon));

		/* an original bug: l is no unit vector and t is not divided by its squared length, so the result stops short of the closest point */
		real t = dot_product3d((real_vector3d const *)point, &l) - dot_product3d((real_vector3d const *)&q, &l);
		point_from_line3d(&q, &l, t, result);

		if (out_d0)
		{
			*out_d0 = d0;
		}

		if (out_d1)
		{
			*out_d1 = d1;
		}

		return true;
	}
}

bool find_closest_point_on_3planes(real_point3d const *point, real_plane3d const *plane0, real_plane3d const *plane1, real_plane3d const *plane2, real *out_d0, real *out_d1, real *out_d2, real_point3d *result, long *plane_to_discard)
{
	real_vector3d normals[3];
	normals[0] = plane0->n;
	normals[1] = plane1->n;
	normals[2] = plane2->n;

	real_vector3d n_cross[3];
	cross_product3d(&normals[0], &normals[1], &n_cross[0]);
	cross_product3d(&normals[1], &normals[2], &n_cross[1]);
	cross_product3d(&normals[2], &normals[0], &n_cross[2]);

	real cross_magnitude_sq[3];
	cross_magnitude_sq[0] = magnitude_squared3d(&n_cross[0]);
	cross_magnitude_sq[1] = magnitude_squared3d(&n_cross[1]);
	cross_magnitude_sq[2] = magnitude_squared3d(&n_cross[2]);

	real determinant = normals[0].i * (normals[1].j * normals[2].k - normals[1].k * normals[2].j);
	determinant -= normals[1].i * (normals[0].j * normals[2].k - normals[0].k * normals[2].j);
	determinant += normals[2].i * (normals[0].j * normals[1].k - normals[0].k * normals[1].j);

	if (fabs(determinant) < _plane_normal_cross_epsilon)
	{
		if (plane_to_discard)
		{
			if (cross_magnitude_sq[1] > cross_magnitude_sq[2])
			{
				if (cross_magnitude_sq[0] > cross_magnitude_sq[1])
				{
					*plane_to_discard = 2;
				}
				else
				{
					*plane_to_discard = 0;
				}
			}
			else
			{
				if (cross_magnitude_sq[0] > cross_magnitude_sq[2])
				{
					*plane_to_discard = 2;
				}
				else
				{
					*plane_to_discard = 1;
				}
			}
		}

		*result = *point;
		return false;
	}
	else
	{
		real d0 = plane0->d - dot_product3d((real_vector3d const *)point, &normals[0]);
		real d1 = plane1->d - dot_product3d((real_vector3d const *)point, &normals[1]);
		real d2 = plane2->d - dot_product3d((real_vector3d const *)point, &normals[2]);
		real_point3d p = *global_origin3d;

		point_from_line3d(&p, &n_cross[1], d0 / determinant, &p);
		point_from_line3d(&p, &n_cross[2], d1 / determinant, &p);
		point_from_line3d(&p, &n_cross[0], d2 / determinant, &p);

		match_assert(THIS_FILE, 4066, fabs(dot_product3d((const real_vector3d *) &p, &normals[0]) - d0) < _real_epsilon);
		match_assert(THIS_FILE, 4067, fabs(dot_product3d((const real_vector3d *) &p, &normals[1]) - d1) < _real_epsilon);
		match_assert(THIS_FILE, 4068, fabs(dot_product3d((const real_vector3d *) &p, &normals[2]) - d2) < _real_epsilon);

		point_from_line3d(point, (real_vector3d const *)&p, 1.0f, result);
		match_assert(THIS_FILE, 4072, plane3d_passes_through_point(plane0, result, _real_epsilon));
		match_assert(THIS_FILE, 4073, plane3d_passes_through_point(plane1, result, _real_epsilon));
		match_assert(THIS_FILE, 4074, plane3d_passes_through_point(plane2, result, _real_epsilon));

		if (out_d0)
		{
			*out_d0 = d0;
		}

		if (out_d1)
		{
			*out_d1 = d1;
		}

		if (out_d2)
		{
			*out_d2 = d2;
		}

		return true;
	}
}

