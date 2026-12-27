/* ---------- headers */
#include "cseries/cseries_errors.h"

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "saved_games/game_state.h"

/* ---------- declarations */

struct s_file_reference;

struct game_options
{
	long game_mode;
	char unknown4[0xA8 - 4];
	wchar_t scenario_path[260];
	short initial_bsp_index;
	char unknown2B2[2];
	bool load_level_only;
	char dump_machine_index;
};

enum
{
	_game_mode_campaign = 1,
	_game_mode_multiplayer = 2,
	_permission_write_bit = 1,
	_permission_write_append_bit = 2,
	_permission_write_allow_read_bit = 3
};

extern "C" __declspec(dllimport) int rand(void);
extern "C" char *strstr(char const *string, char const *substring);
unsigned long system_milliseconds(void);
unsigned long system_seconds(void);
bool game_in_editor(void);
bool game_is_networked(void);
bool game_is_distributed(void);
bool game_is_playback(void);
void system_get_date_and_time(char *string, short max_length, bool filename_format);
wchar_t const *tag_name_strip_path(wchar_t const *name);
wchar_t *csstrnzcpy(wchar_t *s1, wchar_t const *s2, unsigned __int64 size);
s_file_reference *create_report_file_reference(s_file_reference *reference, char const *name);
bool file_create(s_file_reference *file);
bool file_open(s_file_reference *file, unsigned long flags, unsigned long *error_code);
bool file_close(s_file_reference *file);
void file_printf(s_file_reference *reference, char const *format, ...);
long game_time_get(void);
void determinism_debug_random_seed(unsigned long *seed, char const *type, char const *purpose, char const *file, unsigned long line);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\random_math.cpp"

#define RANDOM_DIRECTION_TABLE_SIZE 1026

enum
{
	DEFAULT_RANDOM_SEED = 30888
};

/* ---------- types */

struct s_random_math_globals
{
	unsigned long random_seed;
	unsigned long local_random_seed;
};

/* ---------- globals */

extern s_file_reference random_seed_debug_file;
static long random_seed_allow_use_count;
static s_random_math_globals *random_globals;
static bool random_seed_debug_file_open;

/* The vertices of a geosphere of 16 segments. */
extern real_vector3d const random_direction_table[RANDOM_DIRECTION_TABLE_SIZE];

/* ---------- public code */

void random_math_initialize(void)
{
	random_globals = (s_random_math_globals *)game_state_malloc("random math", "globals", sizeof(s_random_math_globals));
	match_assert(THIS_FILE, 64, random_globals);

	random_globals->random_seed = DEFAULT_RANDOM_SEED;
	random_globals->local_random_seed = generate_random_seed();
	random_seed_allow_use_count = 0;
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
	match_assert(THIS_FILE, 118, random_globals);

	return random_globals->random_seed;
}

unsigned long *get_random_seed_address(void)
{
	if (!game_in_editor())
	{
		match_vassert(THIS_FILE, 129, random_seed_allow_use_count > 0, "someone is using the global random number generator when they shouldn't be");
	}
	match_assert(THIS_FILE, 133, random_globals);

	return &random_globals->random_seed;
}

void set_local_random_seed(unsigned long seed)
{
	*get_local_random_seed_address() = seed;
}

unsigned long get_local_random_seed(void)
{
	match_assert(THIS_FILE, 148, random_globals);

	return random_globals->local_random_seed;
}

unsigned long *get_local_random_seed_address(void)
{
	match_assert(THIS_FILE, 155, random_globals);

	return &random_globals->local_random_seed;
}

void random_seed_allow_use(void)
{
	random_seed_allow_use_count++;
}

void random_seed_disallow_use(void)
{
	match_vassert(THIS_FILE, 173, random_seed_allow_use_count > 0, "unmatched call to random_seed_disallow() somewhere");
	random_seed_allow_use_count--;
}

bool random_seed_usable(void)
{
	return random_seed_allow_use_count > 0;
}

void random_seed_debug_log_begin(game_options const *options)
{
	random_seed_debug_log_end();
	match_assert(THIS_FILE, 194, !random_seed_debug_file_open);

	switch (options->game_mode)
	{
	case _game_mode_campaign:
	case _game_mode_multiplayer:
		if (game_is_networked() && (!game_is_distributed() || game_is_playback()))
		{
			char filename[256];
			char datestring[256];
			wchar_t mapname[8];

			system_get_date_and_time(datestring, NUMBEROF(datestring), true);
			csstrnzcpy(mapname, tag_name_strip_path(options->scenario_path), NUMBEROF(mapname));
			csnzprintf(filename, NUMBEROF(filename), "rand_%S_%s_m%d.txt", mapname, datestring, options->dump_machine_index);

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
		file_printf(&random_seed_debug_file, "code reference function: %s at address: %p\n", "random_math_initialize", random_math_initialize);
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
	if (random_seed_address == &random_globals->random_seed)
	{
		determinism_debug_random_seed(random_seed_address, random_type, random_purpose == NULL ? "" : random_purpose, source_file, source_line);
		if (random_seed_debug_file_open)
		{
			char const *source_directory = "source\\";
			char const *source_name = strstr(source_file, source_directory);

			source_name = source_name == NULL ? source_file : source_name + strlen_debug(source_directory);
			file_printf(&random_seed_debug_file, "time=%5ld seed= 0x%08lX %-20s %-20s %s,#%d\n",
				game_time_get(), *random_seed_address, random_type, random_purpose == NULL ? "" : random_purpose, source_name, source_line);
		}
	}
}

void random_seed_debug_out_of_sync(void)
{
	if (random_seed_debug_file_open)
	{
		file_printf(&random_seed_debug_file, "!!! networking detected out-of-sync at game-tick #%ld\n", game_time_get());
	}
}

real_vector3d *_random_direction3d(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d *__restrict direction)
{
	short index = _random_range(seed, purpose, source_file, source_line, 0, RANDOM_DIRECTION_TABLE_SIZE);

	match_assert(THIS_FILE, 314, index>=0 && index<RANDOM_DIRECTION_TABLE_SIZE);
	*direction = random_direction_table[index];

	return direction;
}

void _random_orientation(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real_vector3d *forward, real_vector3d *up)
{
	real yaw = _real_random(seed, purpose, source_file, source_line) * k_2pi;
	real pitch = _real_random(seed, purpose, source_file, source_line) * k_half_circle - k_quarter_circle;
	real roll = _real_random(seed, purpose, source_file, source_line) * k_2pi;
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
	yaw_vectors(up, forward, sine(roll), cosine(roll));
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
