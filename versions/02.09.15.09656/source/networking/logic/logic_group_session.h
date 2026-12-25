#ifndef __LOGIC_GROUP_SESSION_H__
#define __LOGIC_GROUP_SESSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_session.h"

/* ---------- forward declarations */

struct s_network_session_join_request;
struct s_player_identifier;
struct s_transport_secure_nonce;
struct transport_address;

/* ---------- types */

class c_group_session_request_handler :
	public c_network_session_request_handler
{
public:
	enum e_join_request_mode
	{
		_join_request_mode_enqueue = 0,
		_join_request_mode_accept_existing,
		_join_request_mode_accept_best,
		k_join_request_mode_count
	};

	void initialize(c_network_session *session);
	void dispose();
	static char const *get_join_request_mode_string(e_join_request_mode join_request_mode);
	void set_join_request_mode(e_join_request_mode join_request_mode);
	e_join_request_mode get_join_request_mode() const;
	void update();
	virtual void handle_join_request(transport_address const *address, s_network_session_join_request const *join_request);
	virtual void peer_leave_notification(s_transport_secure_nonce const *party_nonce);
	virtual void disconnect_notification();
	virtual bool can_add_player(s_player_identifier const *player_identifier) const;
	void acknowledge_all_pending_join_requests(long default_refuse_reason);
	long get_join_request_count() const;

private:
	struct s_join_request_list_node;

	void eject_party(s_transport_secure_nonce const *party_nonce);
	bool validate_join_request(s_network_session_join_request const *join_request);
	bool add_join_request(transport_address const *address, s_network_session_join_request const *join_request);
	void remove_join_request(s_join_request_list_node const *node);
	bool is_duplicate_join_request(s_network_session_join_request const *join_request);

	c_network_session *m_session;
	e_join_request_mode m_join_request_mode;
	s_join_request_list_node *m_pending_join_request_list;
	long m_pending_join_request_count;
};

#endif // __LOGIC_GROUP_SESSION_H__
