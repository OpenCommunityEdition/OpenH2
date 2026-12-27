/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/threads_windows.h"
#include "game/game_engine.h"
#include "input/controllers.h"
#include "saved_games/game_variant.h"
#include "tag_files/files.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\saved_games\\game_variant.cpp"

enum
{
	NUMBER_OF_DEFAULT_VARIANTS = 26,
	k_maximum_game_variants = 1024
};

enum
{
	_game_variant_version_current = 0
};

/* ---------- types */

struct game_variant_block
{
	game_variant_block()
	{
		header.file_type = _saved_game_file_type_game_variant;
		header.version = _game_variant_version_current;
	}

	saved_game_file_header header;
	game_variant variant;
};

struct game_variant_write_internal_input
{
	long index;
	game_variant variant;
};

struct s_game_variant_globals
{
	game_variant_write_internal_input thread_input;
	thread *thread;
	word number_of_default_variants_on_disk;
	bool initialized;
};

typedef game_variant *(*default_variant_building_function)(game_variant *variant);

/* ---------- prototypes */

static void game_variants_create_default_variants_on_disk(void);
static bool game_variant_read(long index, game_variant *variant);
static bool game_variant_write(long index, game_variant *variant);
static long game_variant_write_thread_proc(void *input);

/* ---------- globals */

static default_variant_building_function default_variant_building_functions[NUMBER_OF_DEFAULT_VARIANTS] =
{
	build_game_variant_slayer,
	build_game_variant_slayer_pro,
	build_game_variant_elimination,
	build_game_variant_phantoms,
	build_game_variant_endurance,
	build_game_variant_rockets,
	build_game_variant_snipers,
	build_game_variant_oddball,
	build_game_variant_reverse_tag,
	build_game_variant_accumulation,
	build_game_variant_juggernaut,
	build_game_variant_stalker,
	build_game_variant_king,
	build_game_variant_king_pro,
	build_game_variant_crazy_king,
	build_game_variant_race,
	build_game_variant_rally,
	build_game_variant_ctf,
	build_game_variant_invasion,
	build_game_variant_iron_ctf,
	build_game_variant_ctf_pro,
	build_game_variant_team_race,
	build_game_variant_team_rally,
	build_game_variant_team_oddball,
	build_game_variant_team_king,
	build_game_variant_team_slayer
};

game_variant_write_internal_input thread_input;
static s_game_variant_globals game_variant_globals;

/* ---------- public code */

void game_variants_initialize(void)
{
	csmemset(&game_variant_globals, 0, sizeof(game_variant_globals));
	game_variant_globals.initialized = true;
}

void game_variants_dispose(void)
{
	if (game_variant_globals.thread)
	{
		long exit_code;

		error(_error_silent, "waiting for asynchronous variant writes to finish...");
		while (!thread_has_exited(game_variant_globals.thread, &exit_code))
		{
		}
		dispose_thread(game_variant_globals.thread);
		game_variant_globals.thread = NULL;
	}

	csmemset(&game_variant_globals, 0, sizeof(game_variant_globals));
}

void game_variants_enumerate_available_to_controller(char controller_index, word *variant_count, long *const variant_indices)
{
	static bool first_time = true;

	if (first_time == true)
	{
		game_variants_create_default_variants_on_disk();
		first_time = false;
	}

	saved_game_files_enumerate_available_to_controller(controller_index, _saved_game_file_type_game_variant, variant_count, variant_indices, true);
}

long game_variant_new(char controller_index, wchar_t *name)
{
	long variant_index = create_enumerated_saved_game_file(_saved_game_file_type_game_variant, controller_index, name);

	if (variant_index != NONE)
	{
		file_reference variant_file;

		if (saved_game_file_open(&variant_file, variant_index))
		{
			game_variant variant;
			game_variant_block block;

			build_game_variant_slayer(&variant);
			csmemcpy(&block.variant, &variant, sizeof(block.variant));
			SET_FLAG(block.variant.flags, _variant_is_system_default_bit, false);
			game_engine_variant_cleanup(&block.variant);
			ustrnzcpy(block.variant.human_readable_game_description, name, NUMBEROF(block.variant.human_readable_game_description));

			if (saved_game_file_generate_checksum_for_buffer(block.header.checksummed_data(), sizeof(block.variant), block.header.checksum)
				&& file_set_position(&variant_file, 0, false)
				&& file_write(&variant_file, sizeof(block), &block))
			{
			}
			else
			{
				error(_error_silent, "failed to initialize newly created variant");
				delete_enumerated_saved_game_file(variant_index);
				variant_index = NONE;
			}

			saved_game_file_close(&variant_file, variant_index);
		}
		else
		{
			error(_error_silent, "failed to open newly created variant");
			delete_enumerated_saved_game_file(variant_index);
			variant_index = NONE;
		}
	}

	return variant_index;
}

