/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/session/network_text_chat_queue.h"
#include "networking/session/network_voting_manager.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\session\\network_voting_manager.cpp"

enum
{
	k_ballot_duration_msec = 60000,
	k_finished_ballot_display_msec = 5000,
	k_restriction_msec = 60000
};

/* ---------- types */

/* a player whose vote failed has to wait longer every time before the next one; names are ours */
struct s_voting_restriction
{
	long failed_ballot_count;
	dword blocked_until_time;
};

struct s_ballot_name
{
	wchar_t const *name;
	e_ballot_type ballot_type;
	bool allowed;
};

struct s_voting_error_name
{
	wchar_t const *name;
	e_voting_error error;
};

/* ---------- globals */

static dword g_allowed_ballot_types;
static s_voting_restriction g_restrictions[k_network_maximum_players_per_session];

static s_voting_error_name g_voting_error_names[k_voting_error_count] =
{
	{ L"_voting_error_none", _voting_error_none },
	{ L"_voting_error_unknown", _voting_error_unknown },
	{ L"_voting_error_failed", _voting_error_failed },
	{ L"_voting_error_vote_in_progress", _voting_error_vote_in_progress },
	{ L"_voting_error_proposer_blocked", _voting_error_proposer_blocked },
	{ L"_voting_error_invalid_proposal", _voting_error_invalid_proposal },
	{ L"_voting_error_no_ballot", _voting_error_no_ballot },
	{ L"_voting_error_player_already_voted", _voting_error_player_already_voted },
	{ L"_voting_error_player_ineligible", _voting_error_player_ineligible }
};

/* ---------- code */

dword s_ballot::get_time_since_opened(
	void) const
{
	return network_time_get() - open_time;
}

bool s_ballot::is_open(
	void) const
{
	return ballot_status == _ballot_status_open;
}

c_network_voting_manager::c_network_voting_manager(
	void)
{
	m_active_ballot = NULL;
	csmemset(&m_session_id, 0, sizeof(m_session_id));
}

void c_network_voting_manager::set_allowed_ballots(
	dword const *allowed_ballot_types)
{
	if (allowed_ballot_types != NULL)
	{
		g_allowed_ballot_types = *allowed_ballot_types;
	}
}

c_network_voting_manager::~c_network_voting_manager(
	void)
{
	if (m_active_ballot != NULL)
	{
		delete m_active_ballot;
		m_active_ballot = NULL;
	}
}

