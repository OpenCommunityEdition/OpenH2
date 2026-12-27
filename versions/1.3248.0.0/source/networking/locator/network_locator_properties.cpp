#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/locator/network_locator_properties.h"
#include "math/crypto_windows.h"

/* ---------- public code */

/* nothing calls it; the name is ours */
unsigned __int64 network_locator_property_fold_custom_map_hash(
	crypto_hash const *hash)
{
	unsigned __int64 const *parts = (unsigned __int64 const *)hash;

	return parts[0] ^ parts[1] ^ parts[2] ^ parts[3];
}

/* This build disables both locator map hash conversions. */
bool network_locator_property_encode_custom_map_hash(
	crypto_hash const *hash,
	wchar_t *string,
	unsigned long string_length)
{
	return false;
}
bool network_locator_property_decode_custom_map_hash(
	wchar_t const *string,
	unsigned long string_length,
	crypto_hash *hash)
{
	return false;
}
