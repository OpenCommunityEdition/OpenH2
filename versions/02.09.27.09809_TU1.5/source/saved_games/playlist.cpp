/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#ifdef OPENH2_NATIVE
/* port: the playlist stores the map ID by value. */
#include "main/levels.h"
#endif
#include "saved_games/playlist.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\saved_games\\playlist.cpp"

/* ---------- prototypes */

static bool playlist_read(long saved_game_file_index, s_game_variant_playlist *playlist);
static bool playlist_write(long saved_game_file_index, s_game_variant_playlist *playlist);

/* ---------- public code */

void playlists_initialize(void)
{
}

void playlists_dispose(void)
{
}

void playlists_enumerate_available_to_controller(e_controller_index controller_index, word *count, long *const saved_game_file_indices)
{
	saved_game_files_enumerate_available_to_controller(controller_index, _saved_game_file_type_playlist, count, saved_game_file_indices, false);
}

long playlist_new(e_controller_index controller_index, wchar_t *const name)
{
	long saved_game_file_index = create_enumerated_saved_game_file(_saved_game_file_type_playlist, controller_index, name);

	if (saved_game_file_index != NONE)
	{
		s_game_variant_playlist playlist;

		csmemset(&playlist, 0, sizeof(playlist));
		ustrnzcpy(playlist.name, name, NUMBEROF(playlist.name));

		if (playlist_save(saved_game_file_index, &playlist))
		{
		}
		else
		{
			error(_error_silent, "failed to open newly created playlist");
			delete_enumerated_saved_game_file(saved_game_file_index);
			saved_game_file_index = NONE;
		}
	}
	else
	{
		error(_error_silent, "failed to create new playlist");
	}

	return saved_game_file_index;
}

bool playlist_get(long saved_game_file_index, s_game_variant_playlist *playlist)
{
	match_assert(THIS_FILE, 91, playlist!=NULL);

	return playlist_read(saved_game_file_index, playlist);
}

bool playlist_get_by_name(wchar_t const *saved_game_file_name, s_game_variant_playlist *playlist, long *out_saved_game_file_index)
{
	bool result = false;
	long saved_game_file_indices[k_maximum_enumerated_saved_game_files_any_type_per_memory_unit];
	word playlist_count = k_maximum_enumerated_saved_game_files_any_type_per_memory_unit;

	match_assert(THIS_FILE, 105, saved_game_file_name!=NULL);

	if (out_saved_game_file_index)
	{
		*out_saved_game_file_index = NONE;
	}

	if (saved_game_file_name[0])
	{
		playlists_enumerate_available_to_controller(k_any_controller, &playlist_count, saved_game_file_indices);

		for (long i = 0; i < playlist_count; i++)
		{
			wchar_t display_name[k_saved_game_file_display_name_length];
			wchar_t const *name = saved_game_file_get_display_name(saved_game_file_indices[i], display_name);

			if (ustricmp(name, saved_game_file_name) == 0)
			{
				result = true;

				if (playlist)
				{
					result = playlist_get(saved_game_file_indices[i], playlist);
				}

				if (result && out_saved_game_file_index)
				{
					*out_saved_game_file_index = saved_game_file_indices[i];
				}

				break;
			}
		}
	}

	return result;
}

bool playlist_save(long saved_game_file_index, s_game_variant_playlist *playlist)
{
	match_assert(THIS_FILE, 155, playlist!=NULL);

	return playlist_write(saved_game_file_index, playlist);
}

/* ---------- private code */

static bool playlist_read(long saved_game_file_index, s_game_variant_playlist *playlist)
{
	s_game_variant_playlist block;
	bool result;

	match_assert(THIS_FILE, 169, playlist!=NULL);

	result = saved_game_file_read_blocking(saved_game_file_index, &block, sizeof(block));
	if (result)
	{
		csmemcpy(playlist, &block, sizeof(*playlist));
	}

	return result;
}

static bool playlist_write(long saved_game_file_index, s_game_variant_playlist *playlist)
{
	s_game_variant_playlist block;
	bool result;

	match_assert(THIS_FILE, 187, playlist!=NULL);

	csmemcpy(&block, playlist, sizeof(block));
	result = saved_game_file_write_blocking(saved_game_file_index, playlist->name, &block, sizeof(block));

	return result;
}
