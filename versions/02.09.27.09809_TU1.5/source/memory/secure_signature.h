#ifndef __SECURE_SIGNATURE_H__
#define __SECURE_SIGNATURE_H__
#pragma once

/* ---------- constants */

enum
{
	SECURE_SIGNATURE_SIZE = 20
};

enum e_secure_signature_flag
{
	_secure_signature_save_game_bit = 0,
	_secure_signature_non_roamable_bit,
	_secure_signature_content_bit,
	_secure_signature_digest_bit,
	_secure_signature_online_bit
};

/* ---------- forward declarations */

struct s_downloaded_content;

/* ---------- types */

struct s_secure_signature
{
	unsigned char data[SECURE_SIGNATURE_SIZE];
};

/* ---------- prototypes */

bool secure_signature_process_begin(long flags);
bool secure_signature_process_update(unsigned int buffer_size, unsigned char *buffer);
bool secure_signature_process_end(s_secure_signature *signature);
bool secure_signature_get_content_signature(s_downloaded_content const *content, char const *file_path, s_secure_signature *signature);

#endif // __SECURE_SIGNATURE_H__
