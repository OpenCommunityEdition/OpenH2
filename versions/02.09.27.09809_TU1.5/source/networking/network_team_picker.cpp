/*
NETWORK_TEAM_PICKER.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_team_picker.h"

#include <stdio.h>

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\network_team_picker.cpp"

/* ---------- constants */

namespace network_team_picker
{
	enum
	{
		k_maximum_player_count = 16,
		k_maximum_squad_count = 16,
		k_maximum_team_count = 16,
		k_maximum_player_index = 127,
		k_minimum_player_skill_level = 0,
		k_maximum_player_skill_level = 127
	};

	static bool const k_enable_validation = false;
	static bool const k_enable_prints = false;

/* ---------- types */

	class c_player
	{
	public:
		c_player();
		long get_index() const;
		void set_index(long index);
		void set_skill_level(long skill_level);
		long get_skill_level() const;
		bool equal(c_player const &player) const;
		void validate() const;

	private:
		long m_skill_level;
		long m_index;
	};

	class c_squad
	{
	public:
		enum
		{
			k_maximum_squad_size = 16
		};

		c_squad();
		void clear();
		void set_index(long index);
		long get_index() const;
		void set_big_squad();
		bool get_big_squad() const;
		bool equal(c_squad const &squad) const;
		void add_player(c_player const &player);
		void remove_player(c_player const &player);
		void add_players(c_squad const &squad);
		void remove_players(c_squad const &squad);
		c_player const &get_player(long player_index) const;
		long get_player_count() const;
		long get_skill_level() const;
		long get_average_skill_level() const;
		void print(long indent) const;
		void validate() const;

	private:
		bool m_big_squad;
		long m_index;
		long m_player_count;
		long m_skill_level;
		c_player m_players[k_maximum_squad_size];
	};

	class c_group
	{
	public:
		enum
		{
			k_maximum_squad_count = 16
		};

		c_group();
		void clear();
		void add_squad(c_squad const &squad);
		void remove_squad(c_squad const &squad);
		void remove_biggest_and_most_skillfull(c_squad &squad);
		long get_squad_count() const;
		long get_big_squad_count() const;
		long get_player_count() const;
		long get_skill_level() const;
		long get_average_skill_level() const;
		c_player const &get_player(long player_index) const;
		c_squad const &get_squad(long squad_index) const;
		void print(long indent) const;
		void validate() const;

	private:
		long m_squad_count;
		long m_big_squad_count;
		c_squad m_squads[k_maximum_squad_count];
		c_squad m_aggregate_squad;
	};

	class c_team : public c_group
	{
	public:
		c_team();
	};

	class c_game_teams
	{
	public:
		enum
		{
			k_maximum_team_count = 4
		};

		c_game_teams();
		long get_team_count() const;
		c_team const &get_team(long team_index) const;
		void set_empty_teams(long team_count);
		void add_squad(long team_index, c_squad const &squad);
		void remove_squad(long team_index, c_squad const &squad);
		long get_maximum_skill_level() const;
		long get_minimum_skill_level() const;
		long get_skill_level_imbalance() const;
		long get_maximum_player_count() const;
		long get_minimum_player_count() const;
		long get_player_count_imbalance() const;
		long get_pairwise_total_skill_imbalance() const;
		void print(long indent) const;
		long get_smallest_and_less_skillfull();

	private:
		long m_team_count;
		c_team m_teams[k_maximum_team_count];
	};

	class c_greedy_team_picker
	{
	public:
		c_greedy_team_picker();
		c_game_teams const &get_teams() const;
		bool pick_teams(c_group const &group, long team_count, long maximum_team_size);

	private:
		bool m_teams_valid;
		c_game_teams m_teams;
		long m_maximum_team_size;
	};

	class c_team_improver
	{
	public:
		c_team_improver();
		c_game_teams const &get_teams();
		bool improve_teams(c_game_teams const &teams);

	private:
		bool improve();
		void improve_by_team_trading(long team_index_a, long team_index_b);

		c_game_teams m_teams;
		bool m_improved_teams_valid;
		c_game_teams m_improved_teams;
	};

/* ---------- public code */

	inline c_player::c_player() :
		m_skill_level(NONE),
		m_index(NONE)
	{
	}

	inline long c_player::get_index() const
	{
		validate();
		return m_index;
	}