void c_network_voting_manager::update(
	void)
{
	c_network_session *session;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		s_network_session_vote_state const *vote_state = session->get_vote_state();

		if (m_active_ballot != NULL && m_active_ballot->ballot_status == _ballot_status_open)
		{
			match_assert(THIS_FILE, 65, session->is_host() && session->is_dedicated());

			long time_remaining = (k_ballot_duration_msec - m_active_ballot->get_time_since_opened() + 999) / 1000;

			if (m_active_ballot->decision == _ballot_decision_none)
			{
				short votes_for = m_active_ballot->vote_counts[_ballot_vote_for];
				short votes_against = m_active_ballot->vote_counts[_ballot_vote_against];
				short votes_pending = m_active_ballot->vote_counts[_ballot_vote_pending];

				if (time_remaining < 1 || votes_pending == 0)
				{
					m_active_ballot->decision = votes_for > (short)(votes_against + votes_pending) ? _ballot_decision_passed : _ballot_decision_failed;
				}
				else if (votes_for > votes_against + votes_pending)
				{
					m_active_ballot->decision = _ballot_decision_passed;
				}
				else if (votes_against > votes_for + votes_pending)
				{
					m_active_ballot->decision = _ballot_decision_failed;
				}
			}

			if (m_active_ballot->decision == _ballot_decision_none)
			{
				if (csmemcmp(&m_session_id, session->get_session_id(), sizeof(m_session_id)) == 0 &&
					m_active_ballot->ballot_type == vote_state->ballot_type)
				{
					if (m_active_ballot->vote_counts[_ballot_vote_for] != vote_state->votes_for ||
						m_active_ballot->vote_counts[_ballot_vote_against] != vote_state->votes_against ||
						m_active_ballot->vote_counts[_ballot_vote_pending] != vote_state->votes_pending ||
						time_remaining != vote_state->time_remaining)
					{
						s_network_session_vote_state new_vote_state = *vote_state;

						new_vote_state.votes_for = m_active_ballot->vote_counts[_ballot_vote_for];
						new_vote_state.votes_against = m_active_ballot->vote_counts[_ballot_vote_against];
						new_vote_state.votes_pending = m_active_ballot->vote_counts[_ballot_vote_pending];
						new_vote_state.time_remaining = time_remaining;
						session->host_set_vote_state(&new_vote_state);
						m_session_id = *session->get_session_id();
					}
				}
				else
				{
					s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
					s_network_session_vote_state new_vote_state = { 0 };

					new_vote_state.ballot_type = m_active_ballot->ballot_type;
					if (new_vote_state.ballot_type == _ballot_type_boot_player)
					{
						if (m_active_ballot->boot_player_index != NONE && TEST_BIT(membership->player_valid_flags, m_active_ballot->boot_player_index))
						{
							new_vote_state.kicked_player_identifier = membership->players[m_active_ballot->boot_player_index].player_identifier;
						}
					}
					else if (new_vote_state.ballot_type == _ballot_type_custom_match)
					{
						wcsncpy_s(new_vote_state.match_variant, NUMBEROF(new_vote_state.match_variant), m_active_ballot->match_names.variant_name, _TRUNCATE);
						wcsncpy_s(new_vote_state.match_map, NUMBEROF(new_vote_state.match_map), m_active_ballot->match_names.map_name, _TRUNCATE);
					}
					if (m_active_ballot->sponsor_player_index != NONE && TEST_BIT(membership->player_valid_flags, m_active_ballot->sponsor_player_index))
					{
						new_vote_state.sponsor_identifier = membership->players[m_active_ballot->sponsor_player_index].player_identifier;
					}
					new_vote_state.time_remaining = time_remaining;
					session->host_set_vote_state(&new_vote_state);
					m_session_id = *session->get_session_id();
				}
			}
			else
			{
				m_active_ballot->decision_time = network_time_get();
				if (m_active_ballot->decision != _ballot_decision_passed)
				{
					long restriction_msec = g_restrictions[m_active_ballot->sponsor_player_index].failed_ballot_count++ * k_restriction_msec;

					match_vassert(THIS_FILE, 161, VALID_INDEX(m_active_ballot->sponsor_player_index, NUMBEROF(g_restrictions)), "array overflow on g_restrictions");
					g_restrictions[m_active_ballot->sponsor_player_index].blocked_until_time = network_time_get() + restriction_msec;
					m_active_ballot->ballot_status = _ballot_status_finished;
				}
				else
				{
					m_active_ballot->ballot_status = _ballot_status_closed;
				}

				s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
				s_network_session_vote_state new_vote_state = { 0 };

				new_vote_state.ballot_type = m_active_ballot->ballot_type;
				if (new_vote_state.ballot_type == _ballot_type_boot_player)
				{
					if (m_active_ballot->boot_player_index != NONE && TEST_BIT(membership->player_valid_flags, m_active_ballot->boot_player_index))
					{
						new_vote_state.kicked_player_identifier = membership->players[m_active_ballot->boot_player_index].player_identifier;
					}
				}
				else if (new_vote_state.ballot_type == _ballot_type_custom_match)
				{
					wcsncpy_s(new_vote_state.match_variant, NUMBEROF(new_vote_state.match_variant), m_active_ballot->match_names.variant_name, _TRUNCATE);
					wcsncpy_s(new_vote_state.match_map, NUMBEROF(new_vote_state.match_map), m_active_ballot->match_names.map_name, _TRUNCATE);
				}
				if (m_active_ballot->sponsor_player_index != NONE && TEST_BIT(membership->player_valid_flags, m_active_ballot->sponsor_player_index))
				{
					new_vote_state.sponsor_identifier = membership->players[m_active_ballot->sponsor_player_index].player_identifier;
				}
				new_vote_state.votes_for = m_active_ballot->vote_counts[_ballot_vote_for];
				new_vote_state.votes_against = m_active_ballot->vote_counts[_ballot_vote_against];
				new_vote_state.votes_pending = m_active_ballot->vote_counts[_ballot_vote_pending];
				new_vote_state.time_remaining = 0;
				switch (m_active_ballot->decision)
				{
				case _ballot_decision_passed:
					new_vote_state.decision = _ballot_decision_passed;
					break;
				case _ballot_decision_failed:
					new_vote_state.decision = _ballot_decision_failed;
					break;
				default:
					match_vassert(THIS_FILE, 213, false, "unreachable");
					break;
				}
				session->host_set_vote_state(&new_vote_state);
				m_session_id = *match_assert_return(THIS_FILE, 218, session->get_session_id());
			}
		}

		if (m_active_ballot != NULL &&
			m_active_ballot->ballot_status == _ballot_status_finished &&
			network_time_since(m_active_ballot->decision_time) > k_finished_ballot_display_msec)
		{
			m_active_ballot = delete_ballot();
		}

		if (m_active_ballot == NULL)
		{
			if (csmemcmp(&m_session_id, session->get_session_id(), sizeof(m_session_id)) != 0 ||
				vote_state->ballot_type != _ballot_type_none)
			{
				s_network_session_vote_state new_vote_state = { 0 };

				session->host_set_vote_state(&new_vote_state);
				m_session_id = *session->get_session_id();
			}
		}
	}
	else
	{
		csmemset(&m_session_id, 0, sizeof(m_session_id));
	}
}

