#ifndef __NETWORK_VOTING_MANAGER_H__
#define __NETWORK_VOTING_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_constants.h"
#include "networking/session/network_session_vote_state.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

/* in the order of their names in the table of texts */
enum e_voting_error
{
	_voting_error_none = 0,
	_voting_error_unknown,
	_voting_error_failed,
	_voting_error_vote_in_progress,
	_voting_error_proposer_blocked,
	_voting_error_invalid_proposal,
	_voting_error_no_ballot,
	_voting_error_player_already_voted,
	_voting_error_player_ineligible,
	k_voting_error_count
};

/* assertions name _ballot_status_pending and _ballot_status_closed, the others are ours */
enum e_ballot_status
{
	_ballot_status_pending = 0,
	_ballot_status_open,
	_ballot_status_invalid,
	_ballot_status_closed,
	_ballot_status_finished,
	k_ballot_status_count
};

/* names are ours */
enum e_ballot_vote
{
	_ballot_vote_pending = 0,
	_ballot_vote_for,
	_ballot_vote_against,
	_ballot_vote_absent,
	_ballot_vote_ineligible,
	k_ballot_vote_count
};

/* names are ours */
enum e_ballot_decision
{
	_ballot_decision_none = 0,
	_ballot_decision_passed,
	_ballot_decision_failed,
	k_ballot_decision_count
};

enum
{
	k_ballot_variant_name_length = 17,
	k_ballot_map_name_length = 32
};

/* ---------- forward declarations */

struct s_network_session_membership;

/* ---------- types */

/* what a player asked for: who looks up the match gets these */
struct s_ballot_match_names
{
	wchar_t variant_name[k_ballot_variant_name_length];
	wchar_t map_name[k_ballot_map_name_length];
};

/* Who looks up the match gives this and gets it back when the vote has passed. Nothing in the program calls either function, so what is in it is not known, only its size. */
struct s_ballot_custom_match
{
	long data[134];
};

struct s_ballot
{
	bool is_open(void) const;
	dword get_time_since_opened(void) const;

	e_ballot_type ballot_type;
	e_ballot_status ballot_status;
	long sponsor_player_index;
	dword open_time;
	e_ballot_vote votes[k_network_maximum_players_per_session];
	short vote_counts[k_ballot_vote_count];
	e_ballot_decision decision;
	dword decision_time;
	long boot_player_index;
	s_ballot_match_names match_names;
	s_ballot_custom_match custom_match;
};

/* The votes of the players of a dedicated server. The names of the functions are ours. */
class c_network_voting_manager
{
public:
	c_network_voting_manager(void);
	~c_network_voting_manager(void);

	static void set_allowed_ballots(dword const *allowed_ballot_types);

	void update(void);
	e_voting_error handle_command(wchar_t *const *arguments, long argument_count, long command, long player_index);

	s_ballot_match_names const *get_pending_custom_match(void) const;
	void provide_custom_match(s_ballot_custom_match const *custom_match);
	bool get_passed_ballot(e_ballot_type *ballot_type, long *boot_player_index, s_ballot_custom_match const **custom_match) const;
	void finish_passed_ballot(void);
	long get_sponsor_player_index(void) const;

private:
	bool player_is_blocked(long player_index) const;
	e_ballot_type get_ballot_type(wchar_t const *name) const;
	e_ballot_vote get_vote(wchar_t const *text, wchar_t const *const *parameter) const;
	s_ballot *create_ballot(long player_index, e_ballot_type ballot_type, wchar_t const *name, wchar_t const *const *parameter);
	s_ballot *delete_ballot(void);
	bool players_are_teammates(s_network_session_membership const *membership, long player_index, long other_player_index) const;
	void exclude_other_teams(s_network_session_membership const *membership, s_ballot *ballot) const;
	void count_votes(s_ballot *ballot) const;

	s_transport_secure_identifier m_session_id;
	s_ballot *m_active_ballot;
};

/* ---------- prototypes */

void network_voting_set_allowed_ballots(dword const *allowed_ballot_types);
e_voting_error network_voting_get_error_from_string(wchar_t const *string);
wchar_t const *network_voting_get_error_string(e_voting_error error);

#endif // __NETWORK_VOTING_MANAGER_H__
