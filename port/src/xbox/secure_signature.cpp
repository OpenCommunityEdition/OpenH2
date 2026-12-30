/* ---------- headers */

#include "memory/secure_signature.h"
#include "xbox/preferences.h"
#include "files/dvd.h"
#include "files/utility_drive.h"

#include <SDL3/SDL.h>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

/* ---------- globals */

/* The key stays fixed from mount until the file worker has stopped.
   Only the preference caller uses the incremental state below. */
static unsigned char key[32];
static bool key_loaded;
static enum
{
	_signature_unavailable,
	_signature_ready,
	_signature_started,
	_signature_updated
} state;
static s_secure_signature result;

/* ---------- public code */

bool dvd_resource_matches(Uint8 *data, Uint32 size, Uint8 const (&sha256)[32])
{
	Uint8 digest[32];
#ifdef _WIN32
	BCRYPT_ALG_HANDLE algorithm;
	if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0))
		return false;
	bool success = !BCryptHash(algorithm, NULL, 0, data, size, digest, sizeof(digest));
	BCryptCloseAlgorithmProvider(algorithm, 0);
#else
	size_t length;
	bool success = EVP_Q_digest(NULL, "SHA256", NULL, data, size, digest, &length) == 1 && length == sizeof(digest);
#endif
	return success && !SDL_memcmp(digest, sha256, sizeof(digest));
}

bool preferences_key_initialize(void)
{
	/* Check the record even on a warm start. A failed open would
	   otherwise look like session-only preferences to the game. */
	unsigned long size;
	FILE *preferences = utility_preferences_open(&size);
	if (!preferences || fclose(preferences))
		return SDL_SetError("Cannot open z-preferences.dat or record exceeds %d bytes", k_global_preferences_file_size);
	FILE *file = utility_key_open(!size);
	if (!file)
		return SDL_SetError("Cannot open the local preferences key (preferences.key)");

	size_t count = fread(key, 1, sizeof(key), file);
	bool valid = count == sizeof(key) && fgetc(file) == EOF && !ferror(file);
	if (!size && !count && feof(file) && !ferror(file))
	{
#ifdef _WIN32
		valid = BCryptGenRandom(NULL, key, sizeof(key), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#else
		valid = RAND_bytes(key, sizeof(key)) == 1;
#endif
		valid = valid && !fseek(file, 0, SEEK_SET) && fwrite(key, 1, sizeof(key), file) == sizeof(key) &&
			utility_file_flush(file);
	}
	if (fclose(file) || !valid)
	{
		preferences_key_dispose();
		return SDL_SetError("Cannot load the local preferences key");
	}
	key_loaded = true;
	state = _signature_ready;
	return true;
}

void preferences_key_dispose(void)
{
	SDL_memset(key, 0, sizeof(key));
	key_loaded = false;
	state = _signature_unavailable;
}

#ifdef OPENH2_VERIFY_SEP27
bool secure_signature_process_begin(void)
{
#else
bool secure_signature_process_begin(long flags)
{
	/* Only local preferences use this service. Content and online records need their own providers. */
	if (flags != ((1 << _secure_signature_save_game_bit) | (1 << _secure_signature_non_roamable_bit)))
		return false;
#endif
	if (state != _signature_ready)
		return false;
	state = _signature_started;
	return true;
}

bool secure_signature_process_update(unsigned int buffer_size, unsigned char *buffer)
{
	/* Each caller submits the entire data field once. Keep the first
	   20 bytes of HMAC-SHA256 in the original signature field. */
	if (state != _signature_started)
		return false;
	state = _signature_ready;
	if (!buffer || buffer_size != k_global_preferences_file_size - sizeof(result))
		return false;
	/* Returning an invalid signature here would trigger a default write. */
	if (!native_record_signature(buffer_size, buffer, &result))
		throw std::runtime_error("Cannot sign native preferences");
	state = _signature_updated;
	return true;
}

bool native_record_signature(unsigned int buffer_size, unsigned char const *buffer, s_secure_signature *signature)
{
	if (!key_loaded)
		return false;
	bool updated = false;
	unsigned char digest[32];
#ifdef _WIN32
	BCRYPT_ALG_HANDLE algorithm;
	if (!BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG))
	{
		updated = !BCryptHash(algorithm, key, sizeof(key), const_cast<unsigned char *>(buffer),
			buffer_size, digest, sizeof(digest));
		BCryptCloseAlgorithmProvider(algorithm, 0);
	}
#else
	updated = EVP_Q_mac(NULL, "HMAC", NULL, "SHA256", NULL, key, sizeof(key), buffer, buffer_size,
		digest, sizeof(digest), NULL) != NULL;
#endif
	if (updated)
		SDL_memcpy(signature->data, digest, sizeof(signature->data));
	return updated;
}

bool secure_signature_process_end(s_secure_signature *signature)
{
	if (state != _signature_updated || !signature)
		return false;
	*signature = result;
	state = _signature_ready;
	return true;
}
