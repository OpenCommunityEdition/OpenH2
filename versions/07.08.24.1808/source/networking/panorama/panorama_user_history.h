#ifndef __PANORAMA_USER_HISTORY_H__
#define __PANORAMA_USER_HISTORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels.h"
#include "math/crypto_windows.h"
#include "networking/panorama/xlive_interface.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

static unsigned long const k_max_history_entry_count = 32;
static unsigned long const k_max_checkpoints_stored_on_live = 2;

/* ---------- types */

/* one bit for each of the last 32 games: set when the game was on this map */
struct s_panorama_map_history
{
	e_map_id map_id;
	s_map_id custom_map_id;
	unsigned long games;
};

/* What Live stores: the entries of map_histories that are in use go up and down. The assertions name game_type_histories and map_history_count, the other names are ours. */
struct s_panorama_user_history_block
{
	unsigned long campaign_maps_completed;
	unsigned long campaign_map_difficulties;
	unsigned long multiplayer_maps_completed;
	unsigned __int64 variants_completed;
	bool checkpoints_valid[k_max_checkpoints_stored_on_live];
	crypto_hash checkpoint_hashes[k_max_checkpoints_stored_on_live];
	unsigned long game_type_histories[k_number_of_game_engine_types];
	word map_history_count;
	s_panorama_map_history map_histories[k_max_history_entry_count];
};

/* The games of the user, a file that Live stores. The assertions name some of the members; the name of the class and those of its functions are ours. */
class c_panorama_user_history
{
public:
	c_panorama_user_history(void);
	void initialize(void);
	void dispose(void);
	void update(void);
	void signin_state_changed(long signin_state);
	bool start_download(void);
	bool cancel_download(void);
	bool download_pending(void) const;
	void handle_multiplayer_map_loaded(e_map_id map_id, s_map_id const *custom_map_id, s_game_variant const *game_variant);
	bool add_campaign_map(e_map_id map_id, short difficulty, short *lowest_difficulty);
	void add_multiplayer_map(e_map_id map_id, s_game_variant const *game_variant, bool *all_maps_played, bool *all_variants_played);
	bool set_checkpoint(void const *checkpoint, unsigned long checkpoint_size, long checkpoint_index);
	bool checkpoint_valid(long checkpoint_index) const;
	bool checkpoint_matches(void const *checkpoint, unsigned long checkpoint_size) const;
	long get_game_type_game_count(long game_engine_index) const;
	long get_total_game_count(void) const;
	long get_map_game_count(e_map_id map_id, s_map_id const *custom_map_id) const;
	void get_most_played_game_types(long *game_engine_indices, long *game_counts, unsigned long *count) const;
	void get_most_played_maps(e_map_id *map_ids, s_map_id *custom_map_ids, long *game_counts, unsigned long *count) const;
	bool start_upload(void);
	bool cancel_upload(void);
	bool upload_pending(void) const;

private:
	void download_completed(void);
	void begin_download(void);
	void update_download(void);
	void delete_history(void);
	void begin_upload(void);
	void update_upload(void);
	void upload_completed(void);
	bool campaign_map_completed(long map_index) const;
	void set_campaign_map_completed(long map_index);
	short get_campaign_map_difficulty(long map_index) const;
	void set_campaign_map_difficulty(long map_index, short difficulty);
	bool multiplayer_map_completed(long map_index) const;
	void set_multiplayer_map_completed(long map_index);
	bool variant_completed(long variant_index) const;
	void set_variant_completed(long variant_index);
	bool all_campaign_maps_completed(void) const;
	short get_lowest_campaign_difficulty(void) const;
	bool all_multiplayer_maps_completed(void) const;
	bool all_variants_completed(void) const;

	void (c_panorama_user_history::*m_state)(void);
	s_xlive_overlapped m_overlapped;
	s_panorama_user_history_block m_local_history_block;
	s_panorama_user_history_block m_pending_history_block;
	bool m_signed_in;
	bool m_have_query_results;
	bool m_download_pending;
	bool m_upload_pending;
	wchar_t m_server_path[k_xlive_maximum_storage_path_length];
	s_xlive_storage_download_results m_download_results;
};

/* ---------- prototypes */

c_panorama_user_history *user_interface_controller_get_user_history(void);

#endif // __PANORAMA_USER_HISTORY_H__
