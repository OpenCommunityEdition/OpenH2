/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "math/convex_hulls.h"
#include "math/random_math.h"
#include "saved_games/game_state.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\math\\random_math.cpp"

#define RANDOM_DIRECTION_TABLE_SIZE 1026

enum
{
	DEFAULT_RANDOM_SEED = 30888,
	RANDOM_DIRECTION_TABLE_GEOSPHERE_SEGMENT_COUNT = 16
};

/* ---------- types */

struct s_random_math_globals
{
	unsigned long random_seed;
	unsigned long local_random_seed;
};

/* ---------- prototypes */

static void generate_random_direction_table(void);

/* ---------- globals */

static s_file_reference random_seed_debug_file;
static long random_seed_allow_use_count;
static s_random_math_globals *random_globals;
static bool random_seed_debug_file_open;

/* Written by generate_random_direction_table(). */
static real_vector3d const random_direction_table[RANDOM_DIRECTION_TABLE_SIZE] =
{
#include "math/random_direction_table.inl"
};

/* ---------- public code */

void random_math_initialize(void)
{
	random_globals = (s_random_math_globals *)game_state_malloc("random math", "globals", sizeof(s_random_math_globals));
	match_assert(THIS_FILE, 131, random_globals);

	random_globals->random_seed = DEFAULT_RANDOM_SEED;
	random_globals->local_random_seed = generate_random_seed();
#ifdef DEBUG
	random_seed_allow_use_count = 0;

	generate_random_direction_table();
#endif
}

void random_math_dispose(void)
{
	if (random_seed_debug_file_open)
	{
		file_close(&random_seed_debug_file);
		random_seed_debug_file_open = false;
	}
}

unsigned long generate_random_seed(void)
{
	unsigned long initial_seed_value = system_milliseconds() ^ system_seconds() ^ rand();

	return initial_seed_value;
}

void set_random_seed(unsigned long seed)
{
	*get_random_seed_address() = seed;
}

unsigned long get_random_seed(void)
{
	match_assert(THIS_FILE, 146, random_globals);

	return random_globals->random_seed;
}

unsigned long *get_random_seed_address(void)
{
#ifdef DEBUG
	if (!game_in_editor())
	{
		match_vassert(THIS_FILE, 127, random_seed_allow_use_count > 0, "someone is using the global random number generator when they shouldn't be");
	}
#endif
	match_assert(THIS_FILE, 153, random_globals);

	return &random_globals->random_seed;
}

void set_local_random_seed(unsigned long seed)
{
	*get_local_random_seed_address() = seed;
}

unsigned long get_local_random_seed(void)
{
	match_assert(THIS_FILE, 146, random_globals);

	return random_globals->local_random_seed;
}

unsigned long *get_local_random_seed_address(void)
{
	match_assert(THIS_FILE, 153, random_globals);

	return &random_globals->local_random_seed;
}

#ifdef DEBUG
void random_seed_allow_use(void)
{
	random_seed_allow_use_count++;
}

void random_seed_disallow_use(void)
{
	match_vassert(THIS_FILE, 171, random_seed_allow_use_count > 0, "unmatched call to random_seed_disallow() somewhere");
	random_seed_allow_use_count--;
}
#endif

bool random_seed_usable(void)
{
	return random_seed_allow_use_count > 0;
}

