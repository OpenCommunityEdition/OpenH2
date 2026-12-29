/* ---------- headers */

#include "cseries/cseries_windows.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "saved_games/playlist.h"
#include "tag_files/string_ids.h"
#include "tu_memset.inc"
#undef THIS_FILE

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static_assert(sizeof(s_game_variant) == 304);
static_assert(offsetof(s_game_variant_playlist_entry, variant) == 588);
static_assert(sizeof(s_game_variant_playlist_entry) == 892);
static_assert(sizeof(s_game_variant_playlist) == 0x15CB8);

/* ---------- test services */

bool g_catch_exceptions = true;
#ifdef DEBUG
bool is_debugger_present(void) { return false; }
#endif
void display_assert(char const *, char const *, long, bool) { abort(); }
void system_exit(int) { abort(); }

/* No scenario tags are loaded in the reference run. */
void game_engine_get_universal_string(string_id, c_static_wchar_string<256> *) {}

#include "tu_variants.inc"

/* ---------- code */

int main(int argc, char **argv)
{
	s_game_variant_playlist playlist;
	for (int i = 1; i < argc; i++)
	{
		long slot = atoi(argv[i]);
		if (slot < 0 || slot >= k_network_game_hopper_count)
			return 1;
		multiplayer_game_build_default_playlist((e_network_game_hopper)slot, &playlist);
		if (playlist.number_of_entries < 1 || playlist.number_of_entries > k_maximum_playlist_entries)
			return 1;
		printf("%ld\n", playlist.number_of_entries);
		for (long index = 0; index < playlist.number_of_entries; index++)
		{
			byte const *data = (byte const *)&playlist.entry[index];
			for (unsigned int j = 0; j < sizeof(s_game_variant_playlist_entry); j++)
				printf("%02x", data[j]);
			printf("\n");
		}
	}
	return 0;
}
