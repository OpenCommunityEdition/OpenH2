#include "mcc/vista.h"

/* Asks the locator service how many games there are. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/locator/network_locator_service.h"
#include "networking/locator/network_locator_stats.h"
#include "networking/network_event.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\locator\\network_locator_stats.cpp"

/* ---------- code */

c_network_locator_stats::c_network_locator_stats()
{
	memset(m_locator_properties, 0, sizeof(m_locator_properties));

	for (long property_index = 0; property_index < k_locator_property_count; property_index++)
	{
		m_locator_properties[property_index].value.type = XUSER_DATA_TYPE_INT32;
		m_locator_properties[property_index].value.integer = NONE;
	}
}

void c_network_locator_stats::initialize()
{
	m_query_pending = false;
	memset(&m_overlapped, 0, sizeof(m_overlapped));
}

void c_network_locator_stats::dispose()
{
	cancel();
}

void c_network_locator_stats::start()
{
	cancel();

	m_locator_properties[_locator_property_total_games].id = _locator_property_id_total_games;
	m_locator_properties[_locator_property_public_server_games].id = _locator_property_id_public_server_games;
	m_locator_properties[_locator_property_gold_only_server_games].id = _locator_property_id_gold_only_server_games;
	m_locator_properties[_locator_property_peer_hosted_games].id = _locator_property_id_peer_hosted_games;

	match_assert(THIS_FILE, 72, locater_service_successful());

	long result = XLocatorGetServiceProperty(0, k_locator_property_count, m_locator_properties, &m_overlapped);
	if (result < 0 && result != HRESULT_FROM_WIN32(ERROR_IO_PENDING))
	{
		NETWORK_EVENT(_network_event_level_error, ("live stats: immediate failure of XLocatorGetServiceProperty: 0x%08X", result));
	}
	else
	{
		m_query_pending = true;
	}
}

bool c_network_locator_stats::query_pending() const
{
	return m_query_pending;
}

void c_network_locator_stats::cancel()
{
	if (m_query_pending && xlive_overlapped_is_pending(&m_overlapped))
	{
		XCancelOverlapped(&m_overlapped);
	}

	m_query_pending = false;
	memset(&m_overlapped, 0, sizeof(m_overlapped));
}

void c_network_locator_stats::get_results(
	s_network_locator_stats *results)
{
	match_assert(THIS_FILE, 115, results!=NULL);

	if (m_query_pending)
	{
		unsigned long overlapped_result;
		unsigned long result = XGetOverlappedResult(&m_overlapped, &overlapped_result, false);

		if (result == ERROR_SUCCESS)
		{
			m_query_pending = false;
			memset(&m_overlapped, 0, sizeof(m_overlapped));
		}
		else if (result != ERROR_IO_INCOMPLETE)
		{
			unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
			NETWORK_EVENT(_network_event_level_error, ("live stats: XLocatorGetServiceProperty failed asyncronously: 0x%08X, 0x%08X, extended: 0x%08X", result, overlapped_result, extended_error));
			m_query_pending = false;
			cancel();
		}
	}

	match_assert(THIS_FILE, 148, m_locator_properties[_locator_property_total_games].value.type==XUSER_DATA_TYPE_INT32);
	results->total_games = m_locator_properties[_locator_property_total_games].value.integer;

	match_assert(THIS_FILE, 151, m_locator_properties[_locator_property_public_server_games].value.type==XUSER_DATA_TYPE_INT32);
	results->public_server_games = m_locator_properties[_locator_property_public_server_games].value.integer;

	match_assert(THIS_FILE, 154, m_locator_properties[_locator_property_gold_only_server_games].value.type==XUSER_DATA_TYPE_INT32);
	results->gold_only_server_games = m_locator_properties[_locator_property_gold_only_server_games].value.integer;

	match_assert(THIS_FILE, 157, m_locator_properties[_locator_property_peer_hosted_games].value.type==XUSER_DATA_TYPE_INT32);
	results->peer_hosted_games = m_locator_properties[_locator_property_peer_hosted_games].value.integer;
}
