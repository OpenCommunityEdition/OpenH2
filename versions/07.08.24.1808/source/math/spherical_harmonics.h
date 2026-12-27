#ifndef __SPHERICAL_HARMONICS_H__
#define __SPHERICAL_HARMONICS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "math/color_math.h"

/* ---------- types */

namespace SH_MATH_UTILITY
{
	struct matrix4x4
	{
		union
		{
			struct
			{
				real _11;
				real _12;
				real _13;
				real _14;
				real _21;
				real _22;
				real _23;
				real _24;
				real _31;
				real _32;
				real _33;
				real _34;
				real _41;
				real _42;
				real _43;
				real _44;
			};
			real m[4][4];
		};
	};
}

/* ---------- prototypes */

real *sh_eval_direction(real *out, unsigned long order, real_vector3d const *game_world_dir);
real *sh_rotate(real *out, unsigned long order, real_matrix3x3 const *matrix, real const *in);
real *sh_rotate_z(real *out, unsigned long order, real angle, real const *in);
real *sh_scale(real *out, unsigned long out_length, unsigned long order, real const *in, unsigned long in_length, real scale);
real *sh_add(real *out, unsigned long out_length, unsigned long order, real const *pa, unsigned long pa_length, real const *pb, unsigned long pb_length);
real sh_dot(unsigned long order, real const *pa, unsigned long pa_length, real const *pb, unsigned long pb_length);
real sh_dot_order3(real const *pa, real const *pb);
bool sh_eval_directional_light(unsigned long order, real_vector3d const *dir, real r_intensity, real g_intensity, real b_intensity, real *r_out, real *g_out, real *b_out);
bool sh_eval_spherical_light(unsigned long order, real_vector3d const *pos, real radius, real r_intensity, real g_intensity, real b_intensity, real *r_out, real *g_out, real *b_out);
bool sh_eval_cone_light(unsigned long order, real_vector3d const *pdir, real radius, real r_intensity, real g_intensity, real b_intensity, real *r_out, real *g_out, real *b_out);
bool sh_eval_hemisphere_light(unsigned long order, real_vector3d const *pdir, real_rgb_color const &top, real_rgb_color const &bottom, real *r_out, real *g_out, real *b_out);

/* ---------- inline code */

/* the sizes of the arrays go along since 2007; that this is a template is a guess after the one copy of sapien, which passes 9 twice */
template<unsigned long k_out_length, unsigned long k_in_length>
inline real *sh_scale(real (&out)[k_out_length], unsigned long order, real const (&in)[k_in_length], real scale)
{
	return sh_scale(out, k_out_length, order, in, k_in_length, scale);
}

namespace SH_MATH_UTILITY
{
	inline void simp_mat_mul(unsigned long const dim, real const *mat, real const *in, real *out)
	{
		for (unsigned long ir = 0; ir < dim; ir++)
		{
			out[ir] = mat[ir * dim] * in[0];

			for (unsigned long ic = 1; ic < dim; ic++)
			{
				out[ir] += mat[ir * dim + ic] * in[ic];
			}
		}
	}

	inline real cos_wt_int(unsigned long const order)
	{
		real const fcw0 = 0.25f;
		real const fcw1 = 0.5f;
		real const fcw2 = 0.3125f;
		real ret = fcw0 + fcw1;

		if (order > 2)
		{
			ret += fcw2;
		}

		return ret;
	}

	inline void compute_cap_int(unsigned long const order, real ang, real *pr)
	{
		real const t1 = sqrtf(3.141593f);
		real const t2 = cosf(ang);
		real const t3 = t1 * t2;
		real const t5 = sqrtf(3.0f);
		real const t7 = sinf(ang);
		real const t8 = t7 * t7;

		pr[0] = -t3 + t1;
		pr[1] = t5 * t1 * t8 / 2.0f;

		if (order > 2)
		{
			real const t11 = sqrtf(5.0f);
			real const t13 = t2 * t2;

			pr[2] = -t11 * t1 * t2 * (t13 - 1.0f) / 2.0f;

			if (order > 3)
			{
				real const t18 = sqrtf(7.0f);
				real const t19 = t18 * t1;
				real const t20 = t13 * t13;

				pr[3] = -5.0f / 8.0f * t19 * t20 + 3.0f / 4.0f * t19 * t13 - t19 / 8.0f;
			}
		}
	}

	inline void build_light_rot_vec(unsigned long const order, matrix4x4 const *mat, real *out)
	{
		real const r02 = mat->_31;
		real const r12 = mat->_32;
		real const r22 = mat->_33;
		real *rf;

		out[0] = 1.0f;

		rf = out + 1;
		rf[0] = -r12;
		rf[1] = r22;
		rf[2] = -r02;

		if (order > 2)
		{
			rf = out + 4;

			real const t1 = sqrtf(15.0f);
			real const t2 = sqrtf(5.0f);
			real const t3 = t1 * t2;
			real const t10 = r02 * r02;
			real const t12 = r22 * r22;
			real const t13 = r12 * r12;

			rf[0] = t3 * r02 * r12 / 5.0f;
			rf[1] = -t3 * r12 * r22 / 5.0f;
			rf[2] = -t10 / 2.0f + t12 - t13 / 2.0f;
			rf[3] = -t3 * r02 * r22 / 5.0f;
			rf[4] = t3 * t10 / 10.0f - t3 * t13 / 10.0f;

			if (order > 3)
			{
				rf = out + 9;

				real const t1 = sqrtf(2.0f);
				real const t2 = sqrtf(35.0f);
				real const t3 = t1 * t2;
				real const t4 = sqrtf(7.0f);
				real const t5 = t4 * r12;
				real const t6 = r02 * r02;
				real const t7 = t5 * t6;
				real const t10 = r12 * r12;
				real const t12 = t4 * t10 * r12;
				real const t16 = sqrtf(105.0f);
				real const t17 = t16 * t4;
				real const t22 = sqrtf(21.0f);
				real const t23 = t1 * t22;
				real const t28 = r22 * r22;
				real const t33 = r22 * t10;
				real const t35 = r22 * t6;
				real const t39 = t4 * r02;
				real const t40 = t39 * t10;
				real const t44 = t4 * t6 * r02;

				rf[0] = -3.0f / 28.0f * t3 * t7 + t3 * t12 / 28.0f;
				rf[1] = t17 * r02 * r12 * r22 / 7.0f;
				rf[2] = t23 * t12 / 28.0f + t23 * t7 / 28.0f - t23 * t5 * t28 / 7.0f;
				rf[3] = -3.0f / 2.0f * t33 - 3.0f / 2.0f * t35 + t28 * r22;
				rf[4] = t23 * t40 / 28.0f + t23 * t44 / 28.0f - t23 * t39 * t28 / 7.0f;
				rf[5] = t17 * t35 / 14.0f - t17 * t33 / 14.0f;
				rf[6] = -t3 * t44 / 28.0f + 3.0f / 28.0f * t3 * t40;
			}
		}
	}
}

#endif // __SPHERICAL_HARMONICS_H__
