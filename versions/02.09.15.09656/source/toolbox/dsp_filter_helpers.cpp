/* ---------- headers */

#include "cseries/cseries.h"
#include "toolbox/dsp_filter_helpers.h"
#include "math/real_math.h"

#include <complex>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\toolbox\\dsp_filter_helpers.cpp"

/* ---------- public code */

/* The formulas are those of Robert Bristow-Johnson's audio equalizer cookbook. */
void calculate_biquad_filter(s_biquad_filter *out_biquad_filter, e_iir_filter_type filter_type, real frequency, real q)
{
	match_assert(THIS_FILE, 19, out_biquad_filter);

	real omega = 2.0f * _pi * frequency;
	real sine_omega = sine(omega);
	real cosine_omega = cosine(omega);
	real alpha = sine_omega / (2.0f * MAX(q, 0.1f));
	real scale = 1.0f / (1.0f + alpha);

	out_biquad_filter->a1 = 2.0f * cosine_omega * scale;
	out_biquad_filter->a2 = -(1.0f - alpha) * scale;

	switch (filter_type)
	{
	case _iir_filter_type_low_pass:
		out_biquad_filter->b0 = (1.0f - cosine_omega) / 2.0f * scale;
		out_biquad_filter->b1 = (1.0f - cosine_omega) * scale;
		out_biquad_filter->b2 = (1.0f - cosine_omega) / 2.0f * scale;
		break;
	case _iir_filter_type_high_pass:
		out_biquad_filter->b0 = (1.0f + cosine_omega) / 2.0f * scale;
		out_biquad_filter->b1 = -(1.0f + cosine_omega) * scale;
		out_biquad_filter->b2 = (1.0f + cosine_omega) / 2.0f * scale;
		break;
	case _iir_filter_type_band_pass_constant_skirt_gain:
		out_biquad_filter->b0 = sine_omega / 2.0f * scale;
		out_biquad_filter->b1 = 0.0f;
		out_biquad_filter->b2 = -sine_omega / 2.0f * scale;
		break;
	case _iir_filter_type_band_pass_constant_peak_gain:
		out_biquad_filter->b0 = alpha * scale;
		out_biquad_filter->b1 = 0.0f;
		out_biquad_filter->b2 = -alpha * scale;
		break;
	case _iir_filter_type_notch:
		out_biquad_filter->b0 = scale;
		out_biquad_filter->b1 = -2.0f * cosine_omega * scale;
		out_biquad_filter->b2 = scale;
		break;
	case _iir_filter_type_all_pass:
		out_biquad_filter->b0 = (1.0f - alpha) * scale;
		out_biquad_filter->b1 = -2.0f * cosine_omega * scale;
		out_biquad_filter->b2 = (1.0f + alpha) * scale;
		break;
	}

	/* No coefficient may be larger than one. */
	real max_filter_coefficient = 0.0f;
	max_filter_coefficient = MAX(fabs(out_biquad_filter->a1), max_filter_coefficient);
	max_filter_coefficient = MAX(fabs(out_biquad_filter->a2), max_filter_coefficient);
	max_filter_coefficient = MAX(fabs(out_biquad_filter->b0), max_filter_coefficient);
	max_filter_coefficient = MAX(fabs(out_biquad_filter->b1), max_filter_coefficient);
	max_filter_coefficient = MAX(fabs(out_biquad_filter->b2), max_filter_coefficient);

	if (max_filter_coefficient > 1.0f)
	{
		out_biquad_filter->a1 /= max_filter_coefficient;
		out_biquad_filter->a2 /= max_filter_coefficient;
		out_biquad_filter->b0 /= max_filter_coefficient;
		out_biquad_filter->b1 /= max_filter_coefficient;
		out_biquad_filter->b2 /= max_filter_coefficient;
	}
}

real calculate_biquad_frequency_response(s_biquad_filter const *biquad_filter, real normalized_frequency)
{
	std::complex<real> z_point = std::exp(std::complex<real>(0.0f, _pi * normalized_frequency));
	std::complex<real> numerator = biquad_filter->b0 + biquad_filter->b1 * std::pow(z_point, -1) + biquad_filter->b2 * std::pow(z_point, -2);
	std::complex<real> denominator = 1.0f - biquad_filter->a1 * std::pow(z_point, -1) - biquad_filter->a2 * std::pow(z_point, -2);
	std::complex<real> frequency_response = numerator / denominator;

	return std::abs(frequency_response);
}

void calculate_biquad_frequency_response_spectrum(s_biquad_filter const *biquad_filter, real *out_frequency_response, long frequency_response_length)
{
	match_assert(THIS_FILE, 144, biquad_filter);
	match_assert(THIS_FILE, 145, out_frequency_response);
	match_assert(THIS_FILE, 146, frequency_response_length>=0);

	for (long i = 0; i < frequency_response_length; i++)
	{
		out_frequency_response[i] = calculate_biquad_frequency_response(biquad_filter, (real)i / (real)frequency_response_length);
	}
}
