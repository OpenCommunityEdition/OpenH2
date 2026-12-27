/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/locator/network_locator_advertisement.h"
#include "networking/locator/network_locator_properties.h"
#include "networking/locator/xlocator_interface.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_time.h"

/* ---------- constants */

static unsigned long const k_locator_advertisement_error_backoff_minimum_msec = 1000;
static unsigned long const k_locator_advertisement_error_backoff_maximum_msec = 30000;

enum
{
	k_locator_advertisement_dispose_sleep_msec = 15,
};

/* HRESULT_FROM_WIN32(ERROR_IO_PENDING) */
#define k_locator_result_io_pending ((long)0x800703e5)
/* no text names it; the game answers it by taking its server off the list */
#define k_locator_result_advertisement_exists 0x80500013

/* ---------- macros */

#define THIS_FILE "..\\networking\\locator\\network_locator_advertisement.cpp"

/* ---------- prototypes */

extern "C"
{
	long __stdcall XLocatorServerAdvertise(
		unsigned long user_index,
		unsigned long server_type,
		s_transport_secure_identifier session_id,
		s_transport_secure_key session_key,
		unsigned long maximum_public_slots,
		unsigned long maximum_private_slots,
		unsigned long filled_public_slots,
		unsigned long filled_private_slots,
		unsigned long property_count,
		s_xuser_property *properties,
		s_xlive_overlapped *overlapped);
	long __stdcall XLocatorServerUnAdvertise(unsigned long user_index, s_xlive_overlapped *overlapped);
}

/* ---------- globals */

static c_network_locator_advertisement g_network_locator_advertisement;

/* ---------- public code */

void network_locator_advertisement_initialize(void)
{
	g_network_locator_advertisement.initialize();
}

void network_locator_advertisement_dispose(void)
{
	g_network_locator_advertisement.dispose();
}

void network_locator_advertisement_process(void)
{
	g_network_locator_advertisement.update();
}

void network_locator_advertisement_update(
	s_network_squad_status_data const *status_data,
	wchar_t const *owner_gamertag)
{
	g_network_locator_advertisement.set_desired(status_data, owner_gamertag);
}

void network_locator_advertisement_stop(void)
{
	g_network_locator_advertisement.stop();
}

