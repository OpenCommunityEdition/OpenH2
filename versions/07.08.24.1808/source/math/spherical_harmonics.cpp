/* ---------- headers */

#include "cseries/cseries.h"
#include "math/spherical_harmonics.h"

/* ---------- constants */

#define THIS_FILE "..\\math\\spherical_harmonics.cpp"

/* ---------- public code */

/* The variables t1, t2 ... are common subexpressions of the generated formulas. */

real *sh_eval_direction(real *out, unsigned long order, real_vector3d const *game_world_dir)
{
	unsigned long const uorder = order;
	real const x = game_world_dir->i;
	real const y = game_world_dir->j;
	real const z = game_world_dir->k;
	real const t1 = sqrtf(_pi);
	real const t2 = 1.0f / t1;
	real const t4 = sqrtf(3.0f);
	real const t5 = t4 * t2;

	out[0] = t2 / 2.0f;
	out[1] = -t5 * y / 2.0f;
	out[2] = t5 * z / 2.0f;
	out[3] = -t5 * x / 2.0f;

	if (uorder > 2)
	{
		real const t12 = sqrtf(15.0f);
		real const t13 = t12 * t2;
		real const t14 = y * x;
		real const t20 = sqrtf(5.0f);
		real const t21 = z * z;
		real const t23 = 3.0f * t21 - 1.0f;
		real const t27 = x * z;
		real const t30 = x * x;
		real const t31 = y * y;
		real const t32 = t30 - t31;

		out[4] = t13 * t14 / 2.0f;
		out[5] = -t13 * y * z / 2.0f;
		out[6] = t20 * t23 * t2 / 4.0f;
		out[7] = -t13 * t27 / 2.0f;
		out[8] = t12 * t32 * t2 / 4.0f;

		if (uorder > 3)
		{
			real const t36 = sqrtf(2.0f);
			real const t37 = sqrtf(35.0f);
			real const t38 = t36 * t37;
			real const t40 = 3.0f * t30 - t31;
			real const t45 = sqrtf(105.0f);
			real const t50 = sqrtf(21.0f);
			real const t51 = t36 * t50;
			real const t53 = 5.0f * t21;
			real const t54 = -1.0f + t53;
			real const t58 = sqrtf(7.0f);
			real const t64 = t2 * x;
			real const t69 = t2 * z;
			real const t73 = t30 - 3.0f * t31;

			out[9] = -t38 * y * t40 * t2 / 8.0f;
			out[10] = t45 * t2 * t14 * z / 2.0f;
			out[11] = -t51 * t2 * y * t54 / 8.0f;
			out[12] = t58 * z * (t53 - 3.0f) * t2 / 4.0f;
			out[13] = -t51 * t64 * t54 / 8.0f;
			out[14] = t45 * t32 * t69 / 4.0f;
			out[15] = -t38 * x * t73 * t2 / 8.0f;
		}
	}

	return out;
}

