/* Finds servers with the locator service of Games for Windows - LIVE. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "cseries/debug_memory.h"
#include "networking/locator/network_locator_properties.h"
#include "networking/locator/network_locator_search.h"
#include "networking/logic/network_logic.h"
#include "networking/messages/network_messages.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_user_profile.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\locator\\network_locator_search.cpp"

static unsigned long const k_required_property_ids[] =
{
	_locator_property_id_couch_session_id,
	_locator_property_id_session_description,
	_locator_property_id_game_1_map_id,
	_locator_property_id_game_1_custom_map_name,
	_locator_property_id_game_1_custom_map_hash,
	_locator_property_id_game_1_teams_enabled,
	_locator_property_id_game_1_engine_type,
	_locator_property_id_game_1_variant_name,
	_locator_property_id_game_2_map_id,
	_locator_property_id_game_2_custom_map_name,
	_locator_property_id_game_2_custom_map_hash,
	_locator_property_id_game_2_teams_enabled,
	_locator_property_id_game_2_engine_type,
	_locator_property_id_game_2_variant_name,
	_locator_property_id_executable_type,
	_locator_property_id_executable_version,
	_locator_property_id_compatible_version,
	_locator_property_id_privacy_mode,
	_locator_property_id_life_cycle_state,
	_locator_property_id_session_language,
	_locator_property_id_strings_checked,
	_locator_property_id_session_name,
	_locator_property_id_host_xuid,
	_locator_property_id_region
};

/* ---------- code */

c_network_locator_search::c_network_locator_search()
	: m_result_buffer_size(0), m_result_buffer(NULL)
{
}

void c_network_locator_search::initialize()
{
	m_result_count = 0;
	m_result_offset = 0;
	m_reallocation_attempts = 0;
	m_search_active = false;
	m_enumeration_pending = false;
	m_enumerator = INVALID_HANDLE_VALUE;
	m_allow_private_sessions = false;
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
}

void c_network_locator_search::dispose()
{
	cancel();
	if (m_result_buffer != NULL)
	{
		match_free(THIS_FILE, 56, m_result_buffer);
		m_result_buffer = NULL;
	}
	m_result_buffer_size = 0;
}

bool c_network_locator_search::search_active() const
{
	return m_search_active;
}

void c_network_locator_search::start(
	bool own_servers_only,
	s_network_search_criteria const *criteria,
	unsigned __int64 const *couch_session_ids,
	unsigned long couch_session_id_count,
	unsigned __int64 const *host_xuids,
	unsigned long host_xuid_count,
	bool allow_private_sessions,
	bool own_region_only)
{
	cancel();

	unsigned long buffer_size = 0;
	clear_filters();

	if (criteria != NULL)
	{
		add_criteria(criteria);
	}

	if (couch_session_ids != NULL && couch_session_id_count > 0)
	{
		add_couch_session_ids(couch_session_ids, couch_session_id_count);
	}

	if (host_xuids != NULL && host_xuid_count > 0)
	{
		add_host_xuids(host_xuids, host_xuid_count);
	}

	if (own_servers_only)
	{
		add_own_servers();
	}

	if (own_region_only)
	{
		add_own_region();
	}

	m_allow_private_sessions = allow_private_sessions;

	unsigned long result = XLocatorCreateServerEnumerator(
		0,
		k_maximum_results_per_enumeration,
		NUMBEROF(k_required_property_ids),
		k_required_property_ids,
		m_filter_group_count,
		m_filter_group_count > 0 ? m_filter_groups : NULL,
		0,
		NULL,
		&buffer_size,
		&m_enumerator);
	if (result != ERROR_INSUFFICIENT_BUFFER && result != ERROR_SUCCESS)
	{
		NETWORK_EVENT(_network_event_level_error, ("live search: error %u getting results buffer size", result));
	}
	else if (allocate_result_buffer(buffer_size))
	{
		m_search_active = true;
		begin_enumeration();
	}
	else
	{
		cancel();
	}
}

void c_network_locator_search::begin_enumeration()
{
	match_assert(THIS_FILE, 167, m_search_active);
	match_assert(THIS_FILE, 168, !m_enumeration_pending);
	match_assert(THIS_FILE, 169, m_result_buffer!=NULL);
	match_assert(THIS_FILE, 170, m_result_buffer_size>0);

	m_result_count = 0;
	m_result_offset = 0;

	unsigned long result = XEnumerate(m_enumerator, m_result_buffer, m_result_buffer_size, NULL, &m_overlapped);
	if (result == ERROR_IO_PENDING)
	{
		m_enumeration_pending = true;
	}
	else
	{
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
		NETWORK_EVENT(_network_event_level_error, ("live search: XEnumerate failed immediately: 0x%08X, extended: 0x%08X", result, extended_error));
		cancel();
	}
}