	inline void c_player::set_index(long index)
	{
		match_assert(THIS_FILE, 40, index>=0&&index<=k_maximum_player_index);
		m_index = index;
	}

	inline void c_player::set_skill_level(long skill_level)
	{
		match_assert(THIS_FILE, 62, skill_level==NONE||(skill_level>=0&&skill_level<k_maximum_player_skill_level));
		m_skill_level = skill_level;
	}

	inline long c_player::get_skill_level() const
	{
		validate();
		return m_skill_level;
	}

	inline bool c_player::equal(c_player const &player) const
	{
		validate();
		player.validate();
		return player.get_index() == get_index();
	}

	inline void c_player::validate() const
	{
		if (k_enable_validation)
		{
			match_assert(THIS_FILE, 82, m_skill_level==NONE||m_skill_level>=k_minimum_player_skill_level&&m_skill_level<=k_maximum_player_skill_level);
			match_assert(THIS_FILE, 83, m_index!=NONE);
		}
	}

	inline c_squad::c_squad()
	{
		clear();
	}

	inline void c_squad::clear()
	{
		m_player_count = 0;
		m_skill_level = 0;
		m_big_squad = false;
		m_index = NONE;
	}

	inline void c_squad::set_index(long index)
	{
		m_index = index;
	}

	inline long c_squad::get_index() const
	{
		validate();
		return m_index;
	}

	inline void c_squad::set_big_squad()
	{
		match_assert(THIS_FILE, 157, !m_big_squad);
		m_big_squad = true;
	}

	inline bool c_squad::get_big_squad() const
	{
		validate();
		return m_big_squad;
	}

	inline bool c_squad::equal(c_squad const &squad) const
	{
		validate();
		squad.validate();
		bool squads_are_equal = get_index() == squad.get_index();
		if (k_enable_validation)
		{
			bool squads_are_equal_validation = m_player_count == squad.get_player_count();
			if (squads_are_equal_validation)
			{
				for (long player_index = 0; player_index < get_player_count(); player_index++)
				{
					if (!get_player(player_index).equal(squad.get_player(player_index)))
					{
						squads_are_equal_validation = false;
						break;
					}
				}
			}
			match_assert(THIS_FILE, 149, squads_are_equal==squads_are_equal_validation);
		}
		return squads_are_equal;
	}

	inline void c_squad::add_player(c_player const &player)
	{
		validate();
		long player_index = m_player_count;
		while (player_index > 0 && m_players[player_index - 1].get_skill_level() < player.get_skill_level())
		{
			m_players[player_index] = m_players[player_index - 1];
			player_index--;
		}
		m_players[player_index] = player;
		m_player_count++;
		m_skill_level += player.get_skill_level();
		validate();
	}

	inline void c_squad::remove_player(c_player const &player)
	{
		validate();
		long player_index = 0;
		while (!player.equal(get_player(player_index)))
		{
			player_index++;
			match_assert(THIS_FILE, 210, player_index!=m_player_count);
		}
		m_player_count--;
		while (player_index < m_player_count)
		{
			m_players[player_index] = m_players[player_index + 1];
			player_index++;
		}
		m_skill_level -= player.get_skill_level();
		validate();
	}

	inline void c_squad::add_players(c_squad const &squad)
	{
		for (long player_index = 0; player_index < squad.get_player_count(); player_index++)
		{
			add_player(squad.get_player(player_index));
		}
	}

	inline void c_squad::remove_players(c_squad const &squad)
	{
		for (long player_index = 0; player_index < squad.get_player_count(); player_index++)
		{
			remove_player(squad.get_player(player_index));
		}
	}

	inline c_player const &c_squad::get_player(long player_index) const
	{
		validate();
		return m_players[player_index];
	}

	inline long c_squad::get_player_count() const
	{
		validate();
		return m_player_count;
	}

	inline long c_squad::get_skill_level() const
	{
		validate();
		return m_skill_level;
	}

	inline long c_squad::get_average_skill_level() const
	{
		validate();
		match_assert(THIS_FILE, 249, m_player_count!=0);
		return get_skill_level() / get_player_count();
	}

	inline void c_squad::print(long indent) const
	{
		if (k_enable_prints)
		{
			printf("%*stotal size %d, total skill %d, average skill %d\n", indent, "", get_player_count(), get_skill_level(), get_average_skill_level());
			for (long player_index = 0; player_index < m_player_count; player_index++)
			{
				printf("%*splayer %d skill %d\n", indent + 4, "", player_index, m_players[player_index].get_skill_level());
			}
		}
	}