/* fr is the rotation matrix of one band: 3x3, then 5x5, then 7x7 */
real *sh_rotate(real *out, unsigned long order, real_matrix3x3 const *matrix, real const *in)
{
	unsigned long const uorder = order;
	real const r00 = matrix->forward.i;
	real const r10 = matrix->forward.j;
	real const r20 = matrix->forward.k;
	real const r01 = matrix->left.i;
	real const r11 = matrix->left.j;
	real const r21 = matrix->left.k;
	real const r02 = matrix->up.i;
	real const r12 = matrix->up.j;
	real const r22 = matrix->up.k;
	real fr[49];

	out[0] = in[0];
	fr[0] = r11;
	fr[1] = -r12;
	fr[2] = r10;
	fr[3] = -r21;
	fr[4] = r22;
	fr[5] = -r20;
	fr[6] = r01;
	fr[7] = -r02;
	fr[8] = r00;
	SH_MATH_UTILITY::simp_mat_mul(3, fr, in + 1, out + 1);
	if (uorder > 2)
	{
		real const t7 = sqrtf(15.0f);
		real const t8 = sqrtf(5.0f);
		real const t9 = t7 * t8;
		real const t34 = r01 * r00;
		real const t40 = r11 * r10;
		real const t44 = r01 * r02;
		real const t50 = r11 * r12;
		real const t54 = r02 * r02;
		real const t56 = r22 * r22;
		real const t57 = r12 * r12;
		real const t60 = r00 * r02;
		real const t66 = r10 * r12;
		real const t70 = r00 * r00;
		real const t73 = r21 * r21;
		real const t76 = r20 * r20;
		real const t79 = r10 * r10;
		real const t82 = r01 * r01;
		real const t85 = r11 * r11;
		fr[0] = r01 * r10 + r11 * r00;
		fr[1] = -r01 * r12 - r11 * r02;
		fr[2] = t9 * r02 * r12 / 5.0f;
		fr[3] = -r00 * r12 - r10 * r02;
		fr[4] = r00 * r10 - r01 * r11;
		fr[5] = -r11 * r20 - r21 * r10;
		fr[6] = r11 * r22 + r21 * r12;
		fr[7] = -t9 * r12 * r22 / 5.0f;
		fr[8] = r10 * r22 + r20 * r12;
		fr[9] = r11 * r21 - r10 * r20;
		fr[10] = -t9 * t34 / 15.0f + 2.0f / 15.0f * t9 * r21 * r20 - t9 * t40 / 15.0f;
		fr[11] = t9 * t44 / 15.0f - 2.0f / 15.0f * t9 * r21 * r22 + t9 * t50 / 15.0f;
		fr[12] = -t54 / 2.0f + t56 - t57 / 2.0f;
		fr[13] = t9 * t60 / 15.0f - 2.0f / 15.0f * t9 * r20 * r22 + t9 * t66 / 15.0f;
		fr[14] = -t9 * t70 / 30.0f - t9 * t73 / 15.0f + t9 * t76 / 15.0f - t9 * t79 / 30.0f + t9 * t82 / 30.0f + t9 * t85 / 30.0f;
		fr[15] = -r21 * r00 - r01 * r20;
		fr[16] = r21 * r02 + r01 * r22;
		fr[17] = -t9 * r02 * r22 / 5.0f;
		fr[18] = r20 * r02 + r00 * r22;
		fr[19] = r01 * r21 - r00 * r20;
		fr[20] = t34 - t40;
		fr[21] = -t44 + t50;
		fr[22] = t9 * t54 / 10.0f - t9 * t57 / 10.0f;
		fr[23] = -t60 + t66;
		fr[24] = t70 / 2.0f + t85 / 2.0f - t79 / 2.0f - t82 / 2.0f;
		SH_MATH_UTILITY::simp_mat_mul(5, fr, in + 4, out + 4);
		if (uorder > 3)
		{
			real const t1 = r01 * r01;
			real const t2 = t1 * r11;
			real const t4 = r01 * r00;
			real const t5 = t4 * r10;
			real const t7 = r00 * r00;
			real const t8 = r11 * t7;
			real const t10 = r10 * r10;
			real const t11 = r11 * t10;
			real const t13 = r11 * r11;
			real const t14 = t13 * r11;
			real const t17 = sqrtf(2.0f);
			real const t18 = sqrtf(35.0f);
			real const t19 = t17 * t18;
			real const t20 = sqrtf(105.0f);
			real const t21 = t19 * t20;
			real const t22 = r01 * r10;
			real const t23 = t22 * r02;
			real const t25 = r11 * r10;
			real const t26 = t25 * r12;
			real const t28 = r11 * r00;
			real const t29 = t28 * r02;
			real const t31 = t4 * r12;
			real const t34 = sqrtf(21.0f);
			real const t35 = t18 * t34;
			real const t36 = r02 * r02;
			real const t37 = r11 * t36;
			real const t40 = r12 * r12;
			real const t41 = r11 * t40;
			real const t44 = r01 * r02;
			real const t45 = t44 * r12;
			real const t49 = sqrtf(7.0f);
			real const t50 = t49 * r12;
			real const t51 = t50 * t36;
			real const t55 = t49 * t40 * r12;
			real const t59 = r00 * r02;
			real const t60 = t59 * r12;
			real const t63 = r10 * t36;
			real const t66 = r10 * t40;
			real const t70 = r01 * r11;
			real const t71 = t70 * r02;
			real const t74 = t20 * t1;
			real const t75 = t74 * r12;
			real const t78 = t20 * t10;
			real const t79 = t78 * r12;
			real const t82 = r00 * r10;
			real const t83 = t82 * r02;
			real const t86 = t20 * t7;
			real const t87 = t86 * r12;
			real const t90 = t20 * t13;
			real const t91 = t90 * r12;
			real const t95 = t10 * r10;
			real const t97 = t4 * r11;
			real const t99 = r10 * t13;
			real const t101 = t7 * r10;
			real const t103 = r10 * t1;
			real const t110 = r21 * r00;
			real const t116 = r11 * r20;
			real const t118 = r21 * r10;
			real const t121 = r01 * r20;
			real const t126 = t20 * t17;
			real const t127 = t126 * t34;
			real const t128 = r11 * r02;
			real const t134 = r21 * r02;
			real const t138 = t20 * t49;
			real const t143 = r10 * r02;
			real const t149 = r20 * r02;
			real const t154 = r00 * r20;
			real const t156 = r10 * r20;
			real const t158 = r11 * r21;
			real const t160 = r01 * r21;
			real const t175 = r20 * r20;
			real const t186 = r21 * r21;
			real const t198 = r21 * r20;
			real const t214 = r22 * r22;
			real const t223 = t17 * t34;
			real const t247 = t20 * t186;
			real const t258 = t20 * t175;
			real const t287 = t49 * t17;
			real const t288 = t18 * r21;
			real const t289 = t288 * t10;
			real const t292 = t287 * t18;
			real const t293 = t4 * r20;
			real const t299 = t25 * r20;
			real const t303 = t18 * t13 * r21;
			real const t307 = t18 * t1 * r21;
			real const t310 = t288 * t7;
			real const t321 = t4 * r22;
			real const t324 = t121 * r02;
			real const t327 = t110 * r02;
			real const t330 = t25 * r22;
			real const t333 = t118 * r12;
			real const t336 = t116 * r12;
			real const t340 = t287 * t34;
			real const t341 = t44 * r22;
			real const t344 = t34 * r21;
			real const t349 = r11 * r12 * r22;
			real const t352 = t344 * t36;
			real const t355 = t344 * t40;
			real const t359 = r22 * t40;
			real const t361 = r22 * t36;
			real const t366 = r10 * r12 * r22;
			real const t369 = t59 * r22;
			real const t372 = t34 * r20;
			real const t373 = t372 * t36;
			real const t376 = t372 * t40;
			real const t383 = t156 * r12;
			real const t386 = t1 * r22;
			real const t389 = t160 * r02;
			real const t392 = t7 * r22;
			real const t395 = t13 * r22;
			real const t398 = t10 * r22;
			real const t401 = t154 * r02;
			real const t404 = t158 * r12;
			real const t418 = t18 * r20;
			real const t419 = t418 * t1;
			real const t425 = t418 * t13;
			real const t428 = t4 * r21;
			real const t432 = t18 * t7 * r20;
			real const t436 = t18 * t10 * r20;
			real const t439 = t25 * r21;
			real const t443 = t28 * r10;
			real const t449 = r01 * t13;
			real const t452 = r01 * t7;
			real const t458 = t1 * r01;
			real const t464 = r01 * t10;
			real const t468 = t4 * r02;
			real const t477 = t25 * r02;
			real const t480 = t22 * r12;
			real const t486 = t28 * r12;
			real const t492 = r01 * t36;
			real const t494 = t128 * r12;
			real const t496 = r01 * t40;
			real const t500 = t49 * r02;
			real const t501 = t500 * t40;
			real const t505 = t49 * t36 * r02;
			real const t512 = t143 * r12;
			real const t515 = r00 * t36;
			real const t517 = r00 * t40;
			real const t525 = t90 * r02;
			real const t531 = t74 * r02;
			real const t534 = t70 * r12;
			real const t537 = t78 * r02;
			real const t543 = t86 * r02;
			real const t546 = t82 * r12;
			real const t553 = t22 * r11;
			real const t559 = t7 * r00;
			real const t562 = r00 * t1;
			real const t565 = r00 * t13;
			real const t571 = r00 * t10;
			fr[0] = -0.75f * t2 + 1.5f * t5 + 0.75f * t8 - 0.75f * t11 + t14 / 4.0f;
			fr[1] = -t21 * t23 / 70.0f + t21 * t26 / 70.0f - t21 * t29 / 70.0f - t21 * t31 / 70.0f;
			fr[2] = t35 * t37 / 28.0f - t35 * t41 / 28.0f + t35 * t45 / 14.0f;
			fr[3] = -3.0f / 28.0f * t19 * t51 + t19 * t55 / 28.0f;
			fr[4] = t35 * t60 / 14.0f + t35 * t63 / 28.0f - t35 * t66 / 28.0f;
			fr[5] = t21 * t71 / 70.0f + t19 * t75 / 140.0f + t19 * t79 / 140.0f - t21 * t83 / 70.0f - t19 * t87 / 140.0f - t19 * t91 / 140.0f;
			fr[6] = -t95 / 4.0f - 1.5f * t97 + 0.75f * t99 + 0.75f * t101 - 0.75f * t103;
			fr[7] = t21 * t70 * r21 / 70.0f - t21 * t22 * r20 / 70.0f - t21 * t110 * r10 / 70.0f - t21 * t28 * r20 / 70.0f;
			fr[8] = t116 * r02 + t118 * r02 + t22 * r22 + t121 * r12 + t110 * r12 + t28 * r22;
			fr[9] = -t127 * t128 * r22 / 42.0f - t127 * r01 * r12 * r22 / 42.0f - t127 * t134 * r12 / 42.0f;
			fr[10] = t138 * r02 * r12 * r22 / 7.0f;
			fr[11] = -t127 * t143 * r22 / 42.0f - t127 * r00 * r12 * r22 / 42.0f - t127 * t149 * r12 / 42.0f;
			fr[12] = t82 * r22 + t154 * r12 + t156 * r02 - t158 * r02 - t160 * r12 - t70 * r22;
			fr[13] = t21 * t22 * r21 / 70.0f + t21 * t121 * r11 / 70.0f - t21 * t82 * r20 / 70.0f + t21 * t28 * r21 / 70.0f;
			fr[14] = -t35 * t8 / 140.0f + t35 * r11 * t175 / 35.0f - 3.0f / 140.0f * t35 * t11 + 2.0f / 35.0f * t35 * t118 * r20 + t35 * t2 / 140.0f - t35 * r11 * t186 / 35.0f + t35 * t14 / 140.0f - t35 * t5 / 70.0f;
			fr[15] = -2.0f / 105.0f * t127 * t118 * r22 - 2.0f / 105.0f * t127 * t198 * r12 + t127 * t29 / 210.0f - 2.0f / 105.0f * t127 * t116 * r22 + t127 * t31 / 210.0f + t127 * t26 / 70.0f + t127 * t23 / 210.0f;
			fr[16] = r11 * t214 - 0.75f * t41 + 2.0f * r21 * r12 * r22 - t45 / 2.0f - t37 / 4.0f;
			fr[17] = t223 * t55 / 28.0f + t223 * t51 / 28.0f - t223 * t50 * t214 / 7.0f;
			fr[18] = -t63 / 4.0f + 2.0f * r20 * r12 * r22 - 0.75f * t66 + r10 * t214 - t60 / 2.0f;
			fr[19] = t223 * t79 / 140.0f + 2.0f / 105.0f * t127 * t158 * r22 - t223 * t91 / 140.0f + t223 * t247 * r12 / 105.0f - t223 * t75 / 420.0f - 2.0f / 105.0f * t127 * t156 * r22 + t127 * t83 / 210.0f - t223 * t258 * r12 / 105.0f - t127 * t71 / 210.0f + t223 * t87 / 420.0f;
			fr[20] = -2.0f / 35.0f * t35 * t116 * r21 + t35 * t103 / 140.0f + t35 * t97 / 70.0f - t35 * t101 / 140.0f + t35 * r10 * t175 / 35.0f + 3.0f / 140.0f * t35 * t99 - t35 * r10 * t186 / 35.0f - t35 * t95 / 140.0f;
			fr[21] = 3.0f / 140.0f * t287 * t289 + 3.0f / 70.0f * t292 * t293 - 3.0f / 70.0f * t287 * t288 * t175 + 3.0f / 70.0f * t292 * t299 - 3.0f / 140.0f * t287 * t303 - 3.0f / 140.0f * t287 * t307 + 3.0f / 140.0f * t287 * t310 + t287 * t18 * t186 * r21 / 70.0f;
			fr[22] = 2.0f / 35.0f * t138 * t198 * r22 - t138 * t321 / 35.0f - t138 * t324 / 35.0f - t138 * t327 / 35.0f - t138 * t330 / 35.0f - t138 * t333 / 35.0f - t138 * t336 / 35.0f;
			fr[23] = t340 * t341 / 14.0f - t287 * t344 * t214 / 14.0f + t340 * t349 / 14.0f + t287 * t352 / 28.0f + t287 * t355 / 28.0f;
			fr[24] = -1.5f * t359 - 1.5f * t361 + t214 * r22;
			fr[25] = t340 * t366 / 14.0f + t340 * t369 / 14.0f + t287 * t373 / 28.0f + t287 * t376 / 28.0f - t287 * t372 * t214 / 14.0f;
			fr[26] = -t138 * t383 / 35.0f + t138 * t386 / 70.0f + t138 * t389 / 35.0f - t138 * t392 / 70.0f + t138 * t395 / 70.0f - t138 * t398 / 70.0f - t138 * t401 / 35.0f + t138 * t404 / 35.0f + t138 * t175 * r22 / 35.0f - t138 * t186 * r22 / 35.0f;
			fr[27] = -t287 * t18 * t175 * r20 / 70.0f - 3.0f / 140.0f * t287 * t419 + 3.0f / 70.0f * t287 * t418 * t186 - 3.0f / 140.0f * t287 * t425 - 3.0f / 70.0f * t292 * t428 + 3.0f / 140.0f * t287 * t432 + 3.0f / 140.0f * t287 * t436 - 3.0f / 70.0f * t292 * t439;
			fr[28] = -t35 * t443 / 70.0f - t35 * r01 * t186 / 35.0f + t35 * t449 / 140.0f - 3.0f / 140.0f * t35 * t452 + t35 * r01 * t175 / 35.0f + t35 * t458 / 140.0f + 2.0f / 35.0f * t35 * t110 * r20 - t35 * t464 / 140.0f;
			fr[29] = t127 * t468 / 70.0f - 2.0f / 105.0f * t127 * t198 * r02 - 2.0f / 105.0f * t127 * t110 * r22 + t127 * t477 / 210.0f + t127 * t480 / 210.0f - 2.0f / 105.0f * t127 * t121 * r22 + t127 * t486 / 210.0f;
			fr[30] = 2.0f * t134 * r22 - 0.75f * t492 - t494 / 2.0f - t496 / 4.0f + r01 * t214;
			fr[31] = t223 * t501 / 28.0f + t223 * t505 / 28.0f - t223 * t500 * t214 / 7.0f;
			fr[32] = -t512 / 2.0f + r00 * t214 - 0.75f * t515 - t517 / 4.0f + 2.0f * t149 * r22;
			fr[33] = -t223 * t258 * r02 / 105.0f - t223 * t525 / 420.0f + 2.0f / 105.0f * t127 * t160 * r22 - t223 * t531 / 140.0f - t127 * t534 / 210.0f + t223 * t537 / 420.0f - 2.0f / 105.0f * t127 * t154 * r22 + t223 * t543 / 140.0f + t127 * t546 / 210.0f + t223 * t247 * r02 / 105.0f;
			fr[34] = t35 * t553 / 70.0f - t35 * r00 * t186 / 35.0f - t35 * t559 / 140.0f + 3.0f / 140.0f * t35 * t562 + t35 * t565 / 140.0f + t35 * r00 * t175 / 35.0f - t35 * t571 / 140.0f - 2.0f / 35.0f * t35 * t121 * r21;
			fr[35] = t126 * t289 / 140.0f - t126 * t310 / 140.0f + t126 * t307 / 140.0f + t21 * t299 / 70.0f - t21 * t293 / 70.0f - t126 * t303 / 140.0f;
			fr[36] = t321 + t324 + t327 - t330 - t336 - t333;
			fr[37] = t126 * t355 / 84.0f - t126 * t352 / 84.0f - t127 * t341 / 42.0f + t127 * t349 / 42.0f;
			fr[38] = t138 * t361 / 14.0f - t138 * t359 / 14.0f;
			fr[39] = -t127 * t369 / 42.0f + t127 * t366 / 42.0f - t126 * t373 / 84.0f + t126 * t376 / 84.0f;
			fr[40] = -t398 / 2.0f + t395 / 2.0f - t386 / 2.0f + t392 / 2.0f - t389 - t383 + t401 + t404;
			fr[41] = -t126 * t432 / 140.0f + t126 * t419 / 140.0f + t126 * t436 / 140.0f + t21 * t428 / 70.0f - t126 * t425 / 140.0f - t21 * t439 / 70.0f;
			fr[42] = 0.75f * t452 - 0.75f * t464 - 1.5f * t443 + 0.75f * t449 - t458 / 4.0f;
			fr[43] = t21 * t477 / 70.0f + t21 * t480 / 70.0f - t21 * t468 / 70.0f + t21 * t486 / 70.0f;
			fr[44] = -t35 * t494 / 14.0f + t35 * t492 / 28.0f - t35 * t496 / 28.0f;
			fr[45] = -t19 * t505 / 28.0f + 3.0f / 28.0f * t19 * t501;
			fr[46] = -t35 * t512 / 14.0f - t35 * t517 / 28.0f + t35 * t515 / 28.0f;
			fr[47] = t21 * t546 / 70.0f + t19 * t531 / 140.0f - t19 * t543 / 140.0f - t19 * t525 / 140.0f + t19 * t537 / 140.0f - t21 * t534 / 70.0f;
			fr[48] = -0.75f * t571 + 0.75f * t565 - 0.75f * t562 + 1.5f * t553 + t559 / 4.0f;
			SH_MATH_UTILITY::simp_mat_mul(7, fr, in + 9, out + 9);
		}
	}

	return out;
}