void c_network_locator_search::cancel()
{
	if (m_search_active && m_enumeration_pending && xlive_overlapped_is_pending(&m_overlapped))
	{
		XCancelOverlapped(&m_overlapped);
	}

	initialize();
}

long c_network_locator_search::get_results(
	s_available_session *sessions,
	unsigned long maximum_session_count)
{
	long session_count = 0;

	if (m_search_active)
	{
		if (m_enumeration_pending)
		{
			unsigned long result_count;

			match_assert(THIS_FILE, 230, m_result_count==0);
			match_assert(THIS_FILE, 231, m_result_offset==0);

			unsigned long result = XGetOverlappedResult(&m_overlapped, &result_count, false);
			if (result == ERROR_SUCCESS || result == ERROR_NO_MORE_FILES)
			{
				m_enumeration_pending = false;
				if (result_count == 0 || result == ERROR_NO_MORE_FILES)
				{
					cancel();
				}
				else
				{
					m_result_count = result_count;
				}
			}
			else if (result != ERROR_IO_INCOMPLETE)
			{
				unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
				bool search_failed = true;
				if (extended_error != k_xlive_result_no_more_files)
				{
					if (extended_error == k_xlive_result_insufficient_buffer)
					{
						NETWORK_EVENT(_network_event_level_warning, ("live search: XEnumerate wants more buffer space. XLocatorCreateServerEnumerator must have LIED!"));
						if (m_reallocation_attempts < k_maximum_reallocation_attempts)
						{
							m_reallocation_attempts++;
							if (allocate_result_buffer(m_result_buffer_size * 2))
							{
								m_enumeration_pending = false;
								begin_enumeration();
								NETWORK_EVENT(_network_event_level_message, ("live search: successfully reallocated %u bytes for results", m_result_buffer_size));
								search_failed = false;
							}
							else
							{
								NETWORK_EVENT(_network_event_level_error, ("live search: failed to reallocate %u bytes for results", m_result_buffer_size * 2));
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("live search: maxed out reallocation attempts (%u)", k_maximum_reallocation_attempts));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("live search: XEnumerate failed asyncronously: 0x%08X, extended: 0x%08X", result_count, extended_error));
					}
				}

				if (search_failed)
				{
					m_enumeration_pending = false;
					cancel();
				}
			}
		}
	}

	if (m_search_active && !m_enumeration_pending)
	{
		while ((unsigned long)session_count < maximum_session_count && m_result_offset < m_result_count)
		{
			if (decode_search_result(&m_result_buffer[m_result_offset++], &sessions[session_count]))
			{
				session_count++;
			}
		}

		if (m_result_offset == m_result_count)
		{
			begin_enumeration();
		}
	}

	return session_count;
}