	inline void c_squad::validate() const
	{
		if (k_enable_validation)
		{
			long squad_skill_level = 0;
			match_assert(THIS_FILE, 313, m_player_count>=0&&m_player_count<=k_maximum_squad_size);
			for (long player_index = 0; player_index < m_player_count; player_index++)
			{
				m_players[player_index].validate();
				c_player const &player = m_players[player_index];
				squad_skill_level += player.get_skill_level();
				match_assert(THIS_FILE, 320, player_index==0||player.get_skill_level()<=m_players[player_index-1].get_skill_level());
				for (long test_player_index = 0; test_player_index < m_player_count; test_player_index++)
				{
					match_assert(THIS_FILE, 324, test_player_index==player_index||!m_players[player_index].equal(m_players[test_player_index]));
				}
			}
			match_assert(THIS_FILE, 327, squad_skill_level==m_skill_level);
		}
	}

	inline c_group::c_group()
	{
		clear();
	}

	inline void c_group::clear()
	{
		m_squad_count = 0;
		m_big_squad_count = 0;
		m_aggregate_squad.clear();
		m_aggregate_squad.set_index(0);
	}

	inline void c_group::add_squad(c_squad const &squad)
	{
		m_squads[m_squad_count] = squad;
		m_squad_count++;
		m_aggregate_squad.add_players(squad);
		if (squad.get_big_squad())
		{
			m_big_squad_count++;
		}
		validate();
	}

	inline void c_group::remove_squad(c_squad const &squad)
	{
		long squad_index = 0;
		match_assert(THIS_FILE, 418, m_squad_count>0);
		while (!m_squads[squad_index].equal(squad))
		{
			squad_index++;
			match_assert(THIS_FILE, 423, squad_index!=m_squad_count);
		}
		m_squad_count--;
		while (squad_index < m_squad_count)
		{
			m_squads[squad_index] = m_squads[squad_index + 1];
			squad_index++;
		}
		m_aggregate_squad.remove_players(squad);
		if (squad.get_big_squad())
		{
			m_big_squad_count--;
		}
		validate();
	}

	inline void c_group::remove_biggest_and_most_skillfull(c_squad &squad)
	{
		match_assert(THIS_FILE, 442, get_squad_count()>0);
		c_squad const *biggest_and_most_skillfull = &m_squads[0];
		for (long squad_index = 1; squad_index < m_squad_count; squad_index++)
		{
			if (m_squads[squad_index].get_player_count() > biggest_and_most_skillfull->get_player_count()
				|| (m_squads[squad_index].get_player_count() == biggest_and_most_skillfull->get_player_count()
					&& m_squads[squad_index].get_skill_level() > biggest_and_most_skillfull->get_skill_level()))
			{
				biggest_and_most_skillfull = &m_squads[squad_index];
			}
		}
		squad = *biggest_and_most_skillfull;
		remove_squad(squad);
	}

	inline long c_group::get_squad_count() const
	{
		return m_squad_count;
	}

	inline long c_group::get_big_squad_count() const
	{
		return m_big_squad_count;
	}

	inline long c_group::get_player_count() const
	{
		return m_aggregate_squad.get_player_count();
	}

	inline long c_group::get_skill_level() const
	{
		validate();
		return m_aggregate_squad.get_skill_level();
	}

	inline long c_group::get_average_skill_level() const
	{
		return get_player_count() == 0 ? 0 : get_skill_level() / get_player_count();
	}

	inline c_player const &c_group::get_player(long player_index) const
	{
		return m_aggregate_squad.get_player(player_index);
	}

	inline c_squad const &c_group::get_squad(long squad_index) const
	{
		match_assert(THIS_FILE, 532, squad_index>=0&&squad_index<m_squad_count);
		return m_squads[squad_index];
	}

	inline void c_group::print(long indent) const
	{
		if (k_enable_prints)
		{
			printf("%*stotal size %d, total skill %d, average skill %d\n", indent, "", get_player_count(), get_skill_level(), get_average_skill_level());
			printf("%*splayers\n", indent + 4, "");
			m_aggregate_squad.print(indent + 8);
			for (long squad_index = 0; squad_index < m_squad_count; squad_index++)
			{
				printf("%*ssquad %d\n", indent + 4, "", squad_index);
				m_squads[squad_index].print(indent + 8);
			}
		}
	}