real *sh_rotate_z(real *out, unsigned long order, real angle, real const *in)
{
	unsigned long const uorder = order;
	real const fAng = angle;
	real rf[49];
	real const t1 = cosf(fAng);
	real const t2 = sinf(fAng);
	rf[0] = t1;
	rf[1] = 0.0f;
	rf[2] = t2;
	rf[3] = 0.0f;
	rf[4] = 1.0f;
	rf[5] = 0.0f;
	rf[6] = -t2;
	rf[7] = 0.0f;
	rf[8] = t1;
	out[0] = in[0];
	SH_MATH_UTILITY::simp_mat_mul(3, rf, in + 1, out + 1);
	if (uorder > 2)
	{
		for (long j = 0; j < 25; j++)
		{
			rf[j] = 0.0f;
		}

		real const t1 = sinf(fAng);
		real const t2 = t1 * t1;
		real const t3 = cosf(fAng);
		real const t4 = t3 * t3;
		real const t5 = -t2 + t4;
		real const t7 = 2.0f * t3 * t1;
		rf[0] = t5;
		rf[4] = t7;
		rf[6] = t3;
		rf[8] = t1;
		rf[12] = 1.0f;
		rf[16] = -t1;
		rf[18] = t3;
		rf[20] = -t7;
		rf[24] = t5;
		SH_MATH_UTILITY::simp_mat_mul(5, rf, in + 4, out + 4);
		if (uorder > 3)
		{
			for (long j = 0; j < 49; j++)
			{
				rf[j] = 0.0f;
			}

			real const t1 = cosf(fAng);
			real const t2 = t1 * t1;
			real const t4 = sinf(fAng);
			real const t5 = t4 * t4;
			real const t8 = t2 * t1 - 3.0f * t1 * t5;
			real const t12 = 3.0f * t4 * t2 - t5 * t4;
			real const t13 = -t5 + t2;
			real const t15 = 2.0f * t1 * t4;
			rf[0] = t8;
			rf[6] = t12;
			rf[8] = t13;
			rf[12] = t15;
			rf[16] = t1;
			rf[18] = t4;
			rf[24] = 1.0f;
			rf[30] = -t4;
			rf[32] = t1;
			rf[36] = -t15;
			rf[40] = t13;
			rf[42] = -t12;
			rf[48] = t8;
			SH_MATH_UTILITY::simp_mat_mul(7, rf, in + 9, out + 9);
		}
	}

	return out;
}