bool c_network_locator_advertisement::advertise()
{
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
	csmemset(m_properties, 0, sizeof(m_properties));

	long i = 0;
	s_xuser_property *property;

	property = &m_properties[i++];
	property->id = _locator_property_id_couch_session_id;
	property->value.type = XUSER_DATA_TYPE_INT64;
	memcpy_s(&property->value.integer64, sizeof(property->value.integer64), &m_desired_status_data.couch_session_id, sizeof(m_desired_status_data.couch_session_id));

	property = &m_properties[i++];
	property->id = _locator_property_id_session_description;
	property->value.type = XUSER_DATA_TYPE_UNICODE;
	wcsncpy_s(m_session_description, m_desired_status_data.session_description, _TRUNCATE);
	property->value.string.size = (wcslen(m_session_description) + 1) * sizeof(wchar_t);
	property->value.string.data = m_session_description;

	if (m_desired_status_data.games_included > 0)
	{
		property = &m_properties[i++];
		property->id = _locator_property_id_game_1_map_id;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = m_desired_status_data.games[1 - 1].map_id;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_1_custom_map_name;
		property->value.type = XUSER_DATA_TYPE_UNICODE;
		wcsncpy_s(m_game_1_custom_map_name, m_desired_status_data.games[1 - 1].custom_map_id.map_name, _TRUNCATE);
		property->value.string.size = (wcslen(m_game_1_custom_map_name) + 1) * sizeof(wchar_t);
		property->value.string.data = m_game_1_custom_map_name;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_1_custom_map_hash;
		property->value.type = XUSER_DATA_TYPE_UNICODE;
		match_assert(THIS_FILE, 184, network_locator_property_encode_custom_map_hash(&m_desired_status_data.games[1-1].custom_map_id.hash, m_game_1_custom_map_hash, _countof(m_game_1_custom_map_hash)));
		property->value.string.size = (wcslen(m_game_1_custom_map_hash) + 1) * sizeof(wchar_t);
		property->value.string.data = m_game_1_custom_map_hash;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_1_variant_name;
		property->value.type = XUSER_DATA_TYPE_UNICODE;
		wcsncpy_s(m_game_1_variant_name, m_desired_status_data.games[1 - 1].variant.name, _TRUNCATE);
		property->value.string.size = (wcslen(m_game_1_variant_name) + 1) * sizeof(wchar_t);
		property->value.string.data = m_game_1_variant_name;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_1_teams_enabled;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = m_desired_status_data.games[1 - 1].variant.game_engine_flags.test(_game_engine_teams_enabled_bit) ? 1 : 0;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_1_engine_type;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = m_desired_status_data.games[1 - 1].variant.game_engine_index;
	}
	else
	{
		property = &m_properties[i++];
		property->id = _locator_property_id_game_1_map_id;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = 0;
	}

	if (m_desired_status_data.games_included > 1)
	{
		property = &m_properties[i++];
		property->id = _locator_property_id_game_2_map_id;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = m_desired_status_data.games[2 - 1].map_id;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_2_custom_map_name;
		property->value.type = XUSER_DATA_TYPE_UNICODE;
		wcsncpy_s(m_game_2_custom_map_name, m_desired_status_data.games[2 - 1].custom_map_id.map_name, _TRUNCATE);
		property->value.string.size = (wcslen(m_game_2_custom_map_name) + 1) * sizeof(wchar_t);
		property->value.string.data = m_game_2_custom_map_name;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_2_custom_map_hash;
		property->value.type = XUSER_DATA_TYPE_UNICODE;
		match_assert(THIS_FILE, 185, network_locator_property_encode_custom_map_hash(&m_desired_status_data.games[2-1].custom_map_id.hash, m_game_2_custom_map_hash, _countof(m_game_2_custom_map_hash)));
		property->value.string.size = (wcslen(m_game_2_custom_map_hash) + 1) * sizeof(wchar_t);
		property->value.string.data = m_game_2_custom_map_hash;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_2_variant_name;
		property->value.type = XUSER_DATA_TYPE_UNICODE;
		wcsncpy_s(m_game_2_variant_name, m_desired_status_data.games[2 - 1].variant.name, _TRUNCATE);
		property->value.string.size = (wcslen(m_game_2_variant_name) + 1) * sizeof(wchar_t);
		property->value.string.data = m_game_2_variant_name;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_2_teams_enabled;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = m_desired_status_data.games[2 - 1].variant.game_engine_flags.test(_game_engine_teams_enabled_bit) ? 1 : 0;

		property = &m_properties[i++];
		property->id = _locator_property_id_game_2_engine_type;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = m_desired_status_data.games[2 - 1].variant.game_engine_index;
	}
	else
	{
		property = &m_properties[i++];
		property->id = _locator_property_id_game_2_map_id;
		property->value.type = XUSER_DATA_TYPE_INT32;
		property->value.integer = 0;
	}

	property = &m_properties[i++];
	property->id = _locator_property_id_executable_type;
	property->value.type = XUSER_DATA_TYPE_INT32;
	property->value.integer = m_desired_status_data.executable_type;

	property = &m_properties[i++];
	property->id = _locator_property_id_executable_version;
	property->value.type = XUSER_DATA_TYPE_INT32;
	property->value.integer = m_desired_status_data.executable_version;

	property = &m_properties[i++];
	property->id = _locator_property_id_compatible_version;
	property->value.type = XUSER_DATA_TYPE_INT32;
	property->value.integer = m_desired_status_data.compatible_version;

	property = &m_properties[i++];
	property->id = _locator_property_id_privacy_mode;
	property->value.type = XUSER_DATA_TYPE_INT32;
	property->value.integer = m_desired_status_data.session_privacy_mode;

	property = &m_properties[i++];
	property->id = _locator_property_id_life_cycle_state;
	property->value.type = XUSER_DATA_TYPE_INT32;
	property->value.integer = m_desired_status_data.life_cycle_state;

	property = &m_properties[i++];
	property->id = _locator_property_id_session_language;
	property->value.type = XUSER_DATA_TYPE_INT32;
	property->value.integer = m_desired_status_data.session_language;

	property = &m_properties[i++];
	property->id = _locator_property_id_strings_checked;
	property->value.type = XUSER_DATA_TYPE_INT32;
	property->value.integer = m_desired_status_data.strings_checked;

	property = &m_properties[i++];
	property->id = _locator_property_id_owner_gamertag;
	property->value.type = XUSER_DATA_TYPE_UNICODE;
	wcsncpy_s(m_owner_gamertag_string, m_desired_owner_gamertag, _TRUNCATE);
	property->value.string.size = (wcslen(m_owner_gamertag_string) + 1) * sizeof(wchar_t);
	property->value.string.data = m_owner_gamertag_string;

	match_assert(THIS_FILE, 231, i<=_countof(m_properties));

	unsigned long server_type;

	if (m_desired_status_data.server_hosted)
	{
		server_type = m_desired_status_data.session_privacy_mode == _network_game_privacy_gold_only ? _xlocator_server_type_gold_only : _xlocator_server_type_public;
	}
	else
	{
		server_type = _xlocator_server_type_peer_hosted;
	}

	long result = XLocatorServerAdvertise(
		0,
		server_type,
		m_desired_status_data.session_id,
		m_desired_status_data.session_key,
		m_desired_status_data.open_public_slot_count + m_desired_status_data.current_public_players,
		m_desired_status_data.open_private_slot_count + m_desired_status_data.current_private_players,
		m_desired_status_data.current_public_players,
		m_desired_status_data.current_private_players,
		i,
		m_properties,
		&m_overlapped);

	if (result < 0 && result != k_locator_result_io_pending)
	{
		NETWORK_EVENT(_network_event_level_error, ("locator:advertise: XLocatorServerAdvertise failed, hr=0x%08x", result));
		return false;
	}

	return true;
}

