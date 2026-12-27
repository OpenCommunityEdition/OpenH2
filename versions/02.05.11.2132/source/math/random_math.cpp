/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "math/convex_hulls.h"
#include "math/random_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\math\\random_math.cpp"

#define RANDOM_SEED_DEBUG_FILE_NAME "d:\\rsdbg.txt"
#define RANDOM_DIRECTION_TABLE_SIZE 1026

enum
{
	RANDOM_DIRECTION_TABLE_GEOSPHERE_SEGMENT_COUNT = 16
};

/* ---------- prototypes */

static void generate_random_direction_table(void);

/* ---------- globals */

static long global_random_seed_allow_use_count;
static unsigned long global_local_random_seed;
static unsigned long global_random_seed;
#if defined(_XBOX) && defined(DEBUG)
static FILE *random_seed_debug_file;
static bool random_seed_debug_log_enabled;
#endif

/* Written by generate_random_direction_table(). */
static real_vector3d const random_direction_table[RANDOM_DIRECTION_TABLE_SIZE] =
{
#include "math/random_direction_table.inl"
};

/* ---------- public code */

void random_math_initialize(void)
{
	*get_global_local_random_seed_address() = get_number_suitable_for_initializing_random_seed();
#ifdef DEBUG
	global_random_seed_allow_use_count = 0;
#endif

	generate_random_direction_table();

#if defined(_XBOX) && defined(DEBUG)
	random_seed_debug_file = fopen(RANDOM_SEED_DEBUG_FILE_NAME, "w");
	if (random_seed_debug_file)
	{
		fprintf(random_seed_debug_file, "code reference function: %s at address: %x\n", "random_math_initialize", random_math_initialize);
		fflush(random_seed_debug_file);
	}
#endif
}

void random_math_dispose(void)
{
#if defined(_XBOX) && defined(DEBUG)
	if (random_seed_debug_file)
	{
		fclose(random_seed_debug_file);
		random_seed_debug_file = NULL;
	}
#endif
}

long get_number_suitable_for_initializing_random_seed(void)
{
	long initial_seed_value = system_milliseconds() ^ system_seconds() ^ rand();

	return initial_seed_value;
}

unsigned long *get_global_random_seed_address(void)
{
#ifdef DEBUG
	if (!game_in_editor())
	{
		match_vassert(THIS_FILE, 112, global_random_seed_allow_use_count > 0, "someone is using the global random number generator when they shouldn't be");
	}
#endif

	return &global_random_seed;
}

void set_random_seed(unsigned long seed)
{
	*get_global_random_seed_address() = seed;
}

unsigned long get_random_seed(void)
{
	unsigned long seed = global_random_seed;

	return seed;
}

unsigned long *get_global_local_random_seed_address(void)
{
	return &global_local_random_seed;
}

#ifdef DEBUG
void global_random_seed_allow_use(void)
{
	global_random_seed_allow_use_count++;
}

void global_random_seed_disallow_use(void)
{
	match_vassert(THIS_FILE, 153, global_random_seed_allow_use_count > 0, "unmatched call to global_random_seed_disallow() somewhere");
	global_random_seed_allow_use_count--;
}
#endif

bool global_random_seed_usable(void)
{
	return global_random_seed_allow_use_count > 0;
}

#if defined(_XBOX) && defined(DEBUG)

void random_seed_debug_log(bool enable)
{
	random_seed_debug_log_enabled = enable;

	if (enable && !random_seed_debug_file)
	{
		random_seed_debug_file = fopen(RANDOM_SEED_DEBUG_FILE_NAME, "w");
		if (random_seed_debug_file)
		{
			fprintf(random_seed_debug_file, "code reference function: %s at address: %x\n", "random_math_initialize", random_math_initialize);
			fflush(random_seed_debug_file);
		}
	}
}

void random_seed_debug(unsigned long *seed, char const *function, char const *source_file, unsigned long source_line)
{
	if (random_seed_debug_log_enabled && seed == &global_random_seed)
	{
		char const *source_directory = "source\\";
		char const *source_name = strstr(source_file, source_directory);

		source_name = source_name == NULL ? source_file : source_name + strlen_debug(source_directory);
		fprintf(random_seed_debug_file, "time=%5ld seed= 0x%08lX %-20s %s,#%d\n",
			game_time_get(), *seed, function, source_name, source_line);
		fflush(random_seed_debug_file);
	}
}

void random_seed_debug_out_of_sync(void)
{
	if (random_seed_debug_file)
	{
		fprintf(random_seed_debug_file, "!!! networking detected out-of-sync at game-tick #%ld\n", game_time_get());
		fflush(random_seed_debug_file);
	}
}