real *sh_scale(real *out, unsigned long out_length, unsigned long order, real const *in, unsigned long in_length, real scale)
{
	match_assert(THIS_FILE, 481, out_length >= order*order && in_length >= order*order);

	real const fscale = scale;
	unsigned long const num_coeff = order * order;
	unsigned long i;

	for (i = 0; i < num_coeff; i++)
	{
		out[i] = fscale * in[i];
	}

	return out;
}

real *sh_add(real *out, unsigned long out_length, unsigned long order, real const *pa, unsigned long pa_length, real const *pb, unsigned long pb_length)
{
	match_assert(THIS_FILE, 496, out_length >= order*order && pa_length >= order*order && pb_length >= order*order);

	unsigned long const num_coeff = order * order;
	unsigned long i;

	for (i = 0; i < num_coeff; i++)
	{
		out[i] = pa[i] + pb[i];
	}

	return out;
}

real sh_dot(unsigned long order, real const *pa, unsigned long pa_length, real const *pb, unsigned long pb_length)
{
	match_assert(THIS_FILE, 509, pa_length >= order*order && pb_length >= order*order);

	unsigned long i;
	real ret_val = pa[0] * pb[0];
	unsigned long const num_coeff = order * order;

	for (i = 1; i < num_coeff; i++)
	{
		ret_val += pa[i] * pb[i];
	}

	return ret_val;
}

