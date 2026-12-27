#ifndef __PANORAMA_FRIENDS_H__
#define __PANORAMA_FRIENDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- forward declarations */

struct s_transport_secure_identifier;

/* ---------- constants */

enum
{
	k_panorama_friends_block_count = 2
};

/* ---------- types */

struct s_panorama_friends_block
{
	unsigned long buffer_size;
	s_xlive_friend *buffer;
	unsigned long friend_count;
};

/* The friends of the user. The assertions name some of the members; the name of the class and those of its functions are ours. */
class c_panorama_friends
{
public:
	c_panorama_friends(void);
	void initialize(void);
	void dispose(void);
	void update(void);
	void start_enumeration(void);
	bool enumeration_active(void) const;
	void cancel(void);
	long get_update_number(void) const;
	long get_friend_count(void) const;
	bool session_has_friends(s_transport_secure_identifier const *session_id) const;
	unsigned long get_friend_count_in_session(s_transport_secure_identifier const *session_id) const;
	bool is_friend(t_xuid const *xuid) const;
	unsigned long get_friend_sessions(s_transport_secure_identifier *session_ids, unsigned long maximum_session_count) const;

private:
	unsigned long count_friends_in_session(s_transport_secure_identifier const *session_id, bool any) const;
	void enumeration_completed(void);
	void create_enumerator(void);
	void begin_enumeration(void);
	void update_enumeration(void);

	void (c_panorama_friends::*m_state)(void);
	s_xlive_overlapped m_overlapped;
	void *m_enumerator;
	long m_update_number;
	s_panorama_friends_block m_friends_block[k_panorama_friends_block_count];
	s_panorama_friends_block *m_pending_friends_block;
	s_panorama_friends_block *m_current_friends_block;
	bool m_valid;
	bool m_op_pending;
};

#endif // __PANORAMA_FRIENDS_H__