e_voting_error c_network_voting_manager::handle_command(
	wchar_t *const *arguments,
	long argument_count,
	long command,
	long player_index)
{
	e_voting_error error = _voting_error_unknown;

	if (arguments != NULL)
	{
		wchar_t const *name = arguments[0];
		wchar_t const *parameter = arguments[1];

		switch (command)
		{
		case _text_chat_metadata_vote_proposal:
			if (m_active_ballot == NULL)
			{
				error = _voting_error_none;
				if (!player_is_blocked(player_index))
				{
					e_ballot_type ballot_type = get_ballot_type(name);
					if (ballot_type != _ballot_type_none)
					{
						wchar_t const *ballot_name = parameter;

						parameter = arguments[2];
						m_active_ballot = create_ballot(player_index, ballot_type, ballot_name, &parameter);
						if (m_active_ballot == NULL)
						{
							error = _voting_error_failed;
						}
					}
					else
					{
						error = _voting_error_invalid_proposal;
					}
				}
				else
				{
					error = _voting_error_proposer_blocked;
				}
			}
			else
			{
				error = _voting_error_vote_in_progress;
			}
			break;
		case _text_chat_metadata_vote:
			if (m_active_ballot != NULL)
			{
				error = _voting_error_none;
				if (m_active_ballot->votes[player_index] != _ballot_vote_pending)
				{
					switch (m_active_ballot->votes[player_index])
					{
					case _ballot_vote_absent:
					case _ballot_vote_ineligible:
						error = _voting_error_player_ineligible;
						break;
					default:
						error = _voting_error_player_already_voted;
						break;
					}
				}
				else
				{
					m_active_ballot->votes[player_index] = get_vote(name, &parameter);
					count_votes(m_active_ballot);
				}
			}
			else
			{
				error = _voting_error_no_ballot;
			}
			break;
		default:
			match_vassert(THIS_FILE, 331, false, "unreachable");
			break;
		}
	}

	return error;
}

bool c_network_voting_manager::player_is_blocked(
	long player_index) const
{
	bool blocked = true;

	/* an original bug: the last index is one too many */
	if (player_index >= 0 && player_index <= NUMBEROF(g_restrictions))
	{
		blocked = g_restrictions[player_index].blocked_until_time != 0 && network_time_get() < g_restrictions[player_index].blocked_until_time;
	}

	return blocked;
}

e_ballot_type c_network_voting_manager::get_ballot_type(
	wchar_t const *name) const
{
	s_ballot_name ballot_names[] =
	{
		{ L"skip", _ballot_type_unknown1, TEST_BIT(g_allowed_ballot_types, _ballot_type_unknown1) },
		{ L"rematch", _ballot_type_unknown2, TEST_BIT(g_allowed_ballot_types, _ballot_type_unknown2) },
		{ L"match", _ballot_type_custom_match, TEST_BIT(g_allowed_ballot_types, _ballot_type_custom_match) },
		{ L"boot", _ballot_type_boot_player, TEST_BIT(g_allowed_ballot_types, _ballot_type_boot_player) }
	};
	e_ballot_type ballot_type = _ballot_type_none;

	if (name != NULL)
	{
		for (long name_index = 0; ballot_type == _ballot_type_none && name_index < NUMBEROF(ballot_names); name_index++)
		{
			if (_wcsicmp(name, ballot_names[name_index].name) == 0 && ballot_names[name_index].allowed)
			{
				ballot_type = ballot_names[name_index].ballot_type;
			}
		}
	}

	return ballot_type;
}

