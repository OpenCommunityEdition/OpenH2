#ifndef __ACHIEVEMENT_BASE_H__
#define __ACHIEVEMENT_BASE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_events.h"
#include "main/levels.h"

/* ---------- forward declarations */

struct game_options;

/* ---------- types */

/* The names of the classes come from their type information, those of the members and most functions are ours. */
class achievement_base
{
public:
	achievement_base(void);

	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event) = 0;
	virtual void set_possible(bool possible);

	void set_multiplayer(bool multiplayer);
	bool is_possible(void) const;
	bool is_achieved(void) const;
	bool is_multiplayer(void) const;
	void clear_achieved(void);

protected:
	void achieved(void);

	bool m_possible;
	bool m_achieved;
	bool m_multiplayer;
};

class achievement_ape_shiv : public achievement_base
{
public:
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_carjacking : public achievement_base
{
public:
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_scarab : public achievement_base
{
public:
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_viral : public achievement_base
{
public:
	achievement_viral(long replicated_achievement_index);

	virtual void handle_event(s_achievement_event const *event);

private:
	long m_replicated_achievement_index;
};

class achievement_simple : public achievement_base
{
public:
	achievement_simple(e_achievement_event_type event_type);

	virtual void handle_event(s_achievement_event const *event);

private:
	e_achievement_event_type m_event_type;
};

class achievement_campaign_completion : public achievement_base
{
public:
	achievement_campaign_completion(short difficulty, long replicated_achievement_index);

	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	short m_difficulty;
	long m_replicated_achievement_index;
};

class achievement_ninja : public achievement_base
{
public:
	achievement_ninja(long required_kill_count);

	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_kill_count;
	long m_required_kill_count;
};

class achievement_decorated_soldier : public achievement_base
{
public:
	achievement_decorated_soldier(long required_medal_count);

	virtual void handle_event(s_achievement_event const *event);

private:
	long m_required_medal_count;
};

class achievement_specific_flavor : public achievement_base
{
public:
	achievement_specific_flavor(long event_type, long event);

	virtual void handle_event(s_achievement_event const *event);

private:
	long m_event_type;
	long m_event;
};

class achievement_specific_kill : public achievement_base
{
public:
	achievement_specific_kill(long general_event);

	virtual void handle_event(s_achievement_event const *event);

private:
	long m_general_event;
};

class achievement_level_complete : public achievement_base
{
public:
	achievement_level_complete(e_map_id map_id);

	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	bool matches_level(e_map_id map_id) const;

	e_map_id m_map_id;
};

class achievement_level_complete_with_difficulty : public achievement_level_complete
{
public:
	achievement_level_complete_with_difficulty(e_map_id map_id, short difficulty);

	virtual void initialize_for_level(game_options const *options, bool from_scratch);

private:
	short m_difficulty;
};

class achievement_demon : public achievement_level_complete_with_difficulty
{
public:
	achievement_demon(short difficulty);

	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_silent_killer : public achievement_base
{
public:
	achievement_silent_killer(long required_kill_count, long minimum_ticks);

	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);
	virtual void set_possible(bool possible);

private:
	struct s_state
	{
		long kill_count;
		long time_of_first_kill;
	};

	long m_required_kill_count;
	long m_minimum_ticks;
	s_state m_state;

	static s_state *m_state_in_checkpoint;
};

#endif // __ACHIEVEMENT_BASE_H__
