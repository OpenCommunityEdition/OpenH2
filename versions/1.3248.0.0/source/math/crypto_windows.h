#ifndef __CRYPTO_WINDOWS_H__
#define __CRYPTO_WINDOWS_H__
#pragma once

/* ---------- constants */

enum
{
	k_crypto_hash_size = 32
};

/* ---------- types */

struct crypto_hash
{
	unsigned char data[k_crypto_hash_size];
};

class c_crypto_hasher
{
public:
	c_crypto_hasher(void);
	~c_crypto_hasher(void);

	bool initialize(void);
	void dispose(void);
	bool add_data(void const *data, unsigned long size);
	bool get_hash(crypto_hash *hash);

private:
	unsigned __int64 m_crypto_provider;
	unsigned __int64 m_hash;
};

/* ---------- prototypes */

bool crypto_hash_data(void const *data, unsigned long size, crypto_hash *hash, unsigned long unused);
bool crypto_hash_file(wchar_t const *filename, crypto_hash *hash);
bool crypto_hash_file_handle(void *const *file, crypto_hash *hash);
bool crypto_hashes_equal(crypto_hash const *hash0, crypto_hash const *hash1);

#endif // __CRYPTO_WINDOWS_H__