	inline void c_group::validate() const
	{
		if (k_enable_validation)
		{
			m_aggregate_squad.validate();
			match_assert(THIS_FILE, 566, m_squad_count>=0&&m_squad_count<=k_maximum_squad_count);
			for (long squad_index = 0; squad_index < m_squad_count; squad_index++)
			{
				get_squad(squad_index).validate();
			}
			c_squad aggregate_squad;
			long big_squad_count = 0;
			aggregate_squad.set_index(m_aggregate_squad.get_index());
			for (long squad_index = 0; squad_index < m_squad_count; squad_index++)
			{
				if (get_squad(squad_index).get_big_squad())
				{
					big_squad_count++;
				}
				aggregate_squad.add_players(m_squads[squad_index]);
				for (long test_squad_index = 0; test_squad_index < m_squad_count; test_squad_index++)
				{
					match_assert(THIS_FILE, 584, test_squad_index==squad_index||!get_squad(squad_index).equal(get_squad(test_squad_index)));
				}
			}
			match_assert(THIS_FILE, 587, aggregate_squad.equal(m_aggregate_squad));
			match_assert(THIS_FILE, 588, big_squad_count==m_big_squad_count);
		}
	}

	inline c_team::c_team()
	{
	}

	inline c_game_teams::c_game_teams()
	{
		m_team_count = 0;
	}

	inline long c_game_teams::get_team_count() const
	{
		match_assert(THIS_FILE, 648, m_team_count>=0&&m_team_count<=k_maximum_team_count);
		return m_team_count;
	}

	inline c_team const &c_game_teams::get_team(long team_index) const
	{
		match_assert(THIS_FILE, 654, team_index>=0&&team_index<m_team_count);
		return m_teams[team_index];
	}

	inline void c_game_teams::set_empty_teams(long team_count)
	{
		m_team_count = team_count;
		for (long team_index = 0; team_index < team_count; team_index++)
		{
			m_teams[team_index].clear();
		}
	}

	inline void c_game_teams::add_squad(long team_index, c_squad const &squad)
	{
		match_assert(THIS_FILE, 679, !squad.get_big_squad()||get_team(team_index).get_big_squad_count()==0);
		match_assert(THIS_FILE, 680, team_index>=0&&team_index<m_team_count);
		m_teams[team_index].add_squad(squad);
	}

	inline void c_game_teams::remove_squad(long team_index, c_squad const &squad)
	{
		match_assert(THIS_FILE, 686, team_index>=0&&team_index<m_team_count);
		m_teams[team_index].remove_squad(squad);
	}

	inline long c_game_teams::get_maximum_skill_level() const
	{
		match_assert(THIS_FILE, 692, m_team_count>0);
		long skill_level = m_teams[0].get_skill_level();
		long maximum_skill_level = skill_level;
		for (long team_index = 1; team_index < m_team_count; team_index++)
		{
			skill_level = m_teams[team_index].get_skill_level();
			maximum_skill_level = MAX(maximum_skill_level, skill_level);
		}
		return maximum_skill_level;
	}

	inline long c_game_teams::get_minimum_skill_level() const
	{
		match_assert(THIS_FILE, 709, m_team_count>0);
		long skill_level = m_teams[0].get_skill_level();
		long minimum_skill_level = skill_level;
		for (long team_index = 1; team_index < m_team_count; team_index++)
		{
			skill_level = m_teams[team_index].get_skill_level();
			minimum_skill_level = MIN(minimum_skill_level, skill_level);
		}
		return minimum_skill_level;
	}

	inline long c_game_teams::get_skill_level_imbalance() const
	{
		return get_maximum_skill_level() - get_minimum_skill_level();
	}

	inline long c_game_teams::get_maximum_player_count() const
	{
		match_assert(THIS_FILE, 731, m_team_count>0);
		long player_count = m_teams[0].get_player_count();
		long maximum_player_count = player_count;
		for (long team_index = 1; team_index < m_team_count; team_index++)
		{
			player_count = get_team(team_index).get_player_count();
			maximum_player_count = MAX(maximum_player_count, player_count);
		}
		return maximum_player_count;
	}

