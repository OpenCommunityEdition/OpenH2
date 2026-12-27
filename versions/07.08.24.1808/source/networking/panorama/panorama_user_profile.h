#ifndef __PANORAMA_USER_PROFILE_H__
#define __PANORAMA_USER_PROFILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- forward declarations */

struct s_xlive_profile_settings;

/* ---------- types */

/* What Live knows of the user: only the region. The assertions name some of the members; the name of the class and those of its functions are ours. */
class c_panorama_user_profile
{
public:
	c_panorama_user_profile(void);
	void initialize(void);
	void dispose(void);
	void update(void);
	bool start_download(void);
	bool cancel_download(void);
	bool download_pending(void) const;
	long get_region(void) const;

private:
	void download_completed(void);
	void begin_download(void);
	void update_download(void);

	void (c_panorama_user_profile::*m_state)(void);
	s_xlive_overlapped m_overlapped;
	s_xlive_profile_settings *m_pending_settings;
	unsigned long m_pending_settings_size;
	long m_region;
	bool m_valid;
	bool m_download_pending;
};

#endif // __PANORAMA_USER_PROFILE_H__