real sh_dot_order3(real const *pa, real const *pb)
{
	real result;

	__asm
	{
		mov ecx, pa
		mov edx, pb

		movlps xmm0, [ecx]
		movlps xmm1, [edx]
		movlps xmm2, [ecx + 10h]
		movlps xmm3, [edx + 10h]
		movhps xmm0, [ecx + 08h]
		movhps xmm1, [edx + 08h]
		movhps xmm2, [ecx + 18h]
		movhps xmm3, [edx + 18h]

		mulps xmm0, xmm1
		mulps xmm2, xmm3
		addps xmm0, xmm2
		movss xmm1, [ecx + 20h]
		movhlps xmm2, xmm0
		mulss xmm1, [edx + 20h]
		addps xmm0, xmm2
		addss xmm1, xmm0
		shufps xmm0, xmm0, 55h
		addss xmm0, xmm1

		movss result, xmm0
	}

	return result;
}

bool sh_eval_directional_light(unsigned long order, real_vector3d const *dir, real r_intensity, real g_intensity, real b_intensity, real *r_out, real *g_out, real *b_out)
{
	real tmp[16];

	sh_eval_direction(tmp, order, dir);
	real const fnorm = 3.141593f / SH_MATH_UTILITY::cos_wt_int(order);
	unsigned long const uorder = order;
	unsigned long i;
	real const r_scale = fnorm * r_intensity;
	for (i = 0; i < uorder * uorder; i++)
	{
		r_out[i] = tmp[i] * r_scale;
	}

	if (g_out != NULL)
	{
		real const g_scale = fnorm * g_intensity;
		for (i = 0; i < uorder * uorder; i++)
		{
			g_out[i] = tmp[i] * g_scale;
		}
	}

	if (b_out != NULL)
	{
		real const b_scale = fnorm * b_intensity;
		for (i = 0; i < uorder * uorder; i++)
		{
			b_out[i] = tmp[i] * b_scale;
		}
	}

	return true;
}