e_ballot_vote c_network_voting_manager::get_vote(
	wchar_t const *text,
	wchar_t const *const *parameter) const
{
	e_ballot_vote vote = _ballot_vote_pending;

	if (text != NULL && parameter != NULL)
	{
		switch (*text)
		{
		case 'Y':
		case 'y':
			vote = _ballot_vote_for;
			break;
		case 'N':
		case 'n':
			vote = _ballot_vote_against;
			break;
		}
	}

	return vote;
}

s_ballot *c_network_voting_manager::create_ballot(
	long player_index,
	e_ballot_type ballot_type,
	wchar_t const *name,
	wchar_t const *const *parameter)
{
	s_ballot *ballot = new s_ballot();

	if (ballot != NULL)
	{
		ballot->ballot_status = _ballot_status_invalid;

		c_network_session *session = NULL;
		s_network_session_membership const *membership = NULL;

		if (network_life_cycle_in_squad_session(&session))
		{
			membership = session->get_session_membership(NULL, NULL);
		}

		if (session != NULL && membership != NULL)
		{
			dword player_number;

			ballot->ballot_type = ballot_type;
			ballot->sponsor_player_index = player_index;
			ballot->open_time = network_time_get();
			ballot->boot_player_index = NONE;
			ballot->decision = _ballot_decision_none;
			SecureZeroMemory(ballot->vote_counts, sizeof(ballot->vote_counts));
			SecureZeroMemory(&ballot->match_names, sizeof(ballot->match_names));
			SecureZeroMemory(&ballot->custom_match, sizeof(ballot->custom_match));

			for (player_number = 0; player_number < NUMBEROF(ballot->votes); player_number++)
			{
				ballot->votes[player_number] = TEST_BIT(membership->player_valid_flags, player_number) ? _ballot_vote_pending : _ballot_vote_absent;
			}
			ballot->votes[player_index] = _ballot_vote_for;
			ballot->vote_counts[_ballot_vote_for]++;

			switch (ballot->ballot_type)
			{
			case _ballot_type_unknown1:
			case _ballot_type_unknown2:
				ballot->ballot_status = _ballot_status_open;
				break;
			case _ballot_type_custom_match:
				{
					wchar_t const *map_name = *parameter;

					if (name != NULL && map_name != NULL)
					{
						wcsncpy_s(ballot->match_names.variant_name, name, _TRUNCATE);
						wcsncpy_s(ballot->match_names.map_name, map_name, _TRUNCATE);
						ballot->ballot_status = _ballot_status_pending;
					}
				}
				break;
			case _ballot_type_boot_player:
				if (name != NULL)
				{
					for (player_number = 0; ballot->ballot_status != _ballot_status_open && player_number < NUMBEROF(membership->players); player_number++)
					{
						if (TEST_BIT(membership->player_valid_flags, player_number) &&
							_wcsicmp(name, membership->players[player_number].current_player_data.name) == 0 &&
							players_are_teammates(membership, player_number, ballot->sponsor_player_index))
						{
							ballot->boot_player_index = player_number;
							ballot->ballot_status = _ballot_status_open;
						}
					}
					if (ballot->ballot_status == _ballot_status_open)
					{
						exclude_other_teams(membership, ballot);
					}
				}
				break;
			}
		}

		if (ballot->ballot_status == _ballot_status_invalid)
		{
			delete ballot;
			ballot = NULL;
		}
	}

	return ballot;
}

s_ballot *c_network_voting_manager::delete_ballot(
	void)
{
	if (m_active_ballot != NULL)
	{
		delete m_active_ballot;
		m_active_ballot = NULL;
	}

	return NULL;
}

bool c_network_voting_manager::players_are_teammates(
	s_network_session_membership const *membership,
	long player_index,
	long other_player_index) const
{
	bool teammates = false;

	if (membership != NULL)
	{
		if (TEST_BIT(membership->player_valid_flags, player_index) &&
			TEST_BIT(membership->player_valid_flags, other_player_index))
		{
			teammates = membership->players[player_index].current_player_data.team_index == membership->players[other_player_index].current_player_data.team_index;
		}
	}

	return teammates;
}

