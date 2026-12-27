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
#include <fstream>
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

/* An iterator over the values themselves (numbers or pointers), for the algorithms of the library. */
template <typename t_type>
class counting_iterator : public std::iterator<std::forward_iterator_tag, t_type, int>
{
public:
	counting_iterator(t_type value) :
		value(value)
	{
	}

	t_type const& operator*() const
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
		return value != other.value;
	}

private:
	t_type value;
};

template <typename t_type>
inline counting_iterator<t_type> make_counting_iterator(t_type const& value)
{
	return counting_iterator<t_type>(value);
}

/* An output iterator that adds up everything that is written to it. Its name and those of the other templates here are ours. */
template <typename t_type>
class accumulating_iterator
{
public:
	typedef std::output_iterator_tag iterator_category;
	typedef void value_type;
	typedef void difference_type;
	typedef void distance_type;
	typedef void pointer;
	typedef void reference;

	accumulating_iterator(t_type const& initial_value) :
		sum(initial_value)
	{
	}

	accumulating_iterator& operator=(t_type const& value)
	{
		sum += value;

		return *this;
	}

	accumulating_iterator& operator*()
	{
		return *this;
	}

	accumulating_iterator& operator++()
	{
		return *this;
	}

	t_type const& get_value() const
	{
		return sum;
	}

private:
	t_type sum;
};

struct s_autocorrelation_sum
{
	s_autocorrelation_sum(int lag) :
		lag(lag)
	{
	}

	double operator()(double sum, short const *sample) const
	{
		return sum + sample[0] * sample[lag];
	}

	int lag;
};

struct s_autocorrelation
{
	s_autocorrelation(short const *samples_begin, short const *samples_end) :
		begin(samples_begin),
		end(samples_end)
	{
	}

