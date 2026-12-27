/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"
#include "tool/extract_lpc_data.h"

#include <boost/bind.hpp>
#include <boost/shared_ptr.hpp>

#include <algorithm>
#include <complex>
#include <deque>
#include <functional>
#include <iterator>
#include <math.h>
#include <numeric>
#include <vector>

/* ---------- constants */

#define THIS_FILE ".\\extract_lpc_data.cpp"

enum
{
	k_lpc_weight_count = 12,
	k_lpc_filters_per_second = 30,
	k_lpc_spectrum_size = 32
};

/* the pitch of the buzz that the filters are applied to */
#define SYNTHESIZED_FREQUENCY 220.0f

/* ---------- prototypes/SOUND_AIFF.CPP */

bool sound_file_aiff_write(s_file_reference *file, sound_file_info const *info, long size, void const *buffer);

/* ---------- structures */

struct s_autocorrelation
{
	s_autocorrelation(short const *samples_begin, short const *samples_end) :
		begin(samples_begin),
		end(samples_end)
	{
	}

	double get_value(int lag)
	{
		double sum = 0.0;
		short const *samples_end = end - lag;

		for (short const *sample = begin; sample != samples_end; sample++)
		{
			sum += sample[0] * sample[lag];
		}

		return sum / (end - begin);
	}

	short const *begin;
	short const *end;
};

/* Takes from every sample what the one before predicts. */
struct s_sample_difference
{
	s_sample_difference(short const *samples_begin, short const *samples_end) :
		last_sample(0)
	{
		s_autocorrelation autocorrelation(samples_begin, samples_end);
		real power = (real)autocorrelation.get_value(0);

		coefficient = autocorrelation.get_value(1) / power;
	}

	short operator()(short sample)
	{
		short result = (short)(sample - last_sample * coefficient);

		last_sample = sample;

		return result;
	}

	short last_sample;
	double coefficient;
};

/* Adds up what it is given. The code shows a structure with nothing but the sum, handed over by value; its name and that of accumulate_products are ours. */
struct s_running_sum
{
	s_running_sum() :
		sum(0.0)
	{
	}

	void operator()(double value)
	{
		sum += value;
	}

	double sum;
};

/* An iterator over the numbers themselves, for the algorithms of the library. */
class counting_iterator : public std::iterator<std::forward_iterator_tag, int, int>
{
public:
	counting_iterator(int value) :
		value(value)
	{
	}

	int const& operator*() const
	{
		return value;
	}

	counting_iterator& operator++()
	{
		++value;

		return *this;
	}

	bool operator==(counting_iterator const& other) const
	{
		return value == other.value;
	}

	bool operator!=(counting_iterator const& other) const
	{
		return !(*this == other);
	}

private:
	int value;
};

/* Predicts a sample from the ones before it (linear predictive coding). */
class c_lpc_filter
{
public:
	c_lpc_filter(int weight_count, unsigned int spectrum_size, short const *samples_begin, short const *samples_end);

	void synthesize(short const *samples_begin, short const *samples_end, short *output_samples, int scale) const;

private:
	std::vector<double> m_weights;
	std::vector<double> m_autocorrelation_values;
	std::vector<std::complex<double> > m_spectrum;
	real m_gain;
	real m_error;
};

class c_lpc_data
{
public:
	c_lpc_data(s_file_reference *file, int weight_count, int filters_per_second);

private:
	std::deque<boost::shared_ptr<c_lpc_filter> > m_filters;
	std::vector<short> samples;
	int m_weight_count;
	int m_filters_per_second;
	sound_file_info m_sound_info;
	long m_sound_size;
	int m_samples_per_filter;
};

/* ---------- prototypes */

void compute_autocorrelation(short const *samples_begin, short const *samples_end, std::vector<double> *output_values);
real compute_lpc_weights(std::vector<double> const &autocorrelation_values, std::vector<double> *output_weights);
void compute_lpc_spectrum(std::vector<double> const &weights, std::vector<std::complex<double> > *output_spectrum);

/* ---------- private code */

template <typename t_iterator0, typename t_iterator1, typename t_function>
static double accumulate_products(t_iterator0 begin0, t_iterator0 end0, t_iterator1 begin1, t_function function)
{
	for (; begin0 != end0; ++begin0, ++begin1)
	{
		function(*begin0 * *begin1);
	}

	return function.sum;
}

