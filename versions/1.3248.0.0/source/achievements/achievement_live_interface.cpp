#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_live_interface.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "interface/user_interface_guide.h"
#include "networking/panorama/panorama_achievements.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\achievements\\achievement_live_interface.cpp"

enum
{
	k_upload_timeout_milliseconds = 7000
};

/* ---------- public code */

bool achievement_live_interface::signed_in_to_live(void)
{
	return user_interface_guide_get()->signin_state == _xlive_signin_state_signed_in_to_live;
}

achievement_live_interface::achievement_live_interface(void) :
	m_any_queued(false),
	m_upload_start_time(0),
	m_upload_in_progress(false)
{
	error(_error_silent, "achievements: live_interface constructor");

	for (long achievement_index = 0; achievement_index < k_achievement_count; achievement_index++)
	{
		m_queued[achievement_index] = false;
		m_uploading[achievement_index] = false;
		m_achievements[achievement_index].user_index = 0;
		m_achievements[achievement_index].achievement_id = 0;
	}

	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
}