bool sh_eval_spherical_light(unsigned long order, real_vector3d const *pos, real radius, real r_intensity, real g_intensity, real b_intensity, real *r_out, real *g_out, real *b_out)
{
	real const dist = sqrtf(pos->i * pos->i + pos->j * pos->j + pos->k * pos->k);
	if (dist > radius)
	{
		real const cone_angle = (dist <= radius) ? _pi / 2.0f : asinf(radius / dist);
		real_vector3d dir;
		real tmp_rot_vec[16];
		real tmp_l0[4];
		dir.i = pos->i / dist;
		dir.j = pos->j / dist;
		dir.k = pos->k / dist;
		real const new_norm = 1.0f;
		SH_MATH_UTILITY::matrix4x4 mat;
		real_vector3d xvec;
		real_vector3d yvec;
		mat._31 = dir.i;
		mat._32 = dir.j;
		mat._33 = dir.k;
		set_real_vector3d(&xvec, 1.0f, 0.0f, 0.0f);
		set_real_vector3d(&yvec, 0.0f, 1.0f, 0.0f);
		real const fXDot = dot_product3d(&xvec, &dir);
		real const fYDot = dot_product3d(&yvec, &dir);
		unsigned long i;
		unsigned long j;
		if (fabs(fXDot) < fabs(fYDot))
		{
			cross_product3d(&dir, &xvec, &yvec);
			scale_vector3d(&yvec, 1.0f / magnitude3d(&yvec), &yvec);
			cross_product3d(&yvec, &dir, &xvec);
		}
		else
		{
			cross_product3d(&yvec, &dir, &yvec);
			scale_vector3d(&yvec, 1.0f / magnitude3d(&yvec), &yvec);
			cross_product3d(&yvec, &dir, &xvec);
		}

		mat._11 = xvec.i;
		mat._12 = xvec.j;
		mat._13 = xvec.k;
		mat._21 = yvec.i;
		mat._22 = yvec.j;
		mat._23 = yvec.k;
		SH_MATH_UTILITY::build_light_rot_vec(order, &mat, tmp_rot_vec);
		SH_MATH_UTILITY::compute_cap_int(order, cone_angle, tmp_l0);

		unsigned long const uorder = order;
		for (i = 0; i < uorder; i++)
		{
			unsigned long const num_coefs = 2 * i + 1;
			unsigned long const start = i * i;
			real const fval = tmp_l0[i] * r_intensity * new_norm;
			for (j = 0; j < num_coefs; j++)
			{
				r_out[start + j] = tmp_rot_vec[start + j] * fval;
			}
		}

		if (g_out != NULL)
		{
			for (i = 0; i < uorder; i++)
			{
				unsigned long const num_coefs = 2 * i + 1;
				unsigned long const start = i * i;
				real const fval = tmp_l0[i] * g_intensity * new_norm;
				for (j = 0; j < num_coefs; j++)
				{
					g_out[start + j] = tmp_rot_vec[start + j] * fval;
				}
			}
		}

		if (b_out != NULL)
		{
			for (i = 0; i < uorder; i++)
			{
				unsigned long const num_coefs = 2 * i + 1;
				unsigned long const start = i * i;
				real const fval = tmp_l0[i] * b_intensity * new_norm;
				for (j = 0; j < num_coefs; j++)
				{
					b_out[start + j] = tmp_rot_vec[start + j] * fval;
				}
			}
		}

		return true;
	}
	else
	{
		return false;
	}
}

