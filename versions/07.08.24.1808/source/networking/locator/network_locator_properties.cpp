/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/locator/network_locator_properties.h"
#include "math/crypto_windows.h"

#include <wincrypt.h>

/* ---------- macros */

#define THIS_FILE "..\\networking\\locator\\network_locator_properties.cpp"

/* ---------- public code */

/* nothing calls it; the name is ours */
unsigned __int64 network_locator_property_fold_custom_map_hash(
	crypto_hash const *hash)
{
	unsigned __int64 const *parts = (unsigned __int64 const *)hash;

	return parts[0] ^ parts[1] ^ parts[2] ^ parts[3];
}

bool network_locator_property_encode_custom_map_hash(
	crypto_hash const *hash,
	wchar_t *string,
	unsigned long string_length)
{
	unsigned long encoded_length = string_length;

	return CryptBinaryToStringW((byte const *)hash, sizeof(*hash), CRYPT_STRING_BASE64, string, &encoded_length) != FALSE;
}

bool network_locator_property_decode_custom_map_hash(
	wchar_t const *string,
	unsigned long string_length,
	crypto_hash *hash)
{
	unsigned long hash_length = sizeof(*hash);

	if (CryptStringToBinaryW(string, string_length, CRYPT_STRING_BASE64, (byte *)hash, &hash_length, NULL, NULL))
	{
		match_assert(THIS_FILE, 46, hash_length==sizeof(*hash));
		return true;
	}

	return false;
}