	inline long c_game_teams::get_minimum_player_count() const
	{
		match_assert(THIS_FILE, 748, m_team_count>0);
		long player_count = m_teams[0].get_player_count();
		long minimum_player_count = player_count;
		for (long team_index = 1; team_index < m_team_count; team_index++)
		{
			player_count = m_teams[team_index].get_player_count();
			minimum_player_count = MIN(minimum_player_count, player_count);
		}
		return minimum_player_count;
	}

	inline long c_game_teams::get_player_count_imbalance() const
	{
		return get_maximum_player_count() - get_minimum_player_count();
	}

	inline long c_game_teams::get_pairwise_total_skill_imbalance() const
	{
		match_assert(THIS_FILE, 770, m_team_count>0);
		long maximum_player_count = get_maximum_player_count();
		long pairwise_total_skill_imbalance = 0;
		for (long player_index = 0; player_index < maximum_player_count; player_index++)
		{
			long pair_skill_level;
			if (player_index < get_team(0).get_player_count())
			{
				pair_skill_level = get_team(0).get_player(player_index).get_skill_level();
			}
			else
			{
				pair_skill_level = 0;
			}
			long maximum_pair_skill_level = pair_skill_level;
			long minimum_pair_skill_level = pair_skill_level;
			for (long team_index = 1; team_index < m_team_count; team_index++)
			{
				if (player_index < get_team(team_index).get_player_count())
				{
					pair_skill_level = get_team(team_index).get_player(player_index).get_skill_level();
				}
				else
				{
					pair_skill_level = 0;
				}
				maximum_pair_skill_level = MAX(maximum_pair_skill_level, pair_skill_level);
				minimum_pair_skill_level = MIN(minimum_pair_skill_level, pair_skill_level);
			}
			long pair_skill_imbalance = maximum_pair_skill_level - minimum_pair_skill_level;
			pairwise_total_skill_imbalance += pair_skill_imbalance;
		}
		return pairwise_total_skill_imbalance;
	}

	inline void c_game_teams::print(long indent) const
	{
		if (k_enable_prints)
		{
			printf("%*steams player count imbalance %d, skill imbalance %d, pair imbalance %d\n", indent, "", get_player_count_imbalance(), get_skill_level_imbalance(), get_pairwise_total_skill_imbalance());
			for (long team_index = 0; team_index < m_team_count; team_index++)
			{
				printf("%*steam %d\n", indent + 4, "", team_index);
				m_teams[team_index].print(indent + 4);
			}
		}
	}

	inline long c_game_teams::get_smallest_and_less_skillfull()
	{
		match_assert(THIS_FILE, 834, m_team_count>0);
		long smallest_and_less_skillfull_team_index = 0;
		for (long test_team_index = 1; test_team_index < m_team_count; test_team_index++)
		{
			if (m_teams[test_team_index].get_player_count() < get_team(smallest_and_less_skillfull_team_index).get_player_count()
				|| (m_teams[test_team_index].get_player_count() == get_team(smallest_and_less_skillfull_team_index).get_player_count()
					&& m_teams[test_team_index].get_skill_level() < get_team(smallest_and_less_skillfull_team_index).get_skill_level()))
			{
				smallest_and_less_skillfull_team_index = test_team_index;
			}
		}
		return smallest_and_less_skillfull_team_index;
	}

	inline c_greedy_team_picker::c_greedy_team_picker()
	{
		m_teams_valid = false;
	}

	inline c_game_teams const &c_greedy_team_picker::get_teams() const
	{
		match_assert(THIS_FILE, 1022, m_teams_valid);
		return m_teams;
	}

	inline bool c_greedy_team_picker::pick_teams(c_group const &group, long team_count, long maximum_team_size)
	{
		m_maximum_team_size = maximum_team_size;
		m_teams_valid = false;
		m_teams.set_empty_teams(team_count);
		c_group remaining_group = group;
		while (remaining_group.get_squad_count() > 0)
		{
			c_squad squad;
			remaining_group.remove_biggest_and_most_skillfull(squad);
			long team_index = m_teams.get_smallest_and_less_skillfull();
			m_teams.add_squad(team_index, squad);
		}
		m_teams_valid = m_teams.get_maximum_player_count() <= maximum_team_size;
		return m_teams_valid;
	}

	inline c_team_improver::c_team_improver()
	{
		m_improved_teams_valid = false;
	}

	inline c_game_teams const &c_team_improver::get_teams()
	{
		return m_teams;
	}

	inline bool c_team_improver::improve_teams(c_game_teams const &teams)
	{
		bool improved = false;
		m_teams = teams;
		while (improve())
		{
			improved = true;
		}
		return improved;
	}