bool c_network_locator_search::decode_search_result(
	s_xlocator_search_result const *in_search_result,
	s_available_session *out_session) const
{
	match_assert(THIS_FILE, 343, in_search_result!=NULL);
	match_assert(THIS_FILE, 344, out_session!=NULL);

	csmemset(out_session, 0, sizeof(*out_session));

	out_session->status_data.session_class = _network_session_class_xbox_live;
	out_session->status_data.protocol = k_network_protocol_version;
	out_session->status_data.platform = k_transport_platform_local;
	out_session->status_data.server_hosted = in_search_result->server_type != _xlocator_server_type_peer_hosted;
	csmemcpy(&out_session->status_data.session_id, in_search_result->session_id, sizeof(out_session->status_data.session_id));
	csmemcpy(&out_session->status_data.session_key, in_search_result->session_key, sizeof(out_session->status_data.session_key));
	csmemcpy(&out_session->status_data.host_address, in_search_result->server_address, sizeof(out_session->status_data.host_address));
	out_session->status_data.open_public_slot_count = (short)in_search_result->maximum_public_slots - (short)in_search_result->filled_public_slots;
	out_session->status_data.open_private_slot_count = (short)in_search_result->maximum_private_slots - (short)in_search_result->filled_private_slots;
	out_session->status_data.current_public_players = (short)in_search_result->filled_public_slots;
	out_session->status_data.current_private_players = (short)in_search_result->filled_private_slots;

	s_xuser_property const *properties = in_search_result->properties;
	for (unsigned long i = 0; i < in_search_result->property_count; i++)
	{
		switch (properties[i].id)
		{
		case _locator_property_id_couch_session_id:
			match_assert(THIS_FILE, 376, properties[i].value.type==XUSER_DATA_TYPE_INT64);
			csmemcpy(&out_session->status_data.couch_session_id, &properties[i].value.integer64, sizeof(out_session->status_data.couch_session_id));
			break;
		case _locator_property_id_session_description:
			match_assert(THIS_FILE, 380, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			wcsncpy_s(out_session->status_data.session_description, properties[i].value.string.data, _TRUNCATE);
			break;
		case _locator_property_id_game_1_map_id:
			match_assert(THIS_FILE, 384, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.games[1 - 1].map_id = (e_map_id)properties[i].value.integer;
			out_session->status_data.games_included = (short)MAX(1, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_1_custom_map_name:
			match_assert(THIS_FILE, 389, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			wcsncpy_s(out_session->status_data.games[1 - 1].custom_map_id.map_name, properties[i].value.string.data, _TRUNCATE);
			out_session->status_data.games_included = (short)MAX(1, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_1_custom_map_hash:
			match_assert(THIS_FILE, 394, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			network_locator_property_decode_custom_map_hash(properties[i].value.string.data, properties[i].value.string.size / sizeof(wchar_t), &out_session->status_data.games[1 - 1].custom_map_id.hash);
			out_session->status_data.games_included = (short)MAX(1, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_1_teams_enabled:
			match_assert(THIS_FILE, 399, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.games[1 - 1].variant.game_engine_flags.set(_game_engine_teams_enabled_bit, properties[i].value.integer != 0);
			out_session->status_data.games_included = (short)MAX(1, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_1_engine_type:
			match_assert(THIS_FILE, 404, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.games[1 - 1].variant.game_engine_index = properties[i].value.integer;
			out_session->status_data.games_included = (short)MAX(1, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_1_variant_name:
			match_assert(THIS_FILE, 409, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			wcsncpy_s(out_session->status_data.games[1 - 1].variant.name, properties[i].value.string.data, _TRUNCATE);
			out_session->status_data.games_included = (short)MAX(1, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_2_map_id:
			match_assert(THIS_FILE, 414, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.games[2 - 1].map_id = (e_map_id)properties[i].value.integer;
			out_session->status_data.games_included = (short)MAX(2, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_2_custom_map_name:
			match_assert(THIS_FILE, 419, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			wcsncpy_s(out_session->status_data.games[2 - 1].custom_map_id.map_name, properties[i].value.string.data, _TRUNCATE);
			out_session->status_data.games_included = (short)MAX(2, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_2_custom_map_hash:
			match_assert(THIS_FILE, 424, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			network_locator_property_decode_custom_map_hash(properties[i].value.string.data, properties[i].value.string.size / sizeof(wchar_t), &out_session->status_data.games[2 - 1].custom_map_id.hash);
			out_session->status_data.games_included = (short)MAX(2, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_2_teams_enabled:
			match_assert(THIS_FILE, 429, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.games[2 - 1].variant.game_engine_flags.set(_game_engine_teams_enabled_bit, properties[i].value.integer != 0);
			out_session->status_data.games_included = (short)MAX(2, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_2_engine_type:
			match_assert(THIS_FILE, 434, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.games[2 - 1].variant.game_engine_index = properties[i].value.integer;
			out_session->status_data.games_included = (short)MAX(2, out_session->status_data.games_included);
			break;
		case _locator_property_id_game_2_variant_name:
			match_assert(THIS_FILE, 439, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			wcsncpy_s(out_session->status_data.games[2 - 1].variant.name, properties[i].value.string.data, _TRUNCATE);
			out_session->status_data.games_included = (short)MAX(2, out_session->status_data.games_included);
			break;
		case _locator_property_id_executable_type:
			match_assert(THIS_FILE, 444, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.executable_type = properties[i].value.integer;
			break;
		case _locator_property_id_executable_version:
			match_assert(THIS_FILE, 448, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.executable_version = properties[i].value.integer;
			break;
		case _locator_property_id_compatible_version:
			match_assert(THIS_FILE, 452, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.compatible_version = properties[i].value.integer;
			break;
		case _locator_property_id_privacy_mode:
			match_assert(THIS_FILE, 456, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.session_privacy_mode = (short)properties[i].value.integer;
			break;
		case _locator_property_id_life_cycle_state:
			match_assert(THIS_FILE, 460, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.life_cycle_state = (short)properties[i].value.integer;
			break;
		case _locator_property_id_session_language:
			match_assert(THIS_FILE, 464, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.session_language = (e_language)properties[i].value.integer;
			break;
		case _locator_property_id_strings_checked:
			match_assert(THIS_FILE, 468, properties[i].value.type==XUSER_DATA_TYPE_INT32);
			out_session->status_data.strings_checked = (word)properties[i].value.integer;
			break;
		case _locator_property_id_session_name:
			match_assert(THIS_FILE, 472, properties[i].value.type==XUSER_DATA_TYPE_UNICODE);
			wcsncpy_s(out_session->status_data.session_name, properties[i].value.string.data, _TRUNCATE);
			break;
		case _locator_property_id_host_xuid:
			match_assert(THIS_FILE, 476, properties[i].value.type==XUSER_DATA_TYPE_INT64);
			csmemcpy(&out_session->status_data.host_xuid, &properties[i].value.integer64, sizeof(out_session->status_data.host_xuid));
			break;
		}
	}

	if (session_compatible(out_session) && session_accessible(out_session))
	{
		out_session->session_valid = true;
		out_session->last_update_timestamp = network_time_get();
		out_session->connect_established = true;
		out_session->status_data_valid = true;
	}

	return out_session->session_valid;
}

bool c_network_locator_search::session_compatible(
	s_available_session const *session) const
{
	return network_executable_type_is_compatible(session->status_data.executable_type);
}

bool c_network_locator_search::session_accessible(
	s_available_session const *session) const
{
	if (session->status_data.session_privacy_mode == _network_game_privacy_open
		|| session->status_data.session_privacy_mode == _network_game_privacy_gold_only
		|| (session->status_data.session_privacy_mode == _network_game_privacy_invitation_only
			&& (session->status_data.server_hosted || m_allow_private_sessions)))
	{
		return true;
	}

	error(_error_silent, "private session received from locator service and discarded.");

	return false;
}

void c_network_locator_search::clear_filters()
{
	m_filter_group_count = 0;
	m_filter_count = 0;
	csmemset(m_filter_groups, 0, sizeof(m_filter_groups));
	csmemset(m_filters, 0, sizeof(m_filters));
}

void c_network_locator_search::add_criteria(
	s_network_search_criteria const *criteria)
{
	if (TEST_BIT(criteria->flags, _network_search_criteria_map_bit))
	{
		unsigned long first_filter = m_filter_count;

		if (criteria->game.map_id != NONE)
		{
			match_assert(THIS_FILE, 568, m_filter_count<k_max_filters);
			m_filters[m_filter_count].property.id = _locator_property_id_game_1_map_id;
			m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
			m_filters[m_filter_count].property.value.integer = criteria->game.map_id;
			m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
			m_filter_count++;

			match_assert(THIS_FILE, 575, m_filter_count<k_max_filters);
			m_filters[m_filter_count].property.id = _locator_property_id_game_2_map_id;
			m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
			m_filters[m_filter_count].property.value.integer = criteria->game.map_id;
			m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
			m_filter_count++;
		}
		else
		{
			network_locator_property_encode_custom_map_hash(&criteria->game.custom_map_id.hash, m_custom_map_hash, NUMBEROF(m_custom_map_hash));
			unsigned long string_size = csstrnlen(m_custom_map_hash, NUMBEROF(m_custom_map_hash)) * sizeof(wchar_t);

			match_assert(THIS_FILE, 596, m_filter_count<k_max_filters);
			m_filters[m_filter_count].property.id = _locator_property_id_game_1_custom_map_hash;
			m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_UNICODE;
			m_filters[m_filter_count].property.value.string.size = string_size;
			m_filters[m_filter_count].property.value.string.data = m_custom_map_hash;
			m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
			m_filter_count++;

			match_assert(THIS_FILE, 604, m_filter_count<k_max_filters);
			m_filters[m_filter_count].property.id = _locator_property_id_game_2_custom_map_hash;
			m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_UNICODE;
			m_filters[m_filter_count].property.value.string.size = string_size;
			m_filters[m_filter_count].property.value.string.data = m_custom_map_hash;
			m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
			m_filter_count++;
		}

		match_assert(THIS_FILE, 616, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = m_filter_count - first_filter;
		m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
		m_filter_group_count++;
	}

	if (TEST_BIT(criteria->flags, _network_search_criteria_game_engine_bit))
	{
		unsigned long first_filter = m_filter_count;

		match_assert(THIS_FILE, 628, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_1_engine_type;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = criteria->game.variant.game_engine_index;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 635, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_2_engine_type;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = criteria->game.variant.game_engine_index;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 645, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = m_filter_count - first_filter;
		m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
		m_filter_group_count++;
	}

	if (TEST_BIT(criteria->flags, _network_search_criteria_variant_name_bit))
	{
		unsigned long first_filter = m_filter_count;
		wcsncpy_s(m_variant_name, criteria->game.variant.name, _TRUNCATE);
		unsigned long string_size = (csstrnlen(m_variant_name, NUMBEROF(m_variant_name)) + 1) * sizeof(wchar_t);

		match_assert(THIS_FILE, 663, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_1_variant_name;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_UNICODE;
		m_filters[m_filter_count].property.value.string.size = string_size;
		m_filters[m_filter_count].property.value.string.data = m_variant_name;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 671, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_2_variant_name;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_UNICODE;
		m_filters[m_filter_count].property.value.string.size = string_size;
		m_filters[m_filter_count].property.value.string.data = m_variant_name;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 682, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = m_filter_count - first_filter;
		m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
		m_filter_group_count++;
	}

	if (TEST_BIT(criteria->flags, _network_search_criteria_no_public_servers_bit))
	{
		unsigned long first_filter = m_filter_count;

		match_assert(THIS_FILE, 700, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_server_type;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = _xlocator_server_type_gold_only;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 707, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_server_type;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = _xlocator_server_type_peer_hosted;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 716, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = m_filter_count - first_filter;
		m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
		m_filter_group_count++;
	}

	if (criteria->map_origin == _network_search_map_origin_custom)
	{
		unsigned long first_filter = m_filter_count;

		match_assert(THIS_FILE, 730, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_1_map_id;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = 0;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_less;
		m_filter_count++;

		match_assert(THIS_FILE, 737, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_2_map_id;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = 0;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_less;
		m_filter_count++;

		match_assert(THIS_FILE, 746, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = m_filter_count - first_filter;
		m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
		m_filter_group_count++;
	}
	else if (criteria->map_origin == _network_search_map_origin_built_in)
	{
		match_assert(THIS_FILE, 756, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_1_map_id;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = 0;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_greater_or_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 763, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_game_2_map_id;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = 0;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_greater_or_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 773, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 2];
		m_filter_group_count++;

		match_assert(THIS_FILE, 778, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
		m_filter_group_count++;
	}

	if (TEST_BIT(criteria->flags, _network_search_criteria_server_hosting_bit))
	{
		if (criteria->server_hosting == _network_search_server_hosting_dedicated)
		{
			match_assert(THIS_FILE, 790, m_filter_count<k_max_filters);
			m_filters[m_filter_count].property.id = _locator_property_id_server_type;
			m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
			m_filters[m_filter_count].property.value.integer = _xlocator_server_type_peer_hosted;
			m_filters[m_filter_count].comparison_operator = _xlocator_operator_not_equal;
			m_filter_count++;

			match_assert(THIS_FILE, 798, m_filter_group_count<k_max_filter_groups);
			m_filter_groups[m_filter_group_count].filter_count = 1;
			m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
			m_filter_group_count++;
		}
		else if (criteria->server_hosting == _network_search_server_hosting_peer)
		{
			match_assert(THIS_FILE, 806, m_filter_count<k_max_filters);
			m_filters[m_filter_count].property.id = _locator_property_id_server_type;
			m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
			m_filters[m_filter_count].property.value.integer = _xlocator_server_type_peer_hosted;
			m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
			m_filter_count++;

			match_assert(THIS_FILE, 814, m_filter_group_count<k_max_filter_groups);
			m_filter_groups[m_filter_group_count].filter_count = 1;
			m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
			m_filter_group_count++;
		}
	}

	if (TEST_BIT(criteria->flags, _network_search_criteria_maximum_slots_bit))
	{
		unsigned long first_filter = m_filter_count;

		match_assert(THIS_FILE, 828, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_maximum_private_slots;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = criteria->maximum_slots;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_less_or_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 835, m_filter_count<k_max_filters);
		unsigned long second_filter = m_filter_count;
		m_filters[m_filter_count].property.id = _locator_property_id_maximum_public_slots;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = criteria->maximum_slots;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_less_or_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 844, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
		m_filter_group_count++;

		match_assert(THIS_FILE, 849, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[second_filter];
		m_filter_group_count++;
	}

	if (TEST_BIT(criteria->flags, _network_search_criteria_session_description_bit))
	{
		wcsncpy_s(m_session_description, criteria->session_description, _TRUNCATE);
		unsigned long string_size = (csstrnlen(m_session_description, NUMBEROF(m_session_description)) + 1) * sizeof(wchar_t);

		match_assert(THIS_FILE, 873, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_session_description;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_UNICODE;
		m_filters[m_filter_count].property.value.string.size = string_size;
		m_filters[m_filter_count].property.value.string.data = m_session_description;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_substring;
		m_filter_count++;

		match_assert(THIS_FILE, 882, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
		m_filter_group_count++;
	}

	if (!TEST_BIT(criteria->flags, _network_search_criteria_full_games_bit))
	{
		unsigned long first_filter = m_filter_count;

		match_assert(THIS_FILE, 899, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_open_public_slots;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = 0;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_greater;
		m_filter_count++;

		match_assert(THIS_FILE, 906, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_open_private_slots;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = 0;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_greater;
		m_filter_count++;

		match_assert(THIS_FILE, 914, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 2;
		m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
		m_filter_group_count++;
	}
}

void c_network_locator_search::add_couch_session_ids(
	unsigned __int64 const *session_ids,
	unsigned long session_id_count)
{
	add_u64s(session_ids, session_id_count, _locator_property_id_couch_session_id);
}

void c_network_locator_search::add_host_xuids(
	unsigned __int64 const *xuids,
	unsigned long xuid_count)
{
	add_u64s(xuids, xuid_count, _locator_property_id_host_xuid);
}

void c_network_locator_search::add_u64s(
	unsigned __int64 const *u64s,
	unsigned long u64_count,
	unsigned long property_id)
{
	unsigned long first_filter = m_filter_count;

	match_assert(THIS_FILE, 956, u64s);
	match_assert(THIS_FILE, 957, u64_count>0);

	for (unsigned long u64_index = 0; u64_index < u64_count; u64_index++)
	{
		match_assert(THIS_FILE, 962, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = property_id;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT64;
		csmemcpy(&m_filters[m_filter_count].property.value.integer64, &u64s[u64_index], sizeof(u64s[u64_index]));
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;
	}

	match_assert(THIS_FILE, 973, m_filter_group_count<k_max_filter_groups);
	m_filter_groups[m_filter_group_count].filter_count = u64_count;
	m_filter_groups[m_filter_group_count].filters = &m_filters[first_filter];
	m_filter_group_count++;
}

void c_network_locator_search::add_own_servers()
{
	char gamertag[k_xlive_gamertag_size];
	unsigned int gamertag_length = 0;

	unsigned long result = XUserGetName(0, gamertag, sizeof(gamertag));
	if (result != ERROR_SUCCESS)
	{
		NETWORK_EVENT(_network_event_level_error, ("live search: failed to get gamertag for my servers query: 0x%08X", result));
	}
	else
	{
		mbstowcs_s(&gamertag_length, m_gamertag, gamertag, _TRUNCATE);

		match_assert(THIS_FILE, 997, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_owner_gamertag;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_UNICODE;
		m_filters[m_filter_count].property.value.string.data = m_gamertag;
		m_filters[m_filter_count].property.value.string.size = (gamertag_length + 1) * sizeof(wchar_t);
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 1006, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
		m_filter_group_count++;

		match_assert(THIS_FILE, 1012, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_server_type;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = _xlocator_server_type_peer_hosted;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_not_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 1020, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
		m_filter_group_count++;
	}
}

void c_network_locator_search::add_own_region()
{
	long region = panorama_user_profile_get()->get_region();
	if (region == 0)
	{
		NETWORK_EVENT(_network_event_level_error, ("live search: failed to get region for my region query."));
	}
	else
	{
		match_assert(THIS_FILE, 1042, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_region;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = region;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 1050, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
		m_filter_group_count++;
	}
}

bool c_network_locator_search::allocate_result_buffer(
	unsigned long size)
{
	if (size > m_result_buffer_size)
	{
		if (m_result_buffer != NULL)
		{
			match_free(THIS_FILE, 1071, m_result_buffer);
			m_result_buffer = NULL;
		}

		m_result_buffer = (s_xlocator_search_result *)match_malloc(THIS_FILE, 1075, size);
		if (m_result_buffer == NULL)
		{
			NETWORK_EVENT(_network_event_level_error, ("live search: could not allocate %u bytes for results buffer", size));
			m_result_buffer_size = 0;
			return false;
		}

		m_result_buffer_size = size;
	}

	return true;
}
