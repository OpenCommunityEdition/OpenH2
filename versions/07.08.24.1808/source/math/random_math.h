#ifndef __RANDOM_MATH_H__
#define __RANDOM_MATH_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

#define RANDOM_A 1664525
#define RANDOM_C 1013904223

/* ---------- macros */

#ifndef DEBUG
#define random_seed_allow_use() ((void)0)
#define random_seed_disallow_use() ((void)0)
#endif

#define local_random(purpose) _random(get_local_random_seed_address(), (purpose), __FILE__, __LINE__)
#define local_random_boolean(purpose) _random_boolean(get_local_random_seed_address(), (purpose), __FILE__, __LINE__)
#define local_random_range(purpose, lower_bound, upper_bound) _random_range(get_local_random_seed_address(), (purpose), __FILE__, __LINE__, (lower_bound), (upper_bound))
#define local_real_random(purpose) _real_random(get_local_random_seed_address(), (purpose), __FILE__, __LINE__)
#define local_real_random_range(purpose, lower_bound, upper_bound) (_real_random_range(get_local_random_seed_address(), (purpose), __FILE__, __LINE__, (lower_bound), (upper_bound)))
#define local_random_direction3d(purpose, direction) _random_direction3d(get_local_random_seed_address(), (purpose), __FILE__, __LINE__, (direction))
#define random(purpose) _random(get_random_seed_address(), (purpose), __FILE__, __LINE__)
#define random_boolean(purpose) _random_boolean(get_random_seed_address(), (purpose), __FILE__, __LINE__)
#define random_range(purpose, lower_bound, upper_bound) _random_range(get_random_seed_address(), (purpose), __FILE__, __LINE__, (lower_bound), (upper_bound))
#define real_random(purpose) _real_random(get_random_seed_address(), (purpose), __FILE__, __LINE__)
#define real_random_range(purpose, lower_bound, upper_bound) _real_random_range(get_random_seed_address(), (purpose), __FILE__, __LINE__, (lower_bound), (upper_bound))
#define random_direction3d(purpose, direction) _random_direction3d(get_random_seed_address(), (purpose), __FILE__, __LINE__, (direction))
#define random_orientation(purpose, forward, up) _random_orientation(get_random_seed_address(), (purpose), __FILE__, __LINE__, (forward), (up))
#define random_vector_in_cone3d(purpose, axis, inner_cone_angle, outer_cone_angle, result) _random_vector_in_cone3d(get_random_seed_address(), (purpose), __FILE__, __LINE__, (axis), (inner_cone_angle), (outer_cone_angle), (result))

#define advance_random_seed(seed) (*(seed) = RANDOM_A * *(seed) + RANDOM_C)

/* ---------- forward declarations */

struct game_options;

/* ---------- prototypes */

void random_math_initialize(void);
void random_math_dispose(void);
unsigned long generate_random_seed(void);
void set_random_seed(unsigned long seed);
unsigned long get_random_seed(void);
unsigned long *get_random_seed_address(void);
void set_local_random_seed(unsigned long seed);
unsigned long get_local_random_seed(void);
unsigned long *get_local_random_seed_address(void);
bool random_seed_usable(void);
void random_seed_debug_log_begin(game_options const *options);
void random_seed_debug_log_end(void);
void random_seed_debug(unsigned long *random_seed_address, char const *random_type, char const *random_purpose, char const *source_file, unsigned long source_line);
void random_seed_debug_out_of_sync(void);
real_vector3d *_random_direction3d(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d *direction);
void _random_orientation(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d *forward, real_vector3d *up);
real_vector3d *_random_vector_in_cone3d(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d const *axis, real inner_cone_angle, real outer_cone_angle, real_vector3d *result);

inline unsigned short _random(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line);
inline bool _random_boolean(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line);
inline short _random_range(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, short lower_bound, short upper_bound);
inline real _real_random(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line);
inline real _real_random_range(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real lower_bound, real upper_bound);

#ifdef DEBUG
void random_seed_allow_use(void);
void random_seed_disallow_use(void);
#endif

/* ---------- inline code */

inline unsigned short _random(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line)
{
	match_header_line_base(140);

	match_assert("e:\\h2v\\main\\source\\math\\random_math.h", __LINE__Var + 1, seed);
	random_seed_debug(seed, "random", purpose, source_file, source_line);
	return (unsigned short)(advance_random_seed(seed) >> 16);
}

inline bool _random_boolean(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line)
{
	match_header_line_base(152);

	match_assert("e:\\h2v\\main\\source\\math\\random_math.h", __LINE__Var + 1, seed);
	random_seed_debug(seed, "random_boolean", purpose, source_file, source_line);
	return (advance_random_seed(seed) & FLAG(31)) > 0;
}

inline short _random_range(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, short lower_bound, short upper_bound)
{
	match_header_line_base(166);

	match_assert("e:\\h2v\\main\\source\\math\\random_math.h", __LINE__Var + 1, seed);
	random_seed_debug(seed, "random_range", purpose, source_file, source_line);
	return lower_bound + (((upper_bound - lower_bound) * (advance_random_seed(seed) >> 16)) >> 16);
}

inline real _real_random(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line)
{
	match_header_line_base(178);

	match_assert("e:\\h2v\\main\\source\\math\\random_math.h", __LINE__Var + 1, seed);
	random_seed_debug(seed, "real_random", purpose, source_file, source_line);
	return ((real)(advance_random_seed(seed) >> 16) * (1.0f / UNSIGNED_SHORT_MAX));
}

inline real _real_random_range(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real lower_bound, real upper_bound)
{
	match_header_line_base(192);

	match_assert("e:\\h2v\\main\\source\\math\\random_math.h", __LINE__Var + 1, seed);
	random_seed_debug(seed, "real_random_range", purpose, source_file, source_line);
	return lower_bound + (upper_bound - lower_bound) * ((real)(advance_random_seed(seed) >> 16) * (1.0f / UNSIGNED_SHORT_MAX));
}

#endif // __RANDOM_MATH_H__
