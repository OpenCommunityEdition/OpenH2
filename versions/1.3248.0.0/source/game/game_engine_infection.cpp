#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine_internal.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_engine_infection.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_infection.cpp"

extern s_infection_globals *infection_globals;

class c_infection_engine : public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void dispose_from_old_map() const;
	virtual bool initialize_for_new_round() const;
	virtual void player_added(long player_index) const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_ending() const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual bool test_flag(long flag) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

#pragma push_macro("memset")
#undef memset

void c_infection_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_infection_engine_state_data *infection_state_data = (s_infection_engine_state_data *)state_data;

	match_assert(THIS_FILE, 736, state_data_size==sizeof(struct s_infection_engine_state_data));
	match_assert(THIS_FILE, 737, state_data);

	memset(infection_state_data, 0, sizeof(s_infection_engine_state_data));
	c_game_engine::build_global_baseline(&infection_state_data->global_state);
}

#pragma pop_macro("memset")

void c_infection_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_infection_engine_state_data *infection_state_data = (s_infection_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 756, update_mask);
	match_assert(THIS_FILE, 757, *update_mask!=0);
	match_assert(THIS_FILE, 758, state_data_size==sizeof(struct s_infection_engine_state_data));
	match_assert(THIS_FILE, 759, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		c_game_engine::build_global_update(global_update_mask, &actual_update_mask, &infection_state_data->global_state);
	}

	*update_mask = actual_update_mask;
}

bool c_infection_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_infection_engine_state_data const *infection_state_data = (s_infection_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 783, update_mask!=0);
	match_assert(THIS_FILE, 784, state_data_size==sizeof(struct s_infection_engine_state_data));
	match_assert(THIS_FILE, 785, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = c_game_engine::apply_global_update(global_update_mask, &infection_state_data->global_state);
		update_success = update_success && global_success;
	}

	return update_success;
}

long c_infection_engine::get_type() const
{
	return _game_engine_type_infection;
}

#pragma push_macro("memset")
#undef memset

bool c_infection_engine::initialize_for_new_map() const
{
	infection_globals = &game_engine_globals->infection_globals;
	memset(infection_globals, 0, sizeof(s_infection_globals));

	return true;
}

#pragma pop_macro("memset")

void c_infection_engine::dispose_from_old_map() const
{
	infection_globals = NULL;
}

bool c_infection_engine::initialize_for_new_round() const
{
	return true;
}

void c_infection_engine::player_added(long player_index) const
{
}

void c_infection_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
	game_is_authoritative();
}

void c_infection_engine::game_ending() const
{
}

void c_infection_engine::game_starting() const
{
}

void c_infection_engine::render(long player_index) const
{
}

real c_infection_engine::get_desired_player_speed(long player_index) const
{
	return 1.0f;
}

bool c_infection_engine::test_flag(long flag) const
{
	bool flag_value = false;

	switch (flag)
	{
	case _game_engine_spawn_point_obeys_teams_bit:
		flag_value = true;
		break;
	}

	return flag_value;
}

long c_infection_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_infection_engine_globals;
}

void c_infection_engine::promote_to_simulation_authority() const
{
}