bool c_network_locator_advertisement::unadvertise()
{
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));

	long result = XLocatorServerUnAdvertise(0, &m_overlapped);

	if (result < 0 && result != k_locator_result_io_pending)
	{
		NETWORK_EVENT(_network_event_level_error, ("locator:advertise: XLocatorServerUnAdvertise failed, hr=0x%08x", result));
		return false;
	}

	return true;
}

void c_network_locator_advertisement::initialize()
{
	m_state = _state_idle;
	csmemset(m_desired_owner_gamertag, 0, sizeof(m_desired_owner_gamertag));
	csmemset(&m_desired_status_data, 0, sizeof(m_desired_status_data));
	csmemset(m_owner_gamertag, 0, sizeof(m_owner_gamertag));
	csmemset(&m_status_data, 0, sizeof(m_status_data));
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
	m_desired_advertise = false;
	clear_error_backoff();
}

void c_network_locator_advertisement::dispose()
{
	stop();
	update();

	while (m_state != _state_idle)
	{
		Sleep(k_locator_advertisement_dispose_sleep_msec);
		update();
	}
}

void c_network_locator_advertisement::set_desired(
	s_network_squad_status_data const *status_data,
	wchar_t const *owner_gamertag)
{
	m_desired_advertise = false;

	if (status_data->server_hosted)
	{
		if (status_data->session_privacy_mode != _network_game_privacy_closed)
		{
			m_desired_advertise = true;
		}
	}
	else
	{
		if (status_data->session_privacy_mode == _network_game_privacy_open || status_data->session_privacy_mode == _network_game_privacy_invitation_only)
		{
			m_desired_advertise = true;
		}
	}

	m_desired_status_data = *status_data;
	wcsncpy_s(m_desired_owner_gamertag, owner_gamertag != NULL ? owner_gamertag : L"", _TRUNCATE);
}

