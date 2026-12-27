#ifndef __ACHIEVEMENT_MANAGER_H__
#define __ACHIEVEMENT_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_events.h"
#include "achievements/achievement_list.h"

/* ---------- constants */

/* What game_state_write_to_file asks for. The names are ours. */
enum e_achievement_checkpoint_mode
{
	_achievement_checkpoint_mode_disabled = 0,
	_achievement_checkpoint_mode_earning,
	_achievement_checkpoint_mode_connection_lost,
	_achievement_checkpoint_mode_not_earning
};

/* ---------- forward declarations */

class achievement_base;
class achievement_live_interface;
struct game_options;

/* ---------- types */

/* The names that the messages and assertions do not have are ours, that of the class included. */
class achievement_manager
{
public:
	static void initialize(void);
	static void dispose(void);
	static achievement_manager *get(void);

	achievement_manager(void);
	~achievement_manager(void);

	void start_level_chosen(bool save_checkpoints);
	void checkpoint_loaded(bool valid);
	void play_offline(void);
	void dropped_connection_continue_without_achievements(void);
	void hash_mismatch_continue_without_achievements(void);
	void continue_without_achievements(void);
	void start_next_level(void);
	void handle_main_game_start(game_options const *options);
	void handle_live_signin_notification(bool signed_in);
	void handle_event(s_achievement_event const *event);
	e_achievement_checkpoint_mode get_checkpoint_mode(void) const;
	void update(void);
	bool is_loading_checkpoint(void) const;

private:
	void set_state(void);
	void send_event_to_achievements(s_achievement_event const *event);
	void handle_event_internal(s_achievement_event const *event);
	void update_player_minimum(void);
	void disable_all_achievements(void);

	bool m_saving_checkpoints;
	bool m_earning_achievements;
	bool m_save_checkpoints_desired;
	bool m_earn_achievements_desired;
	bool m_live;
	achievement_base *m_achievements[k_achievement_count];
	achievement_live_interface *m_live_interface;
	bool m_from_scratch;
	bool m_loading_checkpoint;
	real m_level_start_time;
	bool m_player_minimum_satisfied;

	static achievement_manager *m_singleton;
};

#endif // __ACHIEVEMENT_MANAGER_H__
