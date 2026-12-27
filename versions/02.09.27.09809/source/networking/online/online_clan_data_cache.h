#ifndef __ONLINE_CLAN_DATA_CACHE_H__
#define __ONLINE_CLAN_DATA_CACHE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online.h"
#include "networking/online/online_clan_xbox.h"

/* ---------- constants */

enum
{
	k_maximum_cached_clan_data_entries = 150
};

enum e_clan_get_clan_data_type
{
	_clan_get_clan_data_query_if_necessary = 0,
	_clan_get_clan_data_cached_only
};

enum e_clan_cache_entry_status
{
	_clan_cache_entry_empty = 0,
	_clan_cache_entry_query_pending,
	_clan_cache_entry_in_progress,
	_clan_cache_entry_idle
};

/* ---------- types */

struct s_clan_data_cache_entry
{
	s_xuid xuid;
	s_xuid clan_xuid;
	wchar_t clan_name[k_maximum_clan_name_length];
	unsigned long last_update_time;
	e_clan_cache_entry_status status;
};

/* the clans of the players we have met, so that their names can be shown without asking Xbox Live every time */
class c_clan_data_cache
{
public:
#ifndef _XBOX
	c_clan_data_cache()
	{
		csmemset(m_entries, 0, sizeof(m_entries));
		m_task_index = NONE;
	}

#endif // _XBOX
	void initialize();
	void dispose();
	void update();
	void flush_cache();
	bool get_clan_data(e_clan_get_clan_data_type type, s_xuid const *xuid, wchar_t *clan_name, s_xuid *clan_xuid);

	void request_entry_update(s_clan_data_cache_entry *entry);

	s_clan_data_cache_entry m_entries[k_maximum_cached_clan_data_entries];
	long m_task_index;
	s_clan_data_cache_entry *m_cur_entry;
};

/* ---------- prototypes */

void clan_data_cache_flush(void);

/* ---------- globals */

extern c_clan_data_cache g_clan_data_cache;

#endif // __ONLINE_CLAN_DATA_CACHE_H__