/* ---------- code */

void extract_lpc_data_argv(char **argv)
{
	char const *name = argv[0];
	s_file_reference file;

	file_reference_create(&file, 0);
	file_reference_add_directory(&file, "data");
	file_reference_set_name(&file, name);

	c_lpc_data data(&file, k_lpc_weight_count, k_lpc_filters_per_second);
}

void compute_autocorrelation(short const *samples_begin, short const *samples_end, std::vector<double> *output_values)
{
	match_assert(THIS_FILE, 237, output_values);

	std::vector<double> &autocorrelation_values = *output_values;
	s_autocorrelation auto_calc(samples_begin, samples_end);

	int value_count = autocorrelation_values.size();
	std::transform(counting_iterator(0), counting_iterator(value_count), autocorrelation_values.begin(), boost::bind(&s_autocorrelation::get_value, &auto_calc, _1));

	int count = autocorrelation_values.size();

	for (int i = 0; i < count; i++)
	{
		double val = 0.0;

		for (short const *sample = samples_begin; sample != samples_end - i; sample++)
		{
			val += sample[0] * sample[i];
		}

		val *= 1.0 / (samples_end - samples_begin);

		match_assert(THIS_FILE, 263, realcmp(autocorrelation_values[i], val));
	}
}

/* The recursion of Levinson and Durbin. Returns the error that is left. */
real compute_lpc_weights(std::vector<double> const &autocorrelation_values, std::vector<double> *output_weights)
{
	match_assert(THIS_FILE, 273, output_weights);

	int num_weights = output_weights->size();

	match_assert(THIS_FILE, 278, num_weights+1==autocorrelation_values.size());

	double error = autocorrelation_values[0];
	std::vector<double> old_weights(num_weights, 0.0);

	if (valid_real((real)error) && error > 0.0)
	{
		real initial_error = (real)error;

		for (int i = 0; i < num_weights; i++)
		{
			double last_error;
			double reflection;

			old_weights.swap(*output_weights);

			reflection = (autocorrelation_values[i + 1] + (-accumulate_products(old_weights.begin(), old_weights.begin() + i, autocorrelation_values.rend() - i - 1, s_running_sum()))) / error;
			(*output_weights)[i] = reflection;
			std::transform(old_weights.begin(), old_weights.begin() + i, std::reverse_iterator<std::vector<double>::iterator>(old_weights.begin() + i), output_weights->begin(), boost::bind(std::plus<double>(), _1, boost::bind(std::multiplies<double>(), -reflection, _2)));

			last_error = error;
			error = (1.0 - reflection * reflection) * error;

			match_warn(THIS_FILE, 320, error/last_error<=1+_real_epsilon);
			match_warn(THIS_FILE, 321, error/initial_error>=0 && error/initial_error<=1);
		}

		match_assert(THIS_FILE, 324, initial_error/error>=0);
	}

	return (real)error;
}

void compute_lpc_spectrum(std::vector<double> const &weights, std::vector<std::complex<double> > *output_spectrum)
{
	match_assert(THIS_FILE, 379, output_spectrum);

	int spectrum_size = output_spectrum->size();

	for (int i = 1; i <= spectrum_size; i++)
	{
		int weight_count = weights.size();
		std::complex<double> z_sum(0.0, 0.0);
		std::complex<double> z_val = std::exp(std::complex<double>(0.0, i * _pi / (double)spectrum_size));

		for (int j = 0; j < weight_count; j++)
		{
			z_sum += weights[j] * std::pow(z_val, -(j + 1));
		}

		(*output_spectrum)[i - 1] = 1.0 / (1.0 - z_sum);
	}
}

/* ---------- code/c_lpc_filter */

c_lpc_filter::c_lpc_filter(int weight_count, unsigned int spectrum_size, short const *samples_begin, short const *samples_end) :
	m_weights(weight_count, 0.0),
	m_autocorrelation_values(weight_count + 1, 0.0),
	m_spectrum(spectrum_size, std::complex<double>(0.0, 0.0)),
	m_gain(0.0f)
{
	{
		std::vector<short> filtered_samples(samples_end - samples_begin);

		std::transform(samples_begin, samples_end, filtered_samples.begin(), s_sample_difference(samples_begin, samples_end));
		compute_autocorrelation(&filtered_samples[0], &filtered_samples[filtered_samples.size()], &m_autocorrelation_values);
	}

	m_error = compute_lpc_weights(m_autocorrelation_values, &m_weights);
	m_gain = (real)sqrt(m_autocorrelation_values[0] / m_error);
	compute_lpc_spectrum(m_weights, &m_spectrum);
}

