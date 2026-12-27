/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_time.h"
#include "networking/replication/replication_event.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\replication\\replication_event.cpp"

/* ---------- public code */

void c_replication_outgoing_event::make_ready()
{
	match_assert(THIS_FILE, 14, m_state==_replication_event_state_initializing);
	match_assert(THIS_FILE, 15, m_outgoing_mask==0);
	match_assert(THIS_FILE, 16, m_pending_acknowledgement_mask==0);
	m_state = _replication_event_state_ready;
	m_timestamp = network_time_get();
}

#ifdef DEBUG
void c_replication_outgoing_event::validate() const
{
	match_assert(THIS_FILE, 25, m_state>=0 && m_state<k_replication_event_state_count);
	match_assert(THIS_FILE, 28, (m_pending_acknowledgement_mask & m_outgoing_mask)==m_pending_acknowledgement_mask);
	if (m_state > _replication_event_state_initializing)
	{
		match_assert(THIS_FILE, 33, m_outgoing_mask | m_pending_acknowledgement_mask);
	}
}
#endif
