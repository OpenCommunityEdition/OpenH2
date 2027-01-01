/* ---------- headers */

#include "memory/secure_signature.h"
#include "xbox/preferences.h"
#ifndef OPENH2_VERIFY_SEP27
#include "xbox/saved_game_signature.h"
#include <new>
#endif
#include "files/dvd.h"
#include "files/utility_drive.h"

#include <SDL3/SDL.h>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/params.h>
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

#ifndef OPENH2_VERIFY_SEP27
/* The worker may yield between a header and its data. Keep a separate
   provider for each outstanding request and only a token in the game. */
namespace xbox
{
struct s_signature
{
	s_signature *next;
	HANDLE handle;
	bool failed;
#ifdef _WIN32
	BCRYPT_ALG_HANDLE algorithm;
	BCRYPT_HASH_HANDLE hash;
	unsigned long hash_size;
#else
	EVP_MAC_CTX *hash;
	EVP_MD_CTX *digest;
#endif

	~s_signature()
	{
#ifdef _WIN32
		if (hash)
			BCryptDestroyHash(hash);
		if (algorithm)
			BCryptCloseAlgorithmProvider(algorithm, 0);
#else
		if (hash)
			EVP_MAC_CTX_free(hash);
		if (digest)
			EVP_MD_CTX_free(digest);
#endif
	}
};

static s_signature *signatures;
static unsigned long next_signature = 1;

static s_signature **find_signature(HANDLE handle)
{
	s_signature **entry = &signatures;
	while (*entry && (*entry)->handle != handle)
		entry = &(*entry)->next;
	return entry;
}

unsigned long XCalculateSignatureGetSize(unsigned long flags)
{
	return !flags || flags == XCALCSIG_FLAG_NON_ROAMABLE || flags == XCALCSIG_FLAG_DIGEST
		? sizeof(XCALCSIG_SIGNATURE) : 0;
}

HANDLE XCalculateSignatureBegin(unsigned long flags)
{
	c_dvd_lock lock;
	/* Map verification also runs with a temporary utility drive. */
	bool scenario = flags == XCALCSIG_FLAG_DIGEST;
	if (!XCalculateSignatureGetSize(flags) || (scenario ? !dvd_file_count() : !key_loaded) ||
		next_signature == (unsigned long)INVALID_HANDLE_VALUE)
		return INVALID_HANDLE_VALUE;

	auto *entry = new (std::nothrow) s_signature{};
	if (!entry)
		return INVALID_HANDLE_VALUE;
#ifdef _WIN32
	entry->hash_size = scenario ? SECURE_SIGNATURE_SIZE : 32;
	bool ready = !BCryptOpenAlgorithmProvider(&entry->algorithm, scenario ? BCRYPT_SHA1_ALGORITHM : BCRYPT_SHA256_ALGORITHM,
		NULL, scenario ? 0 : BCRYPT_ALG_HANDLE_HMAC_FLAG) &&
		!BCryptCreateHash(entry->algorithm, &entry->hash, NULL, 0, scenario ? NULL : key, scenario ? 0 : sizeof(key), 0);
#else
	bool ready;
	if (scenario)
	{
		entry->digest = EVP_MD_CTX_new();
		ready = entry->digest && EVP_DigestInit_ex(entry->digest, EVP_sha1(), NULL) == 1;
	}
	else
	{
		EVP_MAC *mac = EVP_MAC_fetch(NULL, "HMAC", NULL);
		if (mac)
		{
			entry->hash = EVP_MAC_CTX_new(mac);
			EVP_MAC_free(mac);
		}
		char digest[] = "SHA256";
		OSSL_PARAM parameters[] = { OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, digest, 0), OSSL_PARAM_END };
		ready = entry->hash && EVP_MAC_init(entry->hash, key, sizeof(key), parameters) == 1;
	}
#endif
	if (!ready)
	{
		delete entry;
		return INVALID_HANDLE_VALUE;
	}

	entry->handle = (HANDLE)next_signature++;
	entry->next = signatures;
	signatures = entry;
	return entry->handle;
}

unsigned long XCalculateSignatureUpdate(HANDLE handle, unsigned char const *data, unsigned long size)
{
	c_dvd_lock lock;
	s_signature *entry = *find_signature(handle);
	if (!entry)
		return ERROR_INVALID_HANDLE;
	if (!entry->failed && size)
	{
#ifdef _WIN32
		entry->failed = !data || BCryptHashData(entry->hash, const_cast<unsigned char *>(data), size, 0) != 0;
#else
		entry->failed = !data || (entry->digest ? EVP_DigestUpdate(entry->digest, data, size)
			: EVP_MAC_update(entry->hash, data, size)) != 1;
#endif
	}
	return entry->failed ? ERROR_INVALID_PARAMETER : ERROR_SUCCESS;
}

unsigned long XCalculateSignatureEnd(HANDLE handle, XCALCSIG_SIGNATURE *signature)
{
	c_dvd_lock lock;
	s_signature **link = find_signature(handle);
	s_signature *entry = *link;
	if (!entry)
		return ERROR_INVALID_HANDLE;
	*link = entry->next;

	/* A cancelled callback passes NULL to release its provider. */
	bool success = !entry->failed;
	if (success && signature)
	{
		unsigned char digest[32];
#ifdef _WIN32
		success = !BCryptFinishHash(entry->hash, digest, entry->hash_size, 0);
#else
		if (entry->digest)
		{
			unsigned int size;
			success = EVP_DigestFinal_ex(entry->digest, digest, &size) == 1 && size == sizeof(signature->data);
		}
		else
		{
			size_t size;
			success = EVP_MAC_final(entry->hash, digest, &size, sizeof(digest)) == 1 && size == sizeof(digest);
		}
#endif
		if (success)
			SDL_memcpy(signature->data, digest, sizeof(signature->data));
	}
	delete entry;
	return success ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}
}
#endif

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
#ifndef OPENH2_VERIFY_SEP27
	/* The worker has stopped. Release requests abandoned between callbacks. */
	while (xbox::signatures)
		xbox::XCalculateSignatureEnd(xbox::signatures->handle, NULL);
#endif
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