void c_lpc_filter::synthesize(short const *samples_begin, short const *samples_end, short *output_samples, int scale) const
{
	std::vector<int> previous_output(m_weights.size());

	for (short const *sample = samples_begin; sample != samples_end; sample++, output_samples++)
	{
		double prediction = std::inner_product(previous_output.rbegin(), previous_output.rend(), m_weights.begin(), 0.0);
		double predicted_sample = *sample + prediction;

		predicted_sample /= (real)scale * m_gain;
		previous_output.erase(previous_output.begin());

		int value = (int)predicted_sample;

		previous_output.push_back(value);

		*output_samples = (short)PIN(value, SHORT_MIN, SHORT_MAX);
	}
}

/* ---------- code/c_lpc_data */

/* Nothing calls it and the linker dropped it, but it is why the object has _random_range. Inferred from the unoptimized tool
of Halo 2 Vista (August 2007), which still has it, in line 449; the name is ours. */
short random_noise_sample(void)
{
	return local_random_range(NULL, -512, 511);
}

c_lpc_data::c_lpc_data(s_file_reference *file, int weight_count, int filters_per_second) :
	m_weight_count(weight_count),
	m_filters_per_second(filters_per_second)
{
	sound_file_info_get(&m_sound_info, file);
	sound_raw_sample_data_get(file, &m_sound_info, &m_sound_size, NULL);
	samples.resize((m_sound_size + 1) / sizeof(short));
	sound_raw_sample_data_get(file, &m_sound_info, &m_sound_size, &samples[0]);

	std::vector<short> synthesized_samples(samples.size());
	short const *sample_start = &samples[0];

	m_samples_per_filter = m_filters_per_second ? m_sound_info.samples_per_second / m_filters_per_second : m_sound_info.samples_per_second;

	for (unsigned int i = 0; i < synthesized_samples.size(); i++)
	{
		real period = m_sound_info.samples_per_second / SYNTHESIZED_FREQUENCY;

		synthesized_samples[i] = (short)((fmodf((real)(int)i, period) / (period + period) - 1.0f) * 32767.0f);
	}

	for (unsigned int offset = 0; offset < samples.size(); offset += m_samples_per_filter)
	{
		short const *sample_input_start = sample_start + offset;
		int filter_sample_length = MIN(samples.size() - offset, (unsigned int)m_samples_per_filter);

		match_assert(THIS_FILE, 467, sample_input_start-sample_start<samples.size());
		match_assert(THIS_FILE, 468, sample_input_start+filter_sample_length-sample_start<=samples.size());

		if (filter_sample_length > 2 * m_weight_count)
		{
			array_template<short> window_samples;

			window_samples.resize(filter_sample_length);

			for (int sample_index = 0; sample_index < filter_sample_length; sample_index++)
			{
				/* a Hamming window */
				real window = (real)cos(sample_index * (2.0f * _pi) / (real)(filter_sample_length - 1));

				window_samples.element(sample_index) = (short)((0.54f - window * 0.46f) * sample_input_start[sample_index]);
			}

			boost::shared_ptr<c_lpc_filter> filter(new c_lpc_filter(m_weight_count, k_lpc_spectrum_size, window_samples.begin(), window_samples.end()));

			m_filters.push_back(filter);

			short *synthesized_output_start = &synthesized_samples[0];
			short *sample_output_start = synthesized_output_start + offset;

			match_assert(THIS_FILE, 486, sample_output_start-synthesized_output_start<synthesized_samples.size());
			match_assert(THIS_FILE, 487, sample_output_start+filter_sample_length-synthesized_output_start<=synthesized_samples.size());

			filter->synthesize(sample_output_start, sample_output_start + filter_sample_length, sample_output_start, 1);
		}
	}

	{
		s_file_reference out_sound_file;

		file_reference_create(&out_sound_file, 0);
		file_reference_set_name(&out_sound_file, "test.aif");
		file_create(&out_sound_file);
		sound_file_aiff_write(&out_sound_file, &m_sound_info, m_sound_size, &synthesized_samples[0]);
	}
}
