/*
ONLINE_CLAN_DATA_CACHE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_controller.h"
#include "networking/network_configuration.h"
#include "networking/network_time.h"
#include "networking/online/online_clan_data_cache.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\online\\online_clan_data_cache.cpp"

/* ---------- macros */

#ifdef _XBOX
#define ONLINE_XUID_VALID(xuid) ((xuid)->userid != 0)
#else // _XBOX
#define ONLINE_XUID_VALID(xuid) (false)
#endif // _XBOX

/* ---------- globals */

#ifdef _XBOX
c_clan_data_cache g_clan_data_cache =
{
	{ 0 },
	NONE,
	NULL,
};
#else // _XBOX
c_clan_data_cache g_clan_data_cache;
#endif // _XBOX

/* ---------- public code */

void c_clan_data_cache::initialize()
{
	csmemset(m_entries, 0, sizeof(m_entries));
	m_task_index = NONE;
}

void c_clan_data_cache::request_entry_update(s_clan_data_cache_entry *entry)
{
	match_assert(THIS_FILE, 44, ONLINE_XUID_VALID(&entry->xuid));
	match_assert(THIS_FILE, 45, entry->status==_clan_cache_entry_empty || entry->status==_clan_cache_entry_idle);

	entry->status = _clan_cache_entry_query_pending;
}

void c_clan_data_cache::update()
{
	if (m_task_index != NONE)
	{
		e_online_task_status status = online_task_get_status(m_task_index);

		if (status != _online_task_in_progress)
		{
			bool has_clan = false;

			if (status > _online_task_in_progress && status <= _online_task_complete_success)
			{
				long clan_count = k_maximum_clans_per_player;
				s_xuid clan_xuids[k_maximum_clans_per_player];

				match_assert(THIS_FILE, 66, m_cur_entry);
				match_assert(THIS_FILE, 67, m_cur_entry->status==_clan_cache_entry_in_progress);

				online_clan_enumerate_for_user(m_task_index, &clan_count, clan_xuids);

				if (clan_count > 0)
				{
					s_online_clan clan;

					online_clan_get_details(m_task_index, &clan_xuids[0], &clan);
					ustrnzcpy(m_cur_entry->clan_name, clan.data.name, k_maximum_clan_name_length);
					csmemcpy(&m_cur_entry->clan_xuid, &clan_xuids[0], sizeof(m_cur_entry->clan_xuid));
					has_clan = true;
				}
#ifdef TAG_BUILD
				else
				{
					m_cur_entry->clan_name[0] = L'\0';
					m_cur_entry->clan_xuid.userid = 0;
				}
#endif
			}
			else
			{
				match_assert(THIS_FILE, 98, m_cur_entry);
				match_assert(THIS_FILE, 99, m_cur_entry->status==_clan_cache_entry_in_progress);
#ifdef TAG_BUILD
				m_cur_entry->clan_name[0] = L'\0';
				m_cur_entry->clan_xuid.userid = 0;
#endif
			}

#ifndef TAG_BUILD
			if (!has_clan)
			{
				m_cur_entry->clan_name[0] = L'\0';
				m_cur_entry->clan_xuid.userid = 0;
			}
#endif

			m_cur_entry->last_update_time = network_time_get();
			m_cur_entry->status = _clan_cache_entry_idle;
			m_cur_entry = NULL;
			online_task_dispose(m_task_index);
			m_task_index = NONE;
		}
	}

	if (m_task_index == NONE)
	{
		e_controller_index controller_index = user_interface_controller_get_first_signed_in_controller(_signed_in_controller_option_non_guest);

		if (controller_index >= 0 && controller_index < k_number_of_controllers)
		{
			for (long index = 0; index < k_maximum_cached_clan_data_entries; index++)
			{
				if (m_entries[index].status == _clan_cache_entry_query_pending)
				{
					m_task_index = online_user_get_clans(controller_index, &m_entries[index].xuid);

					if (m_task_index != NONE)
					{
						m_cur_entry = &m_entries[index];
						m_cur_entry->status = _clan_cache_entry_in_progress;
					}
					break;
				}
			}
		}
	}
}

void c_clan_data_cache::flush_cache()
{
	for (long index = 0; index < k_maximum_cached_clan_data_entries; index++)
	{
		if (m_entries[index].status != _clan_cache_entry_in_progress)
		{
			m_entries[index].status = _clan_cache_entry_empty;
			m_entries[index].xuid.userid = 0;
			m_entries[index].clan_xuid.userid = 0;
			m_entries[index].clan_name[0] = L'\0';
			m_entries[index].last_update_time = 0;
		}
	}
}

bool c_clan_data_cache::get_clan_data(e_clan_get_clan_data_type type, s_xuid const *xuid, wchar_t *clan_name, s_xuid *clan_xuid)
{
	bool found = false;
	bool success = false;
	s_clan_data_cache_entry *oldest_entry = NULL;

	match_assert(THIS_FILE, 179, ONLINE_XUID_VALID(xuid));
	match_assert(THIS_FILE, 180, clan_name);
	match_assert(THIS_FILE, 181, clan_xuid);

	clan_name[0] = L'\0';

	for (long index = 0; index < k_maximum_cached_clan_data_entries; index++)
	{
		s_clan_data_cache_entry *entry = &m_entries[index];

		if ((oldest_entry == NULL || entry->last_update_time < oldest_entry->last_update_time) &&
			(entry->status == _clan_cache_entry_idle || entry->status == _clan_cache_entry_empty))
		{
			oldest_entry = entry;
		}

		if (online_users_are_identical(xuid, &entry->xuid, false))
		{
			found = true;

			if (entry->status == _clan_cache_entry_idle)
			{
				long refresh_time_msec = g_network_configuration.clan.clan_data_refresh_time_seconds * 1000;

				if (type == _clan_get_clan_data_query_if_necessary && network_time_since(entry->last_update_time) > refresh_time_msec)
				{
					request_entry_update(entry);
				}
				else
				{
					ustrnzcpy(clan_name, entry->clan_name, k_maximum_clan_name_length);
					csmemcpy(clan_xuid, &entry->clan_xuid, sizeof(*clan_xuid));
					success = true;
				}
			}
			break;
		}
	}

	if (type == _clan_get_clan_data_query_if_necessary && !found && oldest_entry != NULL)
	{
		csmemcpy(&oldest_entry->xuid, xuid, sizeof(oldest_entry->xuid));
		request_entry_update(oldest_entry);
	}

	return success;
}

void c_clan_data_cache::dispose()
{
	if (m_task_index != NONE)
	{
		online_task_dispose(m_task_index);
		m_task_index = NONE;
	}
}

void clan_data_cache_flush(void)
{
	g_clan_data_cache.flush_cache();
}