bool sh_eval_cone_light(unsigned long order, real_vector3d const *pdir, real radius, real r_intensity, real g_intensity, real b_intensity, real *r_out, real *g_out, real *b_out)
{
	if (radius < _real_epsilon)
	{
		return sh_eval_directional_light(order, pdir, r_intensity, g_intensity, b_intensity, r_out, g_out, b_out);
	}
	else
	{
		real tmp_rot_vec[16];
		real tmp_l0[4];

		/* radius is an angle: half the opening of the cone, in radians */
		real const cone_angle = radius;
		real const fAngCheck = MIN(cone_angle, _pi / 2.0f);
		real const new_norm = 1.0f / (sinf(fAngCheck) * sinf(fAngCheck));
		SH_MATH_UTILITY::matrix4x4 mat;
		real_vector3d xvec;
		real_vector3d yvec;
		mat._31 = pdir->i;
		mat._32 = pdir->j;
		mat._33 = pdir->k;
		set_real_vector3d(&xvec, 1.0f, 0.0f, 0.0f);
		set_real_vector3d(&yvec, 0.0f, 1.0f, 0.0f);
		real const xdot = dot_product3d(&xvec, pdir);
		real const ydot = dot_product3d(&yvec, pdir);
		unsigned long i;
		unsigned long j;
		if (fabs(xdot) < fabs(ydot))
		{
			cross_product3d(pdir, &xvec, &yvec);
			scale_vector3d(&yvec, 1.0f / magnitude3d(&yvec), &yvec);
			cross_product3d(&yvec, pdir, &xvec);
		}
		else
		{
			cross_product3d(pdir, &yvec, &yvec);
			scale_vector3d(&yvec, 1.0f / magnitude3d(&yvec), &yvec);
			cross_product3d(&yvec, pdir, &xvec);
		}

		mat._11 = xvec.i;
		mat._12 = xvec.j;
		mat._13 = xvec.k;
		mat._21 = yvec.i;
		mat._22 = yvec.j;
		mat._23 = yvec.k;
		SH_MATH_UTILITY::build_light_rot_vec(order, &mat, tmp_rot_vec);
		SH_MATH_UTILITY::compute_cap_int(order, cone_angle, tmp_l0);

		unsigned long const uorder = order;
		for (i = 0; i < uorder; i++)
		{
			unsigned long const num_coefs = 2 * i + 1;
			unsigned long const start = i * i;
			real const fval = tmp_l0[i] * r_intensity * new_norm;
			for (j = 0; j < num_coefs; j++)
			{
				r_out[start + j] = tmp_rot_vec[start + j] * fval;
			}
		}

		if (g_out != NULL)
		{
			for (i = 0; i < uorder; i++)
			{
				unsigned long const num_coefs = 2 * i + 1;
				unsigned long const start = i * i;
				real const fval = tmp_l0[i] * g_intensity * new_norm;
				for (j = 0; j < num_coefs; j++)
				{
					g_out[start + j] = tmp_rot_vec[start + j] * fval;
				}
			}
		}

		if (b_out != NULL)
		{
			for (i = 0; i < uorder; i++)
			{
				unsigned long const num_coefs = 2 * i + 1;
				unsigned long const start = i * i;
				real const fval = tmp_l0[i] * b_intensity * new_norm;
				for (j = 0; j < num_coefs; j++)
				{
					b_out[start + j] = tmp_rot_vec[start + j] * fval;
				}
			}
		}
	}

	return true;
}

