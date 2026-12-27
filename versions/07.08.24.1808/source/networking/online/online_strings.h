#ifndef __ONLINE_STRINGS_H__
#define __ONLINE_STRINGS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

/* no string names these functions */
void online_strings_initialize();
void online_strings_dispose();
void online_strings_update();
/* false as long as LIVE has not answered; otherwise acceptable tells whether the string may be shown */
bool online_string_verify(wchar_t const *string, bool *acceptable);
void online_strings_censor_map_name(wchar_t *map_name, long map_name_size);
void online_strings_censor_variant_name(wchar_t *variant_name, long variant_name_size);
/* acceptable_strings: flags of e_network_squad_status_string */
void online_strings_censor_squad_status(
	word acceptable_strings,
	wchar_t *session_description,
	long session_description_size,
	wchar_t *first_map_name,
	long first_map_name_size,
	wchar_t *first_variant_name,
	long first_variant_name_size,
	wchar_t *second_map_name,
	long second_map_name_size,
	wchar_t *second_variant_name,
	long second_variant_name_size);

#endif // __ONLINE_STRINGS_H__