void c_network_locator_advertisement::stop()
{
	m_desired_advertise = false;
}

void c_network_locator_advertisement::recover_after_error(
	long recovery_state)
{
	if (m_error_backoff_msec == 0)
	{
		m_error_backoff_msec = k_locator_advertisement_error_backoff_minimum_msec;
	}
	else
	{
		m_error_backoff_msec = MIN(m_error_backoff_msec * 2, k_locator_advertisement_error_backoff_maximum_msec);
	}

	NETWORK_EVENT(_network_event_level_error, ("locator:advertise: error backoff set to %dms", m_error_backoff_msec));

	m_state_timestamp = network_time_get();
	m_state = _state_waiting_to_recover;
	m_recovery_state = recovery_state;
}

void c_network_locator_advertisement::clear_error_backoff()
{
	m_error_backoff_msec = 0;
}

void c_network_locator_advertisement::update()
{
	long previous_state;

	do
	{
		previous_state = m_state;

		switch (m_state)
		{
		case _state_idle:
			if (m_desired_advertise)
			{
				m_status_data = m_desired_status_data;
				wcsncpy_s(m_owner_gamertag, m_desired_owner_gamertag, _TRUNCATE);

				NETWORK_EVENT(_network_event_level_message, ("locator:advertise: starting advertisement"));

				if (advertise())
				{
					m_state = _state_advertising;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("locator:advertise: advertise failed, waiting to retry"));
					recover_after_error(_state_idle);
				}
			}
			break;

		case _state_advertising:
		{
			unsigned long overlapped_result;
			unsigned long result = XGetOverlappedResult(&m_overlapped, &overlapped_result, false);

			if (result == 0 && overlapped_result == 0)
			{
				NETWORK_EVENT(_network_event_level_message, ("locator:advertise: advertise completed successfully"));
				m_state_timestamp = network_time_get();
				m_state = _state_advertised;
				clear_error_backoff();
			}
			else if (result != k_xlive_error_io_incomplete)
			{
				unsigned long extended_result = XGetOverlappedExtendedError(&m_overlapped);

				NETWORK_EVENT(_network_event_level_error, ("locator:advertise: advertise failed async, result=%d, overlapped_result=%d, extended result=%d", result, overlapped_result, extended_result));

				if (extended_result == k_locator_result_advertisement_exists)
				{
					NETWORK_EVENT(_network_event_level_message, ("locator:advertise: let's try calling unadvertise and see if that fixes anything"));

					if (unadvertise())
					{
						m_state = _state_unadvertising;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("locator:advertise: unadvertise failed, we are cursed"));
						recover_after_error(_state_idle);
					}
				}
				else
				{
					recover_after_error(_state_idle);
				}
			}
			break;
		}

		case _state_updating:
		{
			unsigned long overlapped_result;
			unsigned long result = XGetOverlappedResult(&m_overlapped, &overlapped_result, false);

			if (result == 0 && overlapped_result == 0)
			{
				NETWORK_EVENT(_network_event_level_message, ("locator:advertise: advertisement update completed successfully"));
				m_state_timestamp = network_time_get();
				m_state = _state_advertised;
				clear_error_backoff();
			}
			else if (result != k_xlive_error_io_incomplete)
			{
				unsigned long extended_result = XGetOverlappedExtendedError(&m_overlapped);

				NETWORK_EVENT(_network_event_level_error, ("locator:advertise: update advertise failed async, result=%d, overlapped_result=%d, extended result=%d", result, overlapped_result, extended_result));

				if (extended_result == k_locator_result_advertisement_exists)
				{
					NETWORK_EVENT(_network_event_level_message, ("locator:advertise: let's try calling unadvertise and see if that fixes anything"));

					if (unadvertise())
					{
						m_state = _state_unadvertising;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("locator:advertise: unadvertise failed, we are cursed"));
						recover_after_error(_state_idle);
					}
				}
				else
				{
					recover_after_error(_state_update_again);
				}
			}
			break;
		}

		case _state_update_again:
			if (!m_desired_advertise)
			{
				if (unadvertise())
				{
					m_state = _state_unadvertising;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("locator:advertise: unadvertise failed, we are cursed"));
					recover_after_error(_state_idle);
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("locator:advertise: updating advertisement, again"));
				m_status_data = m_desired_status_data;

				if (advertise())
				{
					m_state = _state_updating;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("locator:advertise: updating advertisement failed, again"));
					recover_after_error(_state_update_again);
				}
			}
			break;

		case _state_advertised:
			if (m_desired_advertise)
			{
				if (csmemcmp(&m_desired_status_data.session_id, &m_status_data.session_id, sizeof(m_status_data.session_id)) != 0 ||
					csmemcmp(&m_desired_status_data.session_key, &m_status_data.session_key, sizeof(m_status_data.session_key)) != 0 ||
					csmemcmp(&m_desired_status_data.couch_session_id, &m_status_data.couch_session_id, sizeof(m_status_data.couch_session_id)) != 0 ||
					m_desired_status_data.strings_checked != m_status_data.strings_checked ||
					m_desired_status_data.session_privacy_mode != m_status_data.session_privacy_mode ||
					m_desired_status_data.life_cycle_state != m_status_data.life_cycle_state ||
					m_desired_status_data.open_public_slot_count != m_status_data.open_public_slot_count ||
					m_desired_status_data.current_public_players != m_status_data.current_public_players ||
					m_desired_status_data.open_private_slot_count != m_status_data.open_private_slot_count ||
					m_desired_status_data.current_private_players != m_status_data.current_private_players ||
					m_desired_status_data.games_included != m_status_data.games_included ||
					csmemcmp(m_desired_status_data.games, m_status_data.games, sizeof(m_status_data.games)) != 0 ||
					wcscmp(m_desired_status_data.session_description, m_status_data.session_description) != 0 ||
					m_desired_status_data.game_timer_type != m_status_data.game_timer_type ||
					wcscmp(m_desired_owner_gamertag, m_owner_gamertag) != 0)
				{
					/* the original does not copy the gamertag here, so another one keeps updating */
					m_status_data = m_desired_status_data;
					NETWORK_EVENT(_network_event_level_message, ("locator:advertise: updating advertisement"));

					if (advertise())
					{
						m_state = _state_updating;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, ("locator:advertise: updating advertisement failed"));
						recover_after_error(_state_update_again);
					}
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("locator:advertise: stopping advertisement"));

				if (unadvertise())
				{
					m_state = _state_unadvertising;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("locator:advertise: unadvertise failed, we are cursed"));
					recover_after_error(_state_idle);
				}
			}
			break;

		case _state_unadvertising:
		{
			unsigned long overlapped_result;
			unsigned long result = XGetOverlappedResult(&m_overlapped, &overlapped_result, false);

			if (result == 0 && overlapped_result == 0)
			{
				NETWORK_EVENT(_network_event_level_message, ("locator:advertise: unadvertise completed successfully"));
				m_state_timestamp = network_time_get();
				m_state = _state_idle;
				clear_error_backoff();
			}
			else if (result != k_xlive_error_io_incomplete)
			{
				NETWORK_EVENT(_network_event_level_error, ("locator:advertise: unadvertise failed async, result=%d, overlapped_result=%d, extended result=%d", result, overlapped_result, XGetOverlappedExtendedError(&m_overlapped)));
				recover_after_error(_state_idle);
			}
			break;
		}

		case _state_waiting_to_recover:
			match_assert(THIS_FILE, 581, m_recovery_state!=_state_invalid);

			if (m_error_backoff_msec == 0 || (unsigned long)network_time_since(m_state_timestamp) > m_error_backoff_msec)
			{
				m_state = m_recovery_state;
				m_recovery_state = _state_invalid;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 592);
		}
	} while (m_state != previous_state);
}