void c_network_voting_manager::exclude_other_teams(
	s_network_session_membership const *membership,
	s_ballot *ballot) const
{
	if (membership != NULL && ballot != NULL)
	{
		for (dword player_index = 0; player_index < NUMBEROF(ballot->votes); player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index) &&
				!players_are_teammates(membership, ballot->sponsor_player_index, player_index))
			{
				ballot->votes[player_index] = _ballot_vote_ineligible;
			}
		}
	}
}

void c_network_voting_manager::count_votes(
	s_ballot *ballot) const
{
	SecureZeroMemory(ballot->vote_counts, sizeof(ballot->vote_counts));
	if (ballot != NULL)
	{
		for (dword player_index = 0; player_index < NUMBEROF(ballot->votes); player_index++)
		{
			ballot->vote_counts[ballot->votes[player_index]]++;
		}
	}
}

s_ballot_match_names const *c_network_voting_manager::get_pending_custom_match(
	void) const
{
	if (m_active_ballot == NULL)
	{
		return NULL;
	}
	else if (m_active_ballot->ballot_status != _ballot_status_pending)
	{
		return NULL;
	}
	else if (m_active_ballot->ballot_type != _ballot_type_custom_match)
	{
		return NULL;
	}

	return &m_active_ballot->match_names;
}

void c_network_voting_manager::provide_custom_match(
	s_ballot_custom_match const *custom_match)
{
	match_assert(THIS_FILE, 611, m_active_ballot!=NULL);
	match_assert(THIS_FILE, 612, m_active_ballot->ballot_status==_ballot_status_pending);
	match_assert(THIS_FILE, 613, m_active_ballot->ballot_type==_ballot_type_custom_match);

	if (custom_match != NULL)
	{
		m_active_ballot->custom_match = *custom_match;
		m_active_ballot->ballot_status = _ballot_status_open;
	}
	else
	{
		m_active_ballot->ballot_status = _ballot_status_invalid;
	}
}

bool c_network_voting_manager::get_passed_ballot(
	e_ballot_type *ballot_type,
	long *boot_player_index,
	s_ballot_custom_match const **custom_match) const
{
	*ballot_type = _ballot_type_none;
	*boot_player_index = 0;
	*custom_match = NULL;

	if (m_active_ballot == NULL)
	{
		return false;
	}
	else if (m_active_ballot->ballot_status != _ballot_status_closed)
	{
		return false;
	}
	else if (m_active_ballot->decision != _ballot_decision_passed)
	{
		return false;
	}

	*ballot_type = m_active_ballot->ballot_type;
	if (m_active_ballot->ballot_type == _ballot_type_custom_match)
	{
		*custom_match = &m_active_ballot->custom_match;
	}
	else if (m_active_ballot->ballot_type == _ballot_type_boot_player)
	{
		*boot_player_index = m_active_ballot->boot_player_index;
	}

	return true;
}

void c_network_voting_manager::finish_passed_ballot(
	void)
{
	match_assert(THIS_FILE, 668, m_active_ballot!=NULL);
	match_assert(THIS_FILE, 669, m_active_ballot->ballot_status==_ballot_status_closed);

	m_active_ballot->ballot_status = _ballot_status_finished;
}

long c_network_voting_manager::get_sponsor_player_index(
	void) const
{
	return m_active_ballot != NULL ? m_active_ballot->sponsor_player_index : NONE;
}

e_voting_error network_voting_get_error_from_string(
	wchar_t const *string)
{
	for (long error_index = 0; error_index < k_voting_error_count; error_index++)
	{
		if (_wcsicmp(g_voting_error_names[error_index].name, string) == 0)
		{
			return g_voting_error_names[error_index].error;
		}
	}

	return _voting_error_none;
}

wchar_t const *network_voting_get_error_string(
	e_voting_error error)
{
	for (long error_index = 0; error_index < k_voting_error_count; error_index++)
	{
		if (g_voting_error_names[error_index].error == error)
		{
			return g_voting_error_names[error_index].name;
		}
	}

	return NULL;
}

void network_voting_set_allowed_ballots(
	dword const *allowed_ballot_types)
{
	c_network_voting_manager::set_allowed_ballots(allowed_ballot_types);
}
