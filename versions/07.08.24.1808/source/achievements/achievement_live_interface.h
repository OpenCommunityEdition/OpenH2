#ifndef __ACHIEVEMENT_LIVE_INTERFACE_H__
#define __ACHIEVEMENT_LIVE_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_list.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- types */

/* The names of the class, its functions and most members are ours; m_upload_in_progress comes from an assertion. */
class achievement_live_interface
{
public:
	achievement_live_interface(void);

	static bool signed_in_to_live(void);

	void queue_achievement(long achievement_index);
	void force_upload(void);
	void update(void);
	void process_live_signin_state(bool signed_in);

private:
	void retry_uploads(void);
	void process_upload(bool force);
	void start_upload(void);

	bool m_queued[k_achievement_count];
	bool m_any_queued;
	unsigned long m_upload_start_time;
	bool m_upload_in_progress;
	bool m_uploading[k_achievement_count];
	s_xlive_user_achievement m_achievements[k_achievement_count];
	s_xlive_overlapped m_overlapped;
};

#endif // __ACHIEVEMENT_LIVE_INTERFACE_H__