	inline bool c_team_improver::improve()
	{
		m_improved_teams_valid = false;
		for (long team_index_a = 0; team_index_a < m_teams.get_team_count() - 1; team_index_a++)
		{
			for (long team_index_b = team_index_a + 1; team_index_b < m_teams.get_team_count(); team_index_b++)
			{
				improve_by_team_trading(team_index_a, team_index_b);
			}
		}
		if (m_improved_teams_valid)
		{
			m_teams = m_improved_teams;
		}
		return m_improved_teams_valid;
	}

	inline void c_team_improver::improve_by_team_trading(long team_index_a, long team_index_b)
	{
		c_team const &team_1 = m_teams.get_team(team_index_a);
		c_team const &team_2 = m_teams.get_team(team_index_b);
		long player_imbalance = team_1.get_player_count() - team_2.get_player_count();
		player_imbalance = ABS(player_imbalance);

		for (long squad_index_a = 0; squad_index_a < team_1.get_squad_count(); squad_index_a++)
		{
			c_squad const &squad_a = team_1.get_squad(squad_index_a);
			for (long squad_index_b = 0; squad_index_b < team_2.get_squad_count(); squad_index_b++)
			{
				c_squad const &squad_b = team_2.get_squad(squad_index_b);
				if (squad_a.get_big_squad() == squad_b.get_big_squad())
				{
					long delta = squad_a.get_player_count() - squad_b.get_player_count();
					long new_team_a_count = team_1.get_player_count() - delta;
					long new_team_b_count = team_2.get_player_count() + delta;
					long team_delta = new_team_a_count - new_team_b_count;
					team_delta = ABS(team_delta);
					if (team_delta <= player_imbalance)
					{
						c_game_teams test_teams = m_teams;
						test_teams.remove_squad(team_index_a, squad_a);
						test_teams.remove_squad(team_index_b, squad_b);
						test_teams.add_squad(team_index_a, squad_b);
						test_teams.add_squad(team_index_b, squad_a);

						bool better = false;
						c_game_teams const &best_teams = m_improved_teams_valid ? m_improved_teams : m_teams;
						if (test_teams.get_player_count_imbalance() < best_teams.get_player_count_imbalance())
						{
							better = true;
						}
						else if (test_teams.get_player_count_imbalance() == best_teams.get_player_count_imbalance())
						{
							long best_score = best_teams.get_skill_level_imbalance() * 7 + best_teams.get_pairwise_total_skill_imbalance() * 3;
							long test_score = test_teams.get_skill_level_imbalance() * 7 + test_teams.get_pairwise_total_skill_imbalance() * 3;
							if (test_score < best_score)
							{
								better = true;
							}
						}

						if (better)
						{
							m_improved_teams_valid = true;
							m_improved_teams = test_teams;
						}
					}
				}
			}
		}
	}

#ifdef OPENH2_NATIVE
	/* port: the picker stores teams in c_game_teams, even when the hopper allows more. */
	static bool team_sizes_valid(long team_count, long maximum_team_size)
	{
		return team_count > 0 && team_count <= c_game_teams::k_maximum_team_count &&
			maximum_team_size > 0 && maximum_team_size <= k_maximum_player_count / team_count;
	}
#endif

