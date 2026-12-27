#pragma once

#include "achievements/achievement_base.h"

// Member names are provisional. The manager allocates one instance of each
// award for every split-screen user, using the class sizes seen in debug_malloc.
class achievement_only_for_this_level : public achievement_base
{
public:
	achievement_only_for_this_level(e_map_id map_id);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);

protected:
	e_map_id m_map_id;
};

class achievement_complete_level_not_use_vehicle : public achievement_level_complete_with_difficulty
{
public:
	achievement_complete_level_not_use_vehicle(e_map_id map_id, short difficulty);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_six_pedals_four_directions : public achievement_base
{
public:
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_betcha_cant_stick_it : public achievement_only_for_this_level
{
public:
	achievement_betcha_cant_stick_it(void);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
};

class achievement_rex_sword : public achievement_only_for_this_level
{
public:
	achievement_rex_sword(void);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_grand_theft_halo : public achievement_base
{
public:
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_boarding_count;
};

class achievement_hi_ben : public achievement_only_for_this_level
{
public:
	achievement_hi_ben(void);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
};

class achievement_10_minutes : public achievement_base
{
public:
	achievement_10_minutes(void);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_field_goal : public achievement_base
{
public:
	achievement_field_goal(void);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_sound_on_level : public achievement_only_for_this_level
{
public:
	achievement_sound_on_level(char const *sound_name, e_map_id map_id);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_sound_index;
	char const *m_sound_name;
};

class achievement_sound_earned : public achievement_only_for_this_level
{
public:
	achievement_sound_earned(e_map_id map_id);
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_zanzibar : public achievement_base
{
public:
	achievement_zanzibar(void);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
	bool m_triggered;
	long m_object_index;
};

class achievement_hes_running_a_marathon : public achievement_base
{
public:
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_why_am_i_here : public achievement_base
{
public:
	achievement_why_am_i_here(void);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
};

class achievement_flying_heretic : public achievement_base
{
public:
	virtual void handle_event(s_achievement_event const *event);
};

class achievement_e_e_e : public achievement_only_for_this_level
{
public:
	achievement_e_e_e(void);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
};

class achievement_sid_graffiti : public achievement_base
{
public:
	achievement_sid_graffiti(void);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
};

class achievement_smiling_face : public achievement_base
{
public:
	achievement_smiling_face(void);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
};

class achievement_hippo : public achievement_base
{
public:
	achievement_hippo(void);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);

private:
	long m_count;
};

class achievement_like_peanut_butter_and_chocolate : public achievement_level_complete_with_difficulty
{
public:
	achievement_like_peanut_butter_and_chocolate(void);
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
};

class achievement_id_iwhbyd : public achievement_base
{
public:
	virtual void initialize_for_level(game_options const *options, bool from_scratch);
	virtual void handle_event(s_achievement_event const *event);
};

struct s_achievement_event_mcc_index : s_achievement_event
{
	long index;
};
