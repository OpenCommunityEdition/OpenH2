#pragma once
typedef union __declspec(intrin_type) __declspec(align(16)) __m128 { float m128_f32[4]; } __m128;
extern "C" __m128 _mm_set_ss(float);
extern "C" int _mm_cvt_ss2si(__m128);
extern "C" __m128 _mm_loadu_ps(float const *);
extern "C" void _mm_storeu_ps(float *, __m128);
