/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama_user_profile.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\networking\\panorama\\panorama_user_profile.cpp"

enum
{
	/* XPROFILE_GAMERCARD_REGION */
	k_xlive_profile_setting_region = 0x10040005
};

/* ---------- types */

/* XUSER_DATA */
struct s_xlive_profile_setting_data
{
	byte type;
	union
	{
		long long_value;
		__int64 long64_value;
	};
};

/* XUSER_PROFILE_SETTING */
struct s_xlive_profile_setting
{
	unsigned long source;
	t_xuid xuid;
	unsigned long setting_id;
	s_xlive_profile_setting_data data;
};

/* XUSER_READ_PROFILE_SETTING_RESULT */
struct s_xlive_profile_settings
{
	unsigned long setting_count;
	s_xlive_profile_setting *settings;
};

/* ---------- prototypes */

extern "C"
{
	unsigned long __stdcall XUserReadProfileSettings(unsigned long title_id, unsigned long user_index, unsigned long setting_count, unsigned long const *setting_ids, unsigned long *results_size, s_xlive_profile_settings *results, s_xlive_overlapped *overlapped);
}

/* ---------- globals */

static unsigned long const k_profile_setting_ids[] =
{
	k_xlive_profile_setting_region
};

/* ---------- public code */

c_panorama_user_profile::c_panorama_user_profile(void)
{
	m_state = NULL;
	m_pending_settings = NULL;
	m_pending_settings_size = 0;
	m_region = 0;
	m_valid = false;
	m_download_pending = false;
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
}

void c_panorama_user_profile::initialize(void)
{
}

void c_panorama_user_profile::dispose(void)
{
	if (m_download_pending)
	{
		cancel_download();
	}
}

void c_panorama_user_profile::update(void)
{
	if (m_state)
	{
		(this->*m_state)();
	}
}

bool c_panorama_user_profile::start_download(void)
{
	cancel_download();
	NETWORK_EVENT(_network_event_level_verbose, ("Panorama Profile: state changed to 'start_download'"));
	m_state = &c_panorama_user_profile::begin_download;
	m_download_pending = true;

	return true;
}

bool c_panorama_user_profile::cancel_download(void)
{
	bool cancelled = false;

	if (m_download_pending)
	{
		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			XCancelOverlapped(&m_overlapped);
		}

		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		m_download_pending = false;
		NETWORK_EVENT(_network_event_level_verbose, ("Panorama Profile: state changed to 'NONE'"));
		m_state = NULL;
		m_valid = false;
		cancelled = true;
	}

	return cancelled;
}

bool c_panorama_user_profile::download_pending(void) const
{
	return m_download_pending;
}

/* ---------- private code */

void c_panorama_user_profile::download_completed(void)
{
	NETWORK_EVENT(_network_event_level_verbose, ("Panorama Profile: downloaded %u settings", m_pending_settings->setting_count));

	s_xlive_profile_setting const *settings = m_pending_settings->settings;
	match_assert(THIS_FILE, 109, settings!=NULL);
	if (settings != NULL)
	{
		for (unsigned long setting_index = 0; setting_index < m_pending_settings->setting_count; setting_index++)
		{
			if (settings[setting_index].setting_id == k_xlive_profile_setting_region)
			{
				m_region = settings[setting_index].data.long_value;
			}
		}
	}

	match_assert(THIS_FILE, 126, m_download_pending==true);

	m_download_pending = false;
	m_valid = true;
	m_state = NULL;
	NETWORK_EVENT(_network_event_level_verbose, ("Panorama Profile: state changed to 'NONE'"));
}

void c_panorama_user_profile::begin_download(void)
{
	unsigned long settings_size = 0;
	unsigned long result = XUserReadProfileSettings(0, 0, NUMBEROF(k_profile_setting_ids), k_profile_setting_ids, &settings_size, NULL, NULL);

	if (result == ERROR_INSUFFICIENT_BUFFER && settings_size > 0)
	{
		if (settings_size > m_pending_settings_size)
		{
			if (m_pending_settings != NULL)
			{
				match_free(THIS_FILE, 155, m_pending_settings);
				m_pending_settings = NULL;
				m_pending_settings_size = 0;
			}

			m_pending_settings = (s_xlive_profile_settings *)match_malloc(THIS_FILE, 160, settings_size);
			if (m_pending_settings != NULL)
			{
				m_pending_settings_size = settings_size;
			}
		}
	}
	else
	{
		unsigned long extended_error = XGetOverlappedExtendedError(NULL);
		NETWORK_EVENT(_network_event_level_error, ("Panorama Profile: size retrieval failed result=0x%08X, extended_error=0x%08X", result, extended_error));
	}

	if (m_pending_settings_size > 0)
	{
		result = XUserReadProfileSettings(0, 0, NUMBEROF(k_profile_setting_ids), k_profile_setting_ids, &settings_size, m_pending_settings, &m_overlapped);
		if (result == ERROR_IO_PENDING)
		{
			m_state = &c_panorama_user_profile::update_download;
			NETWORK_EVENT(_network_event_level_verbose, ("Panorama Profile: state changed to 'pending_download'"));
		}
		else
		{
			match_assert(THIS_FILE, 197, result!=ERROR_SUCCESS);
			NETWORK_EVENT(_network_event_level_error, ("Panorama Profile: failed to download profile from Live: 0x%x", result));
		}
	}

	if (m_state == &c_panorama_user_profile::begin_download)
	{
		cancel_download();
	}
}

void c_panorama_user_profile::update_download(void)
{
	unsigned long result;

	match_assert(THIS_FILE, 218, m_download_pending);
	match_assert(THIS_FILE, 219, m_pending_settings!=NULL);
	match_assert(THIS_FILE, 220, m_pending_settings_size>0);

	result = XGetOverlappedResult(&m_overlapped, NULL, false);
	switch (result)
	{
	case ERROR_SUCCESS:
		download_completed();
		break;
	case ERROR_IO_INCOMPLETE:
		break;
	default:
	{
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
		NETWORK_EVENT(_network_event_level_error, ("Panorama Profile: async download failed result=0x%08X, extended_error=0x%08X", result, extended_error));
		cancel_download();
		break;
	}
	}
}

/* ---------- public code */

long c_panorama_user_profile::get_region(void) const
{
	long region = 0;

	if (m_valid)
	{
		region = m_region;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("Panorama Profile: region not yet available"));
	}

	return region;
}