void game_variant_delete(long variant_index)
{
	if (variant_index != NONE && !delete_enumerated_saved_game_file(variant_index))
	{
		error(_error_silent, "game_variant_delete() failed (variant index= #0x%lX)", variant_index);
	}
}

bool game_variant_get(long variant_index, game_variant *variant)
{
	bool success = false;

	match_assert(THIS_FILE, 241, variant);

	if (variant_index != NONE)
	{
		success = game_variant_read(variant_index, variant);
	}

	return success;
}

bool game_variant_get_by_name(char const *name, game_variant *variant)
{
	long variant_index = NONE;
	bool success = true;

	match_assert(THIS_FILE, 260, name);
	match_assert(THIS_FILE, 261, variant);

	{
		word game_variant_count;
		long list_index;
		long game_variant_indices[k_maximum_game_variants];

		game_variant_count = NUMBEROF(game_variant_indices);
		game_variants_enumerate_available_to_controller(k_no_controller, &game_variant_count, game_variant_indices);

		for (list_index = 0; list_index < game_variant_count; list_index++)
		{
			wchar_t *variant_display_name = saved_game_file_get_display_name(game_variant_indices[list_index]);
			char ascii_name[1024];

			if (variant_display_name
				&& wide_to_ascii(variant_display_name, ascii_name, sizeof(ascii_name))
				&& stricmp(name, ascii_name) == 0)
			{
				variant_index = game_variant_indices[list_index];
				break;
			}
		}
	}

	if (variant_index != NONE)
	{
		success = game_variant_get(variant_index, variant);
		if (!success)
		{
			error(_error_silent, "game variant '%s' could not be loaded", name);
		}
	}

	return success;
}

void game_variant_save(long variant_index, game_variant *variant)
{
	match_assert(THIS_FILE, 305, variant);

	if (variant_index == NONE)
	{
	}
	else
	{
		game_engine_variant_cleanup(variant);
		game_variant_write(variant_index, variant);
	}
}

word game_variants_number_of_default_variants_on_disk(void)
{
	return game_variant_globals.number_of_default_variants_on_disk;
}

/* ---------- private code */

static void game_variants_create_default_variants_on_disk(void)
{
	for (long i = 0; i < NUMBER_OF_DEFAULT_VARIANTS; i++)
	{
		char full_path[256];
		game_variant new_default_variant;
		file_reference file;
		game_variant_block block;
		bool success = false;
		unsigned long error_code = 0;

		default_variant_building_functions[i](&new_default_variant);
		_snprintf(full_path, sizeof(full_path) - 1, DEFAULT_GAME_VARIANT_DIRECTORY_FORMAT, i);
		full_path[sizeof(full_path) - 1] = '\0';
		directory_create_or_delete_contents(full_path);
		strncat(full_path, "\\" GAME_VARIANT_FILE_NAME, sizeof(full_path) - 1);
		full_path[sizeof(full_path) - 1] = '\0';

		csmemcpy(&block.variant, &new_default_variant, sizeof(block.variant));
		block.variant.flags |= (i << CHAR_BITS) & 0xFF00;

		if (saved_game_file_generate_checksum_for_buffer(block.header.checksummed_data(), sizeof(block.variant), block.header.checksum)
			&& file_reference_create_from_path(&file, full_path, false)
			&& file_create(&file)
			&& file_open(&file, FLAG(_permission_write_bit), &error_code)
			&& file_set_position(&file, 0, false))
		{
			success = file_write(&file, sizeof(block), &block);
			file_close(&file);
		}

		if (success == true)
		{
			game_variant_globals.number_of_default_variants_on_disk += 1;
		}
		else
		{
			error(_error_silent, "failed to create default variant file '%s' on disk", full_path);
		}
	}

	saved_game_files_notify_memory_units_changed();
}