	bool can_pick_teams(
		long in_team_count,
		long in_maximum_team_size,
		bool in_big_squad_restrictions_enabled,
		long in_minimum_big_squad_size,
		long in_maximum_big_squad_size,
		bool in_keep_squads_together,
		long in_player_count,
		long const *in_player_squads,
		long *out_minimum_team_imbalance)
	{
		bool teams_picked;
		long player_skills[k_maximum_player_count];
		long player_teams[k_maximum_player_count];

#ifdef OPENH2_NATIVE
		/* port: check the trial roster and its result before the debug assertions. */
		if (in_player_count < 0 || in_player_count > k_maximum_player_count || !out_minimum_team_imbalance)
			return false;
#endif
		match_assert(THIS_FILE, 1188, in_player_count<=k_maximum_player_count);
		csmemset(player_skills, 0, sizeof(player_skills));

		teams_picked = pick_teams(
			in_team_count,
			in_maximum_team_size,
			in_big_squad_restrictions_enabled,
			in_minimum_big_squad_size,
			in_maximum_big_squad_size,
			in_keep_squads_together,
			in_player_count,
			in_player_squads,
			player_skills,
			false,
			player_teams);
		if (teams_picked)
		{
			long team_sizes[k_maximum_player_count];
			csmemset(team_sizes, 0, sizeof(team_sizes));
			for (long player_index = 0; player_index < in_player_count; player_index++)
			{
				long player_team_index = player_teams[player_index];
				match_assert(THIS_FILE, 1216, player_team_index>=0&&player_team_index<in_team_count);
				team_sizes[player_team_index]++;
			}

			long minimum_team_size = team_sizes[0];
			long maximum_team_size = team_sizes[0];
			for (long team_index = 1; team_index < in_team_count; team_index++)
			{
				minimum_team_size = MIN(minimum_team_size, team_sizes[team_index]);
				maximum_team_size = MAX(maximum_team_size, team_sizes[team_index]);
			}

			match_assert(THIS_FILE, 1229, minimum_team_size>=0&&minimum_team_size<=maximum_team_size&&maximum_team_size<=in_maximum_team_size);
			*out_minimum_team_imbalance = maximum_team_size - minimum_team_size;
		}
		return teams_picked;
	}

	bool can_add_squad(
		long in_squad_size_to_add,
		long in_team_count,
		long in_maximum_team_size,
		bool in_big_squad_restrictions_enabled,
		long in_minimum_big_squad_size,
		long in_maximum_big_squad_size,
		bool in_keep_squads_together,
		long in_maximum_allowable_team_imbalance,
		long in_player_count,
		long *in_player_squads)
	{
#ifdef OPENH2_NATIVE
		/* port: check the combined roster before constructing the candidate squad. */
		if (!team_sizes_valid(in_team_count, in_maximum_team_size) ||
			in_player_count < 0 || in_player_count > k_maximum_player_count ||
			(in_player_count && !in_player_squads) || in_squad_size_to_add <= 0 ||
			in_squad_size_to_add > in_team_count * in_maximum_team_size - in_player_count ||
			in_maximum_allowable_team_imbalance < 0 || in_maximum_allowable_team_imbalance > k_maximum_player_count ||
			(in_big_squad_restrictions_enabled &&
				(in_minimum_big_squad_size < 0 || in_minimum_big_squad_size > in_maximum_big_squad_size)))
			return false;
#endif
		match_assert(THIS_FILE, 1250, in_team_count>0&&in_team_count<=k_maximum_team_count);
		match_assert(THIS_FILE, 1251, in_maximum_team_size>0);
		match_assert(THIS_FILE, 1252, !in_big_squad_restrictions_enabled||(in_minimum_big_squad_size>=0&&in_minimum_big_squad_size<=in_maximum_big_squad_size));
		match_assert(THIS_FILE, 1253, in_maximum_allowable_team_imbalance>=0&&in_maximum_allowable_team_imbalance<=k_maximum_player_count);

		long maximum_player_count = in_maximum_team_size * in_team_count;
		match_assert(THIS_FILE, 1257, maximum_player_count>=0&&maximum_player_count<=k_maximum_player_count);

		long new_player_count = in_player_count + in_squad_size_to_add;
		match_assert(THIS_FILE, 1261, new_player_count<=maximum_player_count);

		long player_space_available = maximum_player_count - new_player_count;
		long squad_count = 0;
		long new_player_squads[k_maximum_player_count];

		for (long player_index = 0; player_index < in_player_count; player_index++)
		{
			long player_squad_index = in_player_squads[player_index];
#ifdef OPENH2_NATIVE
			/* port: leave a squad index for the new players. */
			if (player_squad_index < 0 || player_squad_index >= k_maximum_squad_count - 1)
				return false;
#endif
			match_assert(THIS_FILE, 1271, player_squad_index>=0&&player_squad_index<k_maximum_squad_count);
			squad_count = MAX(squad_count, player_squad_index + 1);
			new_player_squads[player_index] = in_player_squads[player_index];
		}

		long new_squad_count = squad_count + 1;
		match_assert(THIS_FILE, 1279, new_squad_count>=0&&new_squad_count<=k_maximum_squad_count);

		for (long player_index = in_player_count; player_index < new_player_count; player_index++)
		{
			new_player_squads[player_index] = new_squad_count - 1;
		}

		long minimum_team_imbalance = NONE;
		bool valid = can_pick_teams(
			in_team_count,
			in_maximum_team_size,
			in_big_squad_restrictions_enabled,
			in_minimum_big_squad_size,
			in_maximum_big_squad_size,
			in_keep_squads_together,
			new_player_count,
			new_player_squads,
			&minimum_team_imbalance);
		if (valid)
		{
			match_assert(THIS_FILE, 1301, player_space_available>=0);
			match_assert(THIS_FILE, 1302, minimum_team_imbalance>=0);
			minimum_team_imbalance = MAX(0, minimum_team_imbalance - player_space_available);
			valid = minimum_team_imbalance <= in_maximum_allowable_team_imbalance;
		}
		return valid;
	}

