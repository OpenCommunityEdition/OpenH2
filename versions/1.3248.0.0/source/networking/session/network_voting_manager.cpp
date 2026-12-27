#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/session/network_text_chat_queue.h"
#include "networking/session/network_voting_manager.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_voting_manager.cpp"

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

c_network_voting_manager::c_network_voting_manager(
	void)
{
	m_active_ballot = NULL;
	csmemset(&m_session_id, 0, sizeof(m_session_id));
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
	match_assert(THIS_FILE, 613, m_active_ballot!=NULL);
	match_assert(THIS_FILE, 614, m_active_ballot->ballot_status==_ballot_status_pending);
	match_assert(THIS_FILE, 615, m_active_ballot->ballot_type==_ballot_type_custom_match);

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
	match_assert(THIS_FILE, 670, m_active_ballot!=NULL);
	match_assert(THIS_FILE, 671, m_active_ballot->ballot_status==_ballot_status_closed);

	m_active_ballot->ballot_status = _ballot_status_finished;
}

long c_network_voting_manager::get_sponsor_player_index(
	void) const
{
	return m_active_ballot != NULL ? m_active_ballot->sponsor_player_index : NONE;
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