void random_seed_debug_log_begin(game_options const *options)
{
	random_seed_debug_log_end();
	match_assert(THIS_FILE, 192, !random_seed_debug_file_open);

	switch (options->game_mode)
	{
	case _game_mode_campaign:
	case _game_mode_multiplayer:
		if (game_is_networked() && !game_is_distributed())
		{
			char filename[256];
			char datestring[256];
			char mapname[8];

			system_get_date_and_time(datestring, NUMBEROF(datestring), true);
			csstrnzcpy(mapname, tag_name_strip_path(options->scenario_path), NUMBEROF(mapname));
			csnzprintf(filename, NUMBEROF(filename), "rand_%s_%s_m%d.txt", mapname, datestring, options->dump_machine_index);

			if (create_report_file_reference(&random_seed_debug_file, filename) && file_create(&random_seed_debug_file))
			{
				unsigned long error_code;

				random_seed_debug_file_open = file_open(&random_seed_debug_file,
					FLAG(_permission_write_bit) | FLAG(_permission_write_append_bit) | FLAG(_permission_write_allow_read_bit),
					&error_code);
			}

			if (!random_seed_debug_file_open)
			{
				error(_error_silent, "### ERROR couldn't create random seed debug file %s", filename);
			}
		}
		break;
	}

	if (random_seed_debug_file_open)
	{
		file_printf(&random_seed_debug_file, "code reference function: %s at address: %x\n", "random_math_initialize", random_math_initialize);
	}
}

void random_seed_debug_log_end(void)
{
	if (random_seed_debug_file_open)
	{
		file_close(&random_seed_debug_file);
		random_seed_debug_file_open = false;
	}
}

void random_seed_debug(unsigned long *random_seed_address, char const *random_type, char const *random_purpose, char const *source_file, unsigned long source_line)
{
	if (random_seed_debug_file_open && random_seed_address == &random_globals->random_seed)
	{
		char const *source_directory = "source\\";
		char const *source_name = strstr(source_file, source_directory);

		source_name = source_name == NULL ? source_file : source_name + strlen_debug(source_directory);
		file_printf(&random_seed_debug_file, "time=%5ld seed= 0x%08lX %-20s %-20s %s,#%d\n",
			game_time_get(), *random_seed_address, random_type, random_purpose == NULL ? "" : random_purpose, source_name, source_line);
	}
}

void random_seed_debug_out_of_sync(void)
{
	if (random_seed_debug_file_open)
	{
		file_printf(&random_seed_debug_file, "!!! networking detected out-of-sync at game-tick #%ld\n", game_time_get());
	}
}

real_vector3d *_random_direction3d(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d *direction)
{
	short index = _random_range(seed, purpose, source_file, source_line, 0, RANDOM_DIRECTION_TABLE_SIZE);

	match_assert(THIS_FILE, 300, index>=0 && index<RANDOM_DIRECTION_TABLE_SIZE);
	*direction = random_direction_table[index];

	return direction;
}

void _random_orientation(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d *forward, real_vector3d *up)
{
	real yaw = _real_random(seed, purpose, source_file, source_line) * k_full_circle;
	real pitch = _real_random(seed, purpose, source_file, source_line) * k_half_circle - k_quarter_circle;
	real roll = _real_random(seed, purpose, source_file, source_line) * k_full_circle;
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
	/* The parentheses make the compiler pass the results through a register. */
	yaw_vectors(up, forward, (sine(roll)), (cosine(roll)));
}

real_vector3d *_random_vector_in_cone3d(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d const *axis, real inner_cone_angle, real outer_cone_angle, real_vector3d *result)
{
	real_vector3d random_vector;
	real_vector3d random_axis;

	*result = *axis;
	_random_direction3d(seed, purpose, source_file, source_line, &random_vector);
	cross_product3d(axis, &random_vector, &random_axis);
	if (normalize3d(&random_axis) > 0.0f)
	{
		real error_angle = _real_random_range(seed, purpose, source_file, source_line, inner_cone_angle, outer_cone_angle);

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

	match_assert(THIS_FILE, 372, random_direction_geosphere);
	match_assert(THIS_FILE, 373, RANDOM_DIRECTION_TABLE_SIZE == random_direction_geosphere->vertex_count);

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

		match_vwarn(THIS_FILE, 402, false, "random direction table must be rebuilt, please use the automatically generated file");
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
		match_assert(THIS_FILE, 421, !rebuild_random_direction_table);
	}

	geosphere_dispose(random_direction_geosphere);
}