static bool game_variant_read(long index, game_variant *variant)
{
	bool success = false;
	file_reference variant_file;

	match_assert(THIS_FILE, 401, variant);

	if (game_variant_globals.thread)
	{
		long exit_code;

		error(_error_silent, "waiting for asynchronous variant io to finish...");
		while (!thread_has_exited(game_variant_globals.thread, &exit_code))
		{
		}
		dispose_thread(game_variant_globals.thread);
		game_variant_globals.thread = NULL;
	}

	if (saved_game_file_index_checksum_valid(index))
	{
		if (saved_game_files_take_mutex())
		{
			if (saved_game_file_open(&variant_file, index))
			{
				game_variant_block block;

				if (file_read(&variant_file, sizeof(block.header), false, &block.header))
				{
					if (block.header.version == _game_variant_version_current)
					{
						success = file_read(&variant_file, sizeof(block.variant), false, &block.variant);
						if (success)
						{
							*variant = block.variant;
						}
					}
					else
					{
						switch (block.header.version)
						{
						default:
							{
								game_variant sanitized_variant;

								build_game_variant_slayer(&sanitized_variant);
								error(_error_silent, "unknown/unhandled variant version %d", block.header.version);
								sanitized_variant.flags = 0;
								ustrnzcpy(sanitized_variant.human_readable_game_description, saved_game_file_get_display_name(index), NUMBEROF(sanitized_variant.human_readable_game_description));
								*variant = sanitized_variant;
								success = true;
							}
							break;
						}
					}
				}

				saved_game_file_close(&variant_file, index);
			}
			else
			{
				error(_error_silent, "failed to open variant file");
			}

			saved_game_files_release_mutex();
		}
		else
		{
			error(_error_silent, "failed to get saved game files mutex; perhaps another operation is in progress?");
		}
	}
	else
	{
		game_variant sanitized_variant;

		build_game_variant_slayer(&sanitized_variant);
		error(_error_silent, "checksum failed on variant file, sanitizing memory resident version...");
		sanitized_variant.flags = 0;
		ustrnzcpy(sanitized_variant.human_readable_game_description, saved_game_file_get_display_name(index), NUMBEROF(sanitized_variant.human_readable_game_description));
		csmemcpy(variant, &sanitized_variant, sizeof(*variant));
		success = true;
	}

	return success;
}

static bool game_variant_write(long index, game_variant *variant)
{
	bool success;

	match_assert(THIS_FILE, 500, variant);

	if (game_variant_globals.thread)
	{
		long exit_code;

		error(_error_silent, "waiting for asynchronous variant io to finish...");
		while (!thread_has_exited(game_variant_globals.thread, &exit_code))
		{
		}
		dispose_thread(game_variant_globals.thread);
		game_variant_globals.thread = NULL;
	}

	game_variant_globals.thread_input.index = index;
	csmemcpy(&game_variant_globals.thread_input.variant, variant, sizeof(*variant));
	game_variant_globals.thread = create_thread(game_variant_write_thread_proc, &game_variant_globals.thread_input, 0);
	success = game_variant_globals.thread != NULL;

	return success;
}

static long game_variant_write_thread_proc(void *input)
{
	match_assert(THIS_FILE, 527, input);

	if (saved_game_files_take_mutex())
	{
		bool delete_variant = false;
		game_variant_write_internal_input *variant_data = (game_variant_write_internal_input *)input;
		long index = variant_data->index;
		file_reference variant_file;

		if (saved_game_file_open(&variant_file, index))
		{
			game_variant_block block;

			block.variant = variant_data->variant;
			if (saved_game_file_generate_checksum_for_buffer(block.header.checksummed_data(), sizeof(block.variant), block.header.checksum)
				&& file_set_position(&variant_file, 0, false)
				&& file_write(&variant_file, sizeof(block), &block))
			{
			}
			else
			{
				error(_error_silent, "failed to write variant to file");
				delete_variant = true;
			}

			if (saved_game_file_close(&variant_file, index)
				&& !synchronize_metadata_display_name_with_profile_name(index, block.variant.human_readable_game_description))
			{
				error(_error_silent, "metadata name may not match game display name");
			}
		}
		else
		{
			error(_error_silent, "failed to open variant file");
		}

		if (delete_variant)
		{
			delete_enumerated_saved_game_file(index);
		}

		saved_game_files_release_mutex();
	}

	return 0;
}
