#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine_internal.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_engine_headhunter.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_headhunter.cpp"

extern s_headhunter_globals *headhunter_globals;

class c_headhunter_engine : public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual bool test_flag(long flag) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

#pragma push_macro("memset")
#undef memset

void c_headhunter_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_headhunter_engine_state_data *headhunter_state_data = (s_headhunter_engine_state_data *)state_data;

	match_assert(THIS_FILE, 432, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 433, state_data);

	memset(headhunter_state_data, 0, sizeof(s_headhunter_engine_state_data));
	build_global_baseline(&headhunter_state_data->global_state);
}

#pragma pop_macro("memset")

void c_headhunter_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_headhunter_engine_state_data *headhunter_state_data = (s_headhunter_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 454, update_mask);
	match_assert(THIS_FILE, 455, *update_mask!=0);
	match_assert(THIS_FILE, 456, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 457, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		build_global_update(global_update_mask, &actual_update_mask, &headhunter_state_data->global_state);
	}

	*update_mask = actual_update_mask;
}

bool c_headhunter_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_headhunter_engine_state_data const *headhunter_state_data = (s_headhunter_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 482, update_mask!=0);
	match_assert(THIS_FILE, 483, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 484, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = apply_global_update(global_update_mask, &headhunter_state_data->global_state);
		update_success = update_success && global_success;
	}

	return update_success;
}

long c_headhunter_engine::get_type() const
{
	return _game_engine_type_headhunter;
}

#pragma push_macro("memset")
#undef memset

bool c_headhunter_engine::initialize_for_new_map() const
{
	headhunter_globals = &game_engine_globals->headhunter_globals;
	memset(headhunter_globals, 0, sizeof(s_headhunter_globals));

	return true;
}

#pragma pop_macro("memset")

void c_headhunter_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
}

void c_headhunter_engine::game_starting() const
{
}

void c_headhunter_engine::render(long player_index) const
{
}

void c_headhunter_engine::player_update(long player_index) const
{
}

void c_headhunter_engine::update() const
{
}

bool c_headhunter_engine::test_flag(long flag) const
{
	bool flag_value = false;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		flag_value = true;
		break;
	}

	return flag_value;
}

long c_headhunter_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_headhunter_engine_globals;
}

void c_headhunter_engine::promote_to_simulation_authority() const
{
}
