#ifndef __NETWORK_LOCATOR_ADVERTISEMENT_H__
#define __NETWORK_LOCATOR_ADVERTISEMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/locator/xlocator_interface.h"
#include "networking/network_game_definitions.h"

/* ---------- constants */

enum
{
	k_network_locator_gamertag_size = 16,
	k_network_locator_property_string_size = 64,
	k_network_locator_advertisement_property_count = 22
};

/* ---------- types */

/* Lists the session of this machine with the locator service. The assertions and events name m_desired_status_data, m_game_1_custom_map_hash, m_game_2_custom_map_hash, m_properties, m_recovery_state and _state_invalid; the other names are ours. */
class c_network_locator_advertisement
{
public:
	void initialize();
	void dispose();
	void update();
	void set_desired(s_network_squad_status_data const *status_data, wchar_t const *owner_gamertag);
	void stop();

private:
	enum e_state
	{
		_state_invalid = NONE,
		_state_idle = 0,
		_state_advertising,
		_state_advertised,
		_state_updating,
		_state_update_again,
		_state_unadvertising,
		_state_waiting_to_recover
	};

	bool unadvertise();
	void recover_after_error(long recovery_state);
	void clear_error_backoff();
	bool advertise();

	long m_state;
	bool m_desired_advertise;
	wchar_t m_desired_owner_gamertag[k_network_locator_gamertag_size];
	s_network_squad_status_data m_desired_status_data;
	wchar_t m_owner_gamertag[k_network_locator_gamertag_size];
	s_network_squad_status_data m_status_data;
	s_xlive_overlapped m_overlapped;
	unsigned long m_state_timestamp;
	unsigned long m_error_backoff_msec;
	long m_recovery_state;

	/* what the service reads while an operation is under way */
	s_xuser_property m_properties[k_network_locator_advertisement_property_count];
	wchar_t m_session_description[k_network_locator_property_string_size];
	wchar_t m_game_1_custom_map_name[k_network_locator_property_string_size];
	wchar_t m_game_1_custom_map_hash[k_network_locator_property_string_size];
	wchar_t m_game_1_variant_name[k_network_locator_property_string_size];
	wchar_t m_game_2_custom_map_name[k_network_locator_property_string_size];
	wchar_t m_game_2_custom_map_hash[k_network_locator_property_string_size];
	wchar_t m_game_2_variant_name[k_network_locator_property_string_size];
	/* two more texts that nothing uses */
	wchar_t m_unused_strings[2][k_network_locator_property_string_size];
	wchar_t m_owner_gamertag_string[k_network_locator_property_string_size];
};

/* ---------- prototypes */

void network_locator_advertisement_initialize(void);
void network_locator_advertisement_dispose(void);
void network_locator_advertisement_process(void);
void network_locator_advertisement_update(s_network_squad_status_data const *status_data, wchar_t const *owner_gamertag);
void network_locator_advertisement_stop(void);

#endif // __NETWORK_LOCATOR_ADVERTISEMENT_H__
