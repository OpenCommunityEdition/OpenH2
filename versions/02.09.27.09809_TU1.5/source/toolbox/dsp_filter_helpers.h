#ifndef __DSP_FILTER_HELPERS_H__
#define __DSP_FILTER_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_iir_filter_type
{
	_iir_filter_type_low_pass = 0,
	_iir_filter_type_high_pass,
	_iir_filter_type_band_pass_constant_skirt_gain,
	_iir_filter_type_band_pass_constant_peak_gain,
	_iir_filter_type_notch,
	_iir_filter_type_all_pass,
	k_number_of_iir_filter_types
};

/* ---------- types */

/* y[n] = b0 * x[n] + b1 * x[n - 1] + b2 * x[n - 2] + a1 * y[n - 1] + a2 * y[n - 2] */
struct s_biquad_filter
{
	real a1;
	real a2;
	real b0;
	real b1;
	real b2;
};

/* ---------- prototypes */

/* The frequency is a fraction of the sample rate. */
void calculate_biquad_filter(s_biquad_filter *out_biquad_filter, e_iir_filter_type filter_type, real frequency, real q);

/* The frequency is a fraction of half the sample rate. */
real calculate_biquad_frequency_response(s_biquad_filter const *biquad_filter, real normalized_frequency);
void calculate_biquad_frequency_response_spectrum(s_biquad_filter const *biquad_filter, real *out_frequency_response, long frequency_response_length);

#endif // __DSP_FILTER_HELPERS_H__