	double get_value(int lag)
	{
		return std::accumulate(make_counting_iterator(begin), make_counting_iterator(end - lag), 0.0, s_autocorrelation_sum(lag)) / (end - begin);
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
		s_autocorrelation auto_calc(samples_begin, samples_end);

		real power = (real)auto_calc.get_value(0);
		real correlation = (real)auto_calc.get_value(1);

		coefficient = correlation / power;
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

/* ---------- code */

/* Nobody calls it, so the program has only the locale::id variables that its stream needs (num_put, codecvt and numpunct of char). That there is a function of this kind follows from
these; the function itself is a guess. */
static void write_values(char const *name, std::vector<double> const &values)
{
	std::ofstream file(name);

	for (unsigned long i = 0; i < values.size(); i++)
	{
		file << values[i] << "\n";
	}
}

void extract_lpc_data_argv(char **argv)
{
	s_file_reference sound_file;
	char const *name = argv[0];

	file_reference_create(&sound_file, 0);
	file_reference_add_directory(&sound_file, "data");
	file_reference_set_name(&sound_file, name);

	c_lpc_data extractor(&sound_file, k_lpc_weight_count, k_lpc_filters_per_second);
}

void compute_autocorrelation(short const *samples_begin, short const *samples_end, std::vector<double> *output_values)
{
	match_assert(THIS_FILE, 237, output_values);

	std::vector<double> &autocorrelation_values = *output_values;
	s_autocorrelation auto_calc(samples_begin, samples_end);

	std::transform(make_counting_iterator(0), make_counting_iterator<int>(autocorrelation_values.size()), autocorrelation_values.begin(), boost::bind(&s_autocorrelation::get_value, &auto_calc, _1));

	int i;
	int count = autocorrelation_values.size();

	for (i = 0; i < count; i++)
	{
		double val = std::accumulate(make_counting_iterator(samples_begin), make_counting_iterator(samples_end - i), 0.0, s_autocorrelation_sum(i)) / (samples_end - samples_begin);

		match_assert(THIS_FILE, 263, realcmp(autocorrelation_values[i], val));
	}
}

/* The recursion of Levinson and Durbin. Returns the error that is left. */
real compute_lpc_weights(std::vector<double> const &autocorrelation_values, std::vector<double> *output_weights)
{
	real residual_error = 0.0f; // not used; the name is ours

	match_assert(THIS_FILE, 273, output_weights);

	std::vector<double> &weights = *output_weights;
	int num_weights = weights.size();

	match_assert(THIS_FILE, 278, num_weights+1==autocorrelation_values.size());

	int i;
	int weight_count = num_weights;
	double error = autocorrelation_values[0];
	std::vector<double> old_weights(weight_count);

	if (valid_real((real)error) && error > 0.0)
	{
		real initial_error = (real)error;

		for (i = 0; i < weight_count; i++)
		{
			std::swap(old_weights, weights);

			double reflection = -std::transform(old_weights.begin(), old_weights.begin() + i, autocorrelation_values.rend() - i - 1, accumulating_iterator<double>(0.0), std::multiplies<double>()).get_value();

			reflection += autocorrelation_values[i + 1];
			reflection /= error;
			weights[i] = reflection;

			std::vector<double>::iterator end = old_weights.begin() + i;

			std::transform(old_weights.begin(), end, old_weights.rend() - i, weights.begin(), boost::bind(std::plus<double>(), _1, boost::bind(std::multiplies<double>(), -reflection, _2)));

			real last_error = (real)error;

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

	std::vector<std::complex<double> > &spectrum = *output_spectrum;
	int i;
	int spectrum_size = spectrum.size();

	for (i = 1; i <= spectrum_size; i++)
	{
		int j;
		int weight_count = weights.size();
		std::complex<double> z_sum(0.0, 0.0);
		std::complex<double> z_val(0.0, 0.0);

		z_val = std::exp(std::complex<double>(0.0, i * _pi / spectrum_size));

		for (j = 0; j < weight_count; j++)
		{
			z_sum += weights[j] * std::pow(z_val, -(j + 1));
		}

		spectrum[i - 1] = 1.0 / (1.0 - z_sum);
	}
}

/* ---------- code/c_lpc_filter */

c_lpc_filter::c_lpc_filter(int weight_count, unsigned int spectrum_size, short const *samples_begin, short const *samples_end) :
	m_weights(weight_count),
	m_autocorrelation_values(weight_count + 1),
	m_spectrum(spectrum_size),
	m_gain(0.0f)
{
	if (true)
	{
		std::vector<short> filtered_samples(samples_end - samples_begin);

		std::transform(samples_begin, samples_end, filtered_samples.begin(), s_sample_difference(samples_begin, samples_end));

		short const *filtered_begin = &filtered_samples[0];
		short const *filtered_end = filtered_begin + filtered_samples.size();

		compute_autocorrelation(filtered_begin, filtered_end, &m_autocorrelation_values);
	}
	else
	{
		compute_autocorrelation(samples_begin, samples_end, &m_autocorrelation_values);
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
		double predicted_sample = std::transform(previous_output.rbegin(), previous_output.rend(), m_weights.begin(), accumulating_iterator<double>(0.0), std::multiplies<double>()).get_value();

		predicted_sample = *sample + predicted_sample;
		predicted_sample /= scale * m_gain;
		previous_output.erase(previous_output.begin());
		previous_output.push_back((int)predicted_sample);

		*output_samples = (short)PIN((int)predicted_sample, SHORT_MIN, SHORT_MAX);
	}
}

/* ---------- code/c_lpc_data */

/* Nothing calls it; the name is ours. */
short random_noise_sample(void)
{
	return _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 449, -512, 511);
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
	short *synthesized_output_start = &synthesized_samples[0];
	short const *sample_start = &samples[0];

	m_samples_per_filter = m_filters_per_second ? m_sound_info.samples_per_second / m_filters_per_second : m_sound_info.samples_per_second;

	for (unsigned int i = 0; i < synthesized_samples.size(); i++)
	{
		real frequency = SYNTHESIZED_FREQUENCY;

		synthesized_samples[i] = (short)((fmod((real)(int)i, m_sound_info.samples_per_second / frequency) / (m_sound_info.samples_per_second / frequency * 2.0f) - 1.0f) * 32767.0f);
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
				window_samples.element(sample_index) = (short)(sample_input_start[sample_index] * (0.54f - cosine(sample_index * (2.0f * _pi) / (filter_sample_length - 1)) * 0.46f));
			}

			boost::shared_ptr<c_lpc_filter> filter(new c_lpc_filter(m_weight_count, k_lpc_spectrum_size, window_samples.begin(), window_samples.end()));

			m_filters.push_back(filter);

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
		sound_file_aiff_write(&out_sound_file, &m_sound_info, m_sound_size, synthesized_output_start);
	}
}