	bool pick_teams(
		long in_team_count,
		long in_maximum_team_size,
		bool in_big_squad_restrictions_enabled,
		long in_minimum_big_squad_size,
		long in_maximum_big_squad_size,
		bool in_keep_squads_together,
		long player_count,
		long const *in_player_squads,
		long const *in_player_skills,
		bool in_improve_teams,
		long *out_player_teams)
	{
#ifdef OPENH2_NATIVE
		/* port: check both the trial and final selection against the picker tables. */
		if (!team_sizes_valid(in_team_count, in_maximum_team_size) ||
			player_count < 0 || player_count > in_team_count * in_maximum_team_size ||
			(player_count && (!in_player_skills || !out_player_teams || (in_keep_squads_together && !in_player_squads))))
			return false;
#endif
		c_squad squads[k_maximum_squad_count];

		for (long player_index = 0; player_index < player_count; player_index++)
		{
			long squad_index;
			if (in_keep_squads_together)
			{
				squad_index = in_player_squads[player_index];
			}
			else
			{
				squad_index = player_index;
			}
#ifdef OPENH2_NATIVE
			/* port: only use a squad that fits the local table. */
			if (squad_index < 0 || squad_index >= k_maximum_squad_count)
				return false;
#endif
			match_assert(THIS_FILE, 1341, squad_index>=0&&squad_index<c_group::k_maximum_squad_count);
			c_player player;
			player.set_index(player_index);
			player.set_skill_level(in_player_skills[player_index]);
			squads[squad_index].add_player(player);
		}

		c_group group;
		for (long squad_index = 0; squad_index < k_maximum_squad_count; squad_index++)
		{
			if (squads[squad_index].get_player_count() > 0)
			{
				c_squad &squad = squads[squad_index];
				squad.set_index(squad_index);
				if (in_big_squad_restrictions_enabled
					&& squad.get_player_count() >= in_minimum_big_squad_size
					&& squad.get_player_count() <= in_maximum_big_squad_size)
				{
					squad.set_big_squad();
				}
				group.add_squad(squad);
			}
		}

		match_assert(THIS_FILE, 1372, group.get_player_count()==player_count);
		if (k_enable_prints)
		{
			printf("%*sstarting group\n", 4, "");
			group.print(8);
		}

		c_greedy_team_picker greedy_picker;
		bool teams_picked = false;
		if (greedy_picker.pick_teams(group, in_team_count, in_maximum_team_size))
		{
			if (k_enable_prints)
			{
				printf("%*sgreedy picked teams\n", 4, "");
				greedy_picker.get_teams().print(8);
			}

			c_team_improver team_improver;
			bool improved_teams_valid = in_improve_teams && team_improver.improve_teams(greedy_picker.get_teams());
			if (improved_teams_valid)
			{
				if (k_enable_prints)
				{
					printf("%*simproved teams\n", 4, "");
					team_improver.get_teams().print(8);
				}
			}
			else if (k_enable_prints)
			{
				printf("    failed to improve teams\n");
			}

			c_game_teams const &teams = improved_teams_valid ? team_improver.get_teams() : greedy_picker.get_teams();
			for (long team_index = 0; team_index < teams.get_team_count(); team_index++)
			{
				c_team const &team = teams.get_team(team_index);
				for (long team_player_index = 0; team_player_index < team.get_player_count(); team_player_index++)
				{
					c_player const &player = team.get_player(team_player_index);
					long player_index = player.get_index();
					match_assert(THIS_FILE, 1423, player_index>=0&&player_index<player_count);
					out_player_teams[player_index] = team_index;
				}
			}
			teams_picked = true;
		}
		else if (k_enable_prints)
		{
			printf("    failed to pick teams by greedy\n");
		}
		return teams_picked;
	}
}
