/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper_verification.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\multiplayer_game_hopper_verification.cpp"

enum
{
	_verification_type_hopper = 1,
	_hopper_verification_calculation_failed = 0,
	_hopper_verification_playlist_modified = 1
};

/* ---------- types */

struct s_multiplayer_hopper_playlist_data
{
	bool initialized;
	s_secure_signature signatures[k_maximum_hoppers];
};

typedef char t_hopper_verification_layout[
	sizeof(s_game_variant_playlist) == 0x15CB8 &&
	offsetof(s_multiplayer_game_config, playlists) == 0x6140 &&
	sizeof(s_multiplayer_game_config) == 0x162CC0 &&
	sizeof(s_hopper_verification_failure) == 0x20 &&
	offsetof(s_hopper_verification_failure, signature) == 12 &&
	sizeof(s_multiplayer_hopper_playlist_data) == 0x141 ? 1 : -1];

/* ---------- globals */

static s_multiplayer_hopper_playlist_data g_multiplayer_hopper_playlist_data;
static bool g_force_hopper_verification_failure;
static bool g_ignore_hopper_verification_failures = true;

/* ---------- code */

static bool calculate_playlist_signature(s_game_variant_playlist *playlist_ptr, s_secure_signature *signature_out_ptr)
{
	bool success = false;

	match_assert(THIS_FILE, 147, playlist_ptr);
	match_assert(THIS_FILE, 148, signature_out_ptr);

	if (secure_signature_process_begin(FLAG(_secure_signature_digest_bit)) &&
		secure_signature_process_update(sizeof(*playlist_ptr), (byte *)playlist_ptr) &&
		secure_signature_process_end(signature_out_ptr))
	{
		success = true;
	}
	return success;
}

bool multiplayer_game_hopper_store_signatures(
	s_multiplayer_game_config *game_config_ptr,
	s_hopper_verification_failure *failure_cause_out_ptr)
{
	bool success = true;

	match_assert(THIS_FILE, 48, game_config_ptr);
	match_assert(THIS_FILE, 49, failure_cause_out_ptr);

	csmemset(failure_cause_out_ptr, 0, sizeof(*failure_cause_out_ptr));
	for (long hopper_index = 0; hopper_index < k_maximum_hoppers; hopper_index++)
	{
		success = success && calculate_playlist_signature(&game_config_ptr->playlists[hopper_index],
			&g_multiplayer_hopper_playlist_data.signatures[hopper_index]);
	}
	g_multiplayer_hopper_playlist_data.initialized = true;

	if (!success)
	{
		failure_cause_out_ptr->type = _verification_type_hopper;
		failure_cause_out_ptr->reason = _hopper_verification_calculation_failed;
	}
	return success;
}

bool multiplayer_game_hopper_verify_playlist(
	e_network_game_hopper hopper_index,
	s_game_variant_playlist *playlist_ptr,
	s_hopper_verification_failure *failure_cause_out_ptr)
{
	s_secure_signature signature = { 0 };

	match_assert(THIS_FILE, 83, hopper_index>=0 && hopper_index<k_maximum_hoppers);
	match_assert(THIS_FILE, 84, playlist_ptr);
	match_assert(THIS_FILE, 85, failure_cause_out_ptr);
	match_assert(THIS_FILE, 86, g_multiplayer_hopper_playlist_data.initialized);

	csmemset(failure_cause_out_ptr, 0, sizeof(*failure_cause_out_ptr));
	bool calculated = calculate_playlist_signature(playlist_ptr, &signature);
	bool valid;
	if (calculated)
	{
		valid = csmemcmp(&signature, &g_multiplayer_hopper_playlist_data.signatures[hopper_index], sizeof(signature)) == 0;
	}
	else
	{
		valid = false;
	}
	if (g_force_hopper_verification_failure)
	{
		valid = false;
	}
	if (g_ignore_hopper_verification_failures)
	{
		valid = true;
	}

	if (!valid)
	{
		failure_cause_out_ptr->type = _verification_type_hopper;
		failure_cause_out_ptr->hopper_index = hopper_index;
		if (calculated)
		{
			failure_cause_out_ptr->reason = _hopper_verification_playlist_modified;
			csmemcpy(&failure_cause_out_ptr->signature, &signature, sizeof(signature));
		}
		else
		{
			failure_cause_out_ptr->reason = _hopper_verification_calculation_failed;
		}
	}
	return valid;
}

void hopper_verify_force_failures_enable()
{
	g_force_hopper_verification_failure = true;
}

void hopper_verify_ignore_failures_enable()
{
	g_ignore_hopper_verification_failures = true;
}

void hopper_verify_force_failures_disable()
{
	g_force_hopper_verification_failure = false;
}

void hopper_verify_ignore_failures_disable()
{
	g_ignore_hopper_verification_failures = false;
}
