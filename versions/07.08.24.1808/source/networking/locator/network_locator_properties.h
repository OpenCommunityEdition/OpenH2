#ifndef __NETWORK_LOCATOR_PROPERTIES_H__
#define __NETWORK_LOCATOR_PROPERTIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct crypto_hash;

/* ---------- prototypes */

bool network_locator_property_encode_custom_map_hash(crypto_hash const *hash, wchar_t *string, unsigned long string_length);
/* the name is ours */
bool network_locator_property_decode_custom_map_hash(wchar_t const *string, unsigned long string_length, crypto_hash *hash);

#endif // __NETWORK_LOCATOR_PROPERTIES_H__
