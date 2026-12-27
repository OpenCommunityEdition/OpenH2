/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"
#include "math/real_math.h"

/* ---------- prototypes */

static bool stub_engine_initialize_for_new_map(void);
static void stub_engine_dispose_from_old_map(void);
static void stub_engine_player_added(long player_index);
static void stub_engine_game_ending(void);
static void stub_engine_game_starting(void);
static void stub_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size);
static void stub_engine_handle_server_message(void *encoded_message, short encoded_message_size);
static void stub_engine_pregame_post_rasterize(void);
static void stub_engine_post_rasterize(void);
static void stub_engine_update(void);
static bool stub_engine_allow_pick_up(long unit_index, long item_index);
static void stub_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire);
static void stub_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire);

/* ---------- globals */

game_engine stub_engine =
{
	"stub",
	_game_engine_stub,
	stub_engine_initialize_for_new_map,
	stub_engine_dispose_from_old_map,
	stub_engine_player_added,
	stub_engine_game_ending,
	stub_engine_game_starting,
	NULL, /* statistics_append */
	stub_engine_handle_client_message,
	stub_engine_handle_server_message,
	stub_engine_pregame_post_rasterize,
	stub_engine_post_rasterize,
	NULL, /* player_update */
	NULL, /* weapon_update */
	NULL, /* weapon_pickup */
	NULL, /* weapon_drop */
	stub_engine_update,
	NULL, /* get_score */
	NULL, /* get_score_string */
	NULL, /* get_score_header_string */
	NULL, /* get_team_score_string */
	stub_engine_allow_pick_up,
	stub_engine_player_damaged_player,
	stub_engine_player_killed_player,
	NULL, /* rasterize_score */
	NULL, /* starting_location_rating */
	NULL, /* prespawn_player_update */
	NULL, /* postspawn_player_update */
	NULL, /* game_engine_player_get_team_index */
	NULL, /* goal_matches_player */
	NULL, /* game_engine_test_flag */
	NULL, /* game_engine_test_trait */
	NULL  /* game_engine_did_player_win */
};

/* ---------- code */

static bool stub_engine_initialize_for_new_map(void)
{
	return true;
}

static void stub_engine_dispose_from_old_map(void)
{
}

static void stub_engine_player_added(long player_index)
{
}

static void stub_engine_game_ending(void)
{
}

static void stub_engine_game_starting(void)
{
}

static void stub_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
}

static void stub_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
}

static void stub_engine_pregame_post_rasterize(void)
{
}

static void stub_engine_post_rasterize(void)
{
}

static void stub_engine_update(void)
{
}

static bool stub_engine_allow_pick_up(long unit_index, long item_index)
{
	return true;
}

static void stub_engine_player_damaged_player(long killing_player_index, long dead_player_index, bool friendly_fire)
{
}

static void stub_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, bool friendly_fire)
{
}