#endif

real_vector3d *_random_direction3d(unsigned long *seed, char const *source_file, unsigned long source_line, real_vector3d *direction)
{
	short index = _random_range(seed, source_file, source_line, 0, RANDOM_DIRECTION_TABLE_SIZE);

	match_assert(THIS_FILE, 238, index>=0 && index<RANDOM_DIRECTION_TABLE_SIZE);
	*direction = random_direction_table[index];

	return direction;
}

void _random_orientation(unsigned long *seed, char const *source_file, unsigned long source_line, real_vector3d *forward, real_vector3d *up)
{
	real yaw = _real_random(seed, source_file, source_line) * (2.0f * _pi);
	real pitch = _real_random(seed, source_file, source_line) * _pi - 0.5f * _pi;
	real roll = _real_random(seed, source_file, source_line) * (2.0f * _pi);
	real cosine_yaw = cosine(yaw);
	real sine_yaw = sine(yaw);
	real cosine_pitch = cosine(pitch);
	real sine_pitch = sine(pitch);

	forward->i = cosine_pitch * cosine_yaw;
	forward->j = cosine_pitch * sine_yaw;
	forward->k = sine_pitch;
	up->i = -sine_pitch * cosine_yaw;
	up->j = -sine_pitch * sine_yaw;
	up->k = cosine_pitch;
	yaw_vectors(up, forward, (sine(roll)), (cosine(roll)));
}

real_vector3d *_random_vector_in_cone3d(unsigned long *seed, char const *source_file, unsigned long source_line, real_vector3d const *axis, real inner_cone_angle, real outer_cone_angle, real_vector3d *result)
{
	real_vector3d random_vector;
	real_vector3d random_axis;

	*result = *axis;
	_random_direction3d(seed, source_file, source_line, &random_vector);
	cross_product3d(axis, &random_vector, &random_axis);
	if (normalize3d(&random_axis) > 0.0f)
	{
		real error_angle = _real_random_range(seed, source_file, source_line, inner_cone_angle, outer_cone_angle);

		rotate_vector_about_axis(result, &random_axis, sine(error_angle), cosine(error_angle));
	}

	return result;
}

/* ---------- private code */

/* Checks the table against the geosphere it was made from, and writes a new one if they differ. */
static void generate_random_direction_table(void)
{
	geosphere *random_direction_geosphere = geosphere_new(RANDOM_DIRECTION_TABLE_GEOSPHERE_SEGMENT_COUNT);
	bool rebuild_random_direction_table = false;

	match_assert(THIS_FILE, 308, random_direction_geosphere);
	match_assert(THIS_FILE, 309, RANDOM_DIRECTION_TABLE_SIZE == random_direction_geosphere->vertex_count);

	rebuild_random_direction_table = random_direction_geosphere->vertex_count != RANDOM_DIRECTION_TABLE_SIZE;
	if (!rebuild_random_direction_table)
	{
		real const *src = (real const *)random_direction_table;
		real const *dst = (real const *)random_direction_geosphere->vertices;
		real max_delta = 0.0f;
		long itr;

		for (itr = 0; itr < 3 * RANDOM_DIRECTION_TABLE_SIZE; itr++)
		{
			max_delta = MAX(max_delta, fabs(*src - *dst));
			src++;
			dst++;
		}

		if (max_delta > 0.00001f)
		{
			rebuild_random_direction_table = true;
		}
	}

	if (rebuild_random_direction_table)
	{
		FILE *stream = fopen("d:\\random_math.cpp.tables", "w");
		long table_index;

		fprintf(stream, "#define RANDOM_DIRECTION_TABLE_SIZE %d\n", random_direction_geosphere->vertex_count);
		fprintf(stream, "real_vector3d random_direction_table[RANDOM_DIRECTION_TABLE_SIZE] = \n");
		fprintf(stream, "{\n");
		for (table_index = 0; table_index < RANDOM_DIRECTION_TABLE_SIZE; table_index++)
		{
			fprintf(stream, "{ %ff, %ff, %ff }",
				random_direction_geosphere->vertices[table_index].x,
				random_direction_geosphere->vertices[table_index].y,
				random_direction_geosphere->vertices[table_index].z);
			if (table_index + 1 < RANDOM_DIRECTION_TABLE_SIZE)
			{
				fprintf(stream, ",");
			}
			fprintf(stream, "\n");
		}
		fprintf(stream, "}\n");
		fclose(stream);
		match_assert(THIS_FILE, 355, !rebuild_random_direction_table);
	}

	geosphere_dispose(random_direction_geosphere);
}