bool sh_eval_hemisphere_light(unsigned long order, real_vector3d const *pdir, real_rgb_color const &top, real_rgb_color const &bottom, real *r_out, real *g_out, real *b_out)
{
	real tmp_rot_vec[16];
	real tmp_l0[4];
	real const new_norm = 1.5f;
	SH_MATH_UTILITY::matrix4x4 mat;
	real_vector3d xvec;
	real_vector3d yvec;
	mat._31 = pdir->i;
	mat._32 = pdir->j;
	mat._33 = pdir->k;
	set_real_vector3d(&xvec, 1.0f, 0.0f, 0.0f);
	set_real_vector3d(&yvec, 0.0f, 1.0f, 0.0f);
	real const xdot = dot_product3d(&xvec, pdir);
	real const ydot = dot_product3d(&yvec, pdir);
	unsigned long i;
	unsigned long j;
	if (fabs(xdot) < fabs(ydot))
	{
		cross_product3d(pdir, &xvec, &yvec);
		scale_vector3d(&yvec, 1.0f / magnitude3d(&yvec), &yvec);
		cross_product3d(&yvec, pdir, &xvec);
	}
	else
	{
		cross_product3d(pdir, &yvec, &yvec);
		scale_vector3d(&yvec, 1.0f / magnitude3d(&yvec), &yvec);
		cross_product3d(&yvec, pdir, &xvec);
	}

	mat._11 = xvec.i;
	mat._12 = xvec.j;
	mat._13 = xvec.k;
	mat._21 = yvec.i;
	mat._22 = yvec.j;
	mat._23 = yvec.k;
	SH_MATH_UTILITY::build_light_rot_vec(2, &mat, tmp_rot_vec);

	unsigned long const uorder = order;
	real fa;
	real avrg;
	fa = top.red;
	avrg = (top.red + bottom.red) * 0.5f;
	tmp_l0[0] = avrg * 2.0f * sqrtf(_pi);
	tmp_l0[1] = (fa - avrg) * 2.0f * sqrtf(_pi / 3.0f);
	for (i = 0; i < 2; i++)
	{
		unsigned long const num_coefs = 2 * i + 1;
		unsigned long const cstart = i * i;
		real const fval = tmp_l0[i] * new_norm;
		for (j = 0; j < num_coefs; j++)
		{
			r_out[cstart + j] = tmp_rot_vec[cstart + j] * fval;
		}
	}

	for (; i < uorder; i++)
	{
		unsigned long const num_coefs = 2 * i + 1;
		unsigned long const cstart = i * i;
		for (j = 0; j < num_coefs; j++)
		{
			r_out[cstart + j] = 0.0f;
		}
	}

	if (g_out != NULL)
	{
		fa = top.green;
		avrg = (top.green + bottom.green) * 0.5f;
		tmp_l0[0] = avrg * 2.0f * sqrtf(_pi);
		tmp_l0[1] = (fa - avrg) * 2.0f * sqrtf(_pi / 3.0f);
		for (i = 0; i < 2; i++)
		{
			unsigned long const num_coefs = 2 * i + 1;
			unsigned long const cstart = i * i;
			real const fval = tmp_l0[i] * new_norm;
			for (j = 0; j < num_coefs; j++)
			{
				g_out[cstart + j] = tmp_rot_vec[cstart + j] * fval;
			}
		}

		for (; i < uorder; i++)
		{
			unsigned long const num_coefs = 2 * i + 1;
			unsigned long const cstart = i * i;
			for (j = 0; j < num_coefs; j++)
			{
				g_out[cstart + j] = 0.0f;
			}
		}
	}

	if (b_out != NULL)
	{
		fa = top.blue;
		avrg = (top.blue + bottom.blue) * 0.5f;
		tmp_l0[0] = avrg * 2.0f * sqrtf(_pi);
		tmp_l0[1] = (fa - avrg) * 2.0f * sqrtf(_pi / 3.0f);
		for (i = 0; i < 2; i++)
		{
			unsigned long const num_coefs = 2 * i + 1;
			unsigned long const cstart = i * i;
			real const fval = tmp_l0[i] * new_norm;
			for (j = 0; j < num_coefs; j++)
			{
				b_out[cstart + j] = tmp_rot_vec[cstart + j] * fval;
			}
		}

		for (; i < uorder; i++)
		{
			unsigned long const num_coefs = 2 * i + 1;
			unsigned long const cstart = i * i;
			for (j = 0; j < num_coefs; j++)
			{
				b_out[cstart + j] = 0.0f;
			}
		}
	}

	return true;
}
