/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "toolbox/dsp_filter_helpers.h"

#include <complex>

/* ---------- constants */

#define THIS_FILE "..\\toolbox\\dsp_filter_helpers.cpp"

/* ---------- code */

void calculate_biquad_filter(s_biquad_filter *out_biquad_filter, e_iir_filter_type filter_type, real frequency, real q)
{
	match_assert(THIS_FILE, 19, out_biquad_filter);

	real angle = frequency * (2.0f * _pi);
	real sine_angle = sine(angle);
	real cosine_angle = cosine(angle);
	real alpha = sine_angle / (2.0f * MAX(q, 0.1f));
	real scale = 1.0f / (1.0f + alpha);

	out_biquad_filter->a1 = 2.0f * cosine_angle * scale;
	out_biquad_filter->a2 = -(1.0f - alpha) * scale;

	switch (filter_type)
	{
	case _iir_filter_type_low_pass:
		out_biquad_filter->b0 = (1.0f - cosine_angle) / 2.0f * scale;
		out_biquad_filter->b1 = (1.0f - cosine_angle) * scale;
		out_biquad_filter->b2 = (1.0f - cosine_angle) / 2.0f * scale;
		break;

	case _iir_filter_type_high_pass:
		out_biquad_filter->b0 = (1.0f + cosine_angle) / 2.0f * scale;
		out_biquad_filter->b1 = -(1.0f + cosine_angle) * scale;
		out_biquad_filter->b2 = (1.0f + cosine_angle) / 2.0f * scale;
		break;

	case _iir_filter_type_band_pass_constant_skirt_gain:
		out_biquad_filter->b0 = sine_angle / 2.0f * scale;
		out_biquad_filter->b1 = 0.0f;
		out_biquad_filter->b2 = -sine_angle / 2.0f * scale;
		break;

	case _iir_filter_type_band_pass_constant_peak_gain:
		out_biquad_filter->b0 = alpha * scale;
		out_biquad_filter->b1 = 0.0f;
		out_biquad_filter->b2 = -alpha * scale;
		break;

	case _iir_filter_type_notch:
		out_biquad_filter->b0 = scale;
		out_biquad_filter->b1 = -2.0f * cosine_angle * scale;
		out_biquad_filter->b2 = scale;
		break;

	case _iir_filter_type_all_pass:
		out_biquad_filter->b0 = (1.0f - alpha) * scale;
		out_biquad_filter->b1 = -2.0f * cosine_angle * scale;
		out_biquad_filter->b2 = (1.0f + alpha) * scale;
		break;
	}

	real maximum = 0.0f;
	maximum = MAX(fabs(out_biquad_filter->a1), maximum);
	maximum = MAX(fabs(out_biquad_filter->a2), maximum);
	maximum = MAX(fabs(out_biquad_filter->b0), maximum);
	maximum = MAX(fabs(out_biquad_filter->b1), maximum);
	maximum = MAX(fabs(out_biquad_filter->b2), maximum);

	if (maximum > 1.0f)
	{
		out_biquad_filter->a1 /= maximum;
		out_biquad_filter->a2 /= maximum;
		out_biquad_filter->b0 /= maximum;
		out_biquad_filter->b1 /= maximum;
		out_biquad_filter->b2 /= maximum;
	}
}

real calculate_biquad_frequency_response(s_biquad_filter const *biquad_filter, real normalized_frequency)
{
	std::complex<real> frequency = std::exp(std::complex<real>(0.0f, normalized_frequency * _pi));
	std::complex<real> numerator = biquad_filter->b0 + biquad_filter->b1 * std::pow(frequency, -1) + biquad_filter->b2 * std::pow(frequency, -2);
	std::complex<real> denominator = 1.0f - biquad_filter->a1 * std::pow(frequency, -1) - biquad_filter->a2 * std::pow(frequency, -2);

	std::complex<real> filter_response = numerator / denominator;

	return std::abs(filter_response);
}

void calculate_biquad_frequency_response_spectrum(s_biquad_filter const *biquad_filter, real *out_frequency_response, long frequency_response_length)
{
	match_assert(THIS_FILE, 144, biquad_filter);
	match_assert(THIS_FILE, 145, out_frequency_response);
	match_assert(THIS_FILE, 146, frequency_response_length>=0);

	for (long index = 0; index < frequency_response_length; index++)
	{
		out_frequency_response[index] = calculate_biquad_frequency_response(biquad_filter, (real)index / (real)frequency_response_length);
	}
}
