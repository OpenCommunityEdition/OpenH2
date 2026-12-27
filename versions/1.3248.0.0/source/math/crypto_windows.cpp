/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/crypto_windows.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\crypto_windows.cpp"

#define NULL 0
#define FALSE 0
#define TRUE 1

#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define FILE_FLAG_OVERLAPPED 0x40000000UL
#define INVALID_HANDLE_VALUE ((void *)(__int64)-1)

#define ERROR_HANDLE_EOF 38UL
#define ERROR_IO_PENDING 997UL

#define PROV_RSA_AES 24UL
#define CRYPT_VERIFYCONTEXT 0xF0000000UL
#define CRYPT_SILENT 0x00000040UL
#define ALG_CLASS_HASH (4UL << 13)
#define ALG_TYPE_ANY 0UL
#define ALG_SID_SHA_256 12UL
#define CALG_SHA_256 (ALG_CLASS_HASH | ALG_TYPE_ANY | ALG_SID_SHA_256)
#define HP_HASHVAL 0x0002UL

#define CRYPTO_PROVIDER_NAME L"Microsoft Enhanced RSA and AES Cryptographic Provider"

/* ---------- types */

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned long DWORD;
typedef void *HANDLE;
typedef unsigned __int64 ULONG_PTR;
typedef ULONG_PTR HCRYPTPROV;
typedef ULONG_PTR HCRYPTHASH;
typedef unsigned int ALG_ID;

struct SECURITY_ATTRIBUTES;

struct OVERLAPPED
{
	ULONG_PTR Internal;
	ULONG_PTR InternalHigh;
	union
	{
		struct
		{
			DWORD Offset;
			DWORD OffsetHigh;
		};
		void *Pointer;
	};
	HANDLE hEvent;
};

/* ---------- macros */

#define match_malloc(file, line, size) debug_malloc(size, 0, file, line, NULL, NULL, NULL)
#define match_free(file, line, pointer) debug_free(pointer, file, line)

/* ---------- prototypes */

void *debug_malloc(unsigned __int64 size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *source_file, long source_line);

extern "C"
{
	__declspec(dllimport) BOOL __stdcall CryptAcquireContextW(HCRYPTPROV *phProv, wchar_t const *szContainer, wchar_t const *szProvider, DWORD dwProvType, DWORD dwFlags);
	__declspec(dllimport) BOOL __stdcall CryptReleaseContext(HCRYPTPROV hProv, DWORD dwFlags);
	__declspec(dllimport) BOOL __stdcall CryptCreateHash(HCRYPTPROV hProv, ALG_ID Algid, ULONG_PTR hKey, DWORD dwFlags, HCRYPTHASH *phHash);
	__declspec(dllimport) BOOL __stdcall CryptDestroyHash(HCRYPTHASH hHash);
	__declspec(dllimport) BOOL __stdcall CryptHashData(HCRYPTHASH hHash, BYTE const *pbData, DWORD dwDataLen, DWORD dwFlags);
	__declspec(dllimport) BOOL __stdcall CryptGetHashParam(HCRYPTHASH hHash, DWORD dwParam, BYTE *pbData, DWORD *pdwDataLen, DWORD dwFlags);
	__declspec(dllimport) HANDLE __stdcall CreateFileW(wchar_t const *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, SECURITY_ATTRIBUTES *lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
	__declspec(dllimport) BOOL __stdcall CloseHandle(HANDLE hObject);
	__declspec(dllimport) HANDLE __stdcall CreateEventW(SECURITY_ATTRIBUTES *lpEventAttributes, BOOL bManualReset, BOOL bInitialState, wchar_t const *lpName);
	__declspec(dllimport) BOOL __stdcall ReadFile(HANDLE hFile, void *lpBuffer, DWORD nNumberOfBytesToRead, DWORD *lpNumberOfBytesRead, OVERLAPPED *lpOverlapped);
	__declspec(dllimport) BOOL __stdcall GetOverlappedResult(HANDLE hFile, OVERLAPPED *lpOverlapped, DWORD *lpNumberOfBytesTransferred, BOOL bWait);
	__declspec(dllimport) DWORD __stdcall GetLastError(void);
}

/* ---------- public code */

bool crypto_hash_data(void const *data, unsigned long size, crypto_hash *hash, unsigned long unused)
{
	HCRYPTPROV crypto_provider = 0;
	HCRYPTHASH hash_master = 0;
	unsigned long result;
	unsigned long hash_length = sizeof(*hash);
	bool success = false;

	result = CryptAcquireContextW(&crypto_provider, NULL, CRYPTO_PROVIDER_NAME, PROV_RSA_AES, CRYPT_VERIFYCONTEXT | CRYPT_SILENT);
	if (!result)
	{
		result = GetLastError();
		error(_error_silent, "CryptAcquireContext failed: 0x%x", result);
		success = false;
	}
	else
	{
		result = CryptCreateHash(crypto_provider, CALG_SHA_256, 0, 0, &hash_master);
		if (!result)
		{
			result = GetLastError();
			error(_error_silent, "CryptCreateHash failed: 0x%x", result);
			success = false;
		}
		else
		{
			result = CryptHashData(hash_master, (BYTE const *)data, size, 0);
			if (!result)
			{
				result = GetLastError();
				error(_error_silent, "CryptHashData failed: 0x%x", result);
			}
			else
			{
				result = CryptGetHashParam(hash_master, HP_HASHVAL, (BYTE *)hash, &hash_length, 0);
				if (!result)
				{
					result = GetLastError();
					error(_error_silent, "CryptGetHashParam failed: 0x%x", result);
				}
				else
				{
					success = true;
					match_assert(THIS_FILE, 78, hash_length==sizeof(*hash));
					error(_error_silent, "Successfully hashed %d bytes", size);
				}
			}
		}
	}

	if (hash_master)
	{
		CryptDestroyHash(hash_master);
		hash_master = 0;
	}

	if (crypto_provider)
	{
		CryptReleaseContext(crypto_provider, 0);
		crypto_provider = 0;
	}

	return success;
}

bool crypto_hash_file(wchar_t const *filename, crypto_hash *hash)
{
	HANDLE file_handle;
	bool success = false;

	match_assert(THIS_FILE, 190, filename && hash);

	file_handle = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
	if (file_handle == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	success = crypto_hash_file_handle(&file_handle, hash);
	CloseHandle(file_handle);

	return success;
}

bool crypto_hash_file_handle(void *const *file, crypto_hash *hash)
{
	HANDLE file_handle = *file;
	HCRYPTPROV crypto_provider = 0;
	HCRYPTHASH hash_master = 0;
	unsigned long result;
	unsigned long hash_length = sizeof(*hash);
	bool success = true;

	if (file_handle == INVALID_HANDLE_VALUE)
	{
		error(_error_silent, "Crypto: Cannot hash invalid file handle");
		return false;
	}

	result = CryptAcquireContextW(&crypto_provider, NULL, CRYPTO_PROVIDER_NAME, PROV_RSA_AES, CRYPT_VERIFYCONTEXT | CRYPT_SILENT);
	if (!result)
	{
		result = GetLastError();
		error(_error_silent, "CryptAcquireContext failed: 0x%x", result);
		success = false;
	}
	else
	{
		result = CryptCreateHash(crypto_provider, CALG_SHA_256, 0, 0, &hash_master);
		if (!result)
		{
			result = GetLastError();
			error(_error_silent, "CryptCreateHash failed: 0x%x", result);
			success = false;
		}
		else
		{
			unsigned long const k_chunk_size = 2 * 1024 * 1024;
			unsigned long const k_chunk_count = 4;
			void *data_chunk[k_chunk_count] = { NULL };
			bool pending_chunk[k_chunk_count] = { false };
			OVERLAPPED pending_details[k_chunk_count] = { 0 };
			unsigned long file_offset = 0;

			for (unsigned long chunk_index = 0; success && chunk_index < k_chunk_count; chunk_index++)
			{
				data_chunk[chunk_index] = match_malloc(THIS_FILE, 260, k_chunk_size);
				if (!data_chunk[chunk_index])
				{
					error(_error_silent, "crypto: out of memory allocating hashing buffers.");
					success = false;
				}
			}

			for (unsigned long event_index = 0; success && event_index < k_chunk_count; event_index++)
			{
				pending_details[event_index].hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
				if (!pending_details[event_index].hEvent)
				{
					result = GetLastError();
					error(_error_silent, "crypto: CreateEvent failed for chunk %d: 0x%x", event_index, result);
					success = false;
				}
			}

			if (success)
			{
				unsigned long current_chunk = 0;
				unsigned long last_chunk = NONE;
				BOOL read_result = FALSE;

				for (current_chunk = 0; success && current_chunk < k_chunk_count; current_chunk = (current_chunk + 1) % k_chunk_count)
				{
					if (pending_chunk[current_chunk])
					{
						unsigned long bytes_read = 0;

						read_result = GetOverlappedResult(file_handle, &pending_details[current_chunk], &bytes_read, TRUE);
						pending_chunk[current_chunk] = false;

						if (!read_result)
						{
							result = GetLastError();
							switch (result)
							{
							case ERROR_HANDLE_EOF:
								last_chunk = current_chunk;
								break;
							default:
								error(_error_silent, "crypto: ReadFile failed at chunk %d: 0x%x", current_chunk, result);
								success = false;
								break;
							}
						}

						if (bytes_read > 0)
						{
							result = CryptHashData(hash_master, (BYTE const *)data_chunk[current_chunk], bytes_read, 0);
							if (!result)
							{
								result = GetLastError();
								error(_error_silent, "CryptHashData failed: 0x%x", result);
								success = false;
								break;
							}
						}
					}

					if (last_chunk == current_chunk)
					{
						break;
					}

					if (last_chunk == NONE)
					{
						match_assert(THIS_FILE, 350, !pending_chunk[current_chunk]);

						pending_details[current_chunk].Offset = file_offset;
						read_result = ReadFile(file_handle, data_chunk[current_chunk], k_chunk_size, NULL, &pending_details[current_chunk]);
						if (!read_result)
						{
							result = GetLastError();
							switch (result)
							{
							case ERROR_HANDLE_EOF:
								last_chunk = current_chunk;
								break;
							case ERROR_IO_PENDING:
								pending_chunk[current_chunk] = true;
								break;
							default:
								error(_error_silent, "crypto: ReadFile failed at chunk %d: 0x%x", current_chunk, result);
								success = false;
								break;
							}
						}
						else
						{
							pending_chunk[current_chunk] = true;
						}

						if (file_offset + k_chunk_size <= file_offset)
						{
							success = false;
							break;
						}

						file_offset += k_chunk_size;
					}
				}

				if (success)
				{
					result = CryptGetHashParam(hash_master, HP_HASHVAL, (BYTE *)hash, &hash_length, 0);
					if (!result)
					{
						result = GetLastError();
						error(_error_silent, "CryptGetHashParam failed: 0x%x", result);
						success = false;
					}
					else
					{
						match_assert(THIS_FILE, 412, hash_length==sizeof(*hash));
					}
				}
			}

			for (long pending_index = 0; pending_index < k_chunk_count; pending_index++)
			{
				if (pending_chunk[pending_index])
				{
					unsigned long bytes_transferred = 0;

					GetOverlappedResult(file_handle, &pending_details[pending_index], &bytes_transferred, TRUE);
				}

				if (pending_details[pending_index].hEvent)
				{
					CloseHandle(pending_details[pending_index].hEvent);
				}
			}

			for (unsigned long free_index = 0; free_index < k_chunk_count; free_index++)
			{
				if (data_chunk[free_index])
				{
					match_free(THIS_FILE, 439, data_chunk[free_index]);
					data_chunk[free_index] = NULL;
				}
			}
		}
	}

	if (hash_master)
	{
		CryptDestroyHash(hash_master);
		hash_master = 0;
	}

	if (crypto_provider)
	{
		CryptReleaseContext(crypto_provider, 0);
		crypto_provider = 0;
	}

	return success;
}

bool crypto_hashes_equal(crypto_hash const *hash0, crypto_hash const *hash1)
{
	return true;
}

c_crypto_hasher::c_crypto_hasher(void)
{
	m_crypto_provider = 0;
	m_hash = 0;
}

c_crypto_hasher::~c_crypto_hasher(void)
{
	dispose();
}

bool c_crypto_hasher::initialize(void)
{
	bool success = false;
	unsigned long result;

	dispose();

	result = CryptAcquireContextW(&m_crypto_provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT | CRYPT_SILENT);
	if (!result)
	{
		result = GetLastError();
		error(_error_silent, "CryptAcquireContext failed: 0x%x", result);
	}
	else
	{
		result = CryptCreateHash(m_crypto_provider, CALG_SHA_256, 0, 0, &m_hash);
		if (!result)
		{
			result = GetLastError();
			error(_error_silent, "CryptCreateHash failed: 0x%x", result);
		}
		else
		{
			success = true;
		}
	}

	return success;
}

void c_crypto_hasher::dispose(void)
{
	if (m_hash)
	{
		CryptDestroyHash(m_hash);
		m_hash = 0;
	}

	if (m_crypto_provider)
	{
		CryptReleaseContext(m_crypto_provider, 0);
		m_crypto_provider = 0;
	}
}

bool c_crypto_hasher::add_data(void const *data, unsigned long size)
{
	bool success = false;

	if (m_hash)
	{
		if (CryptHashData(m_hash, (BYTE const *)data, size, 0))
		{
			success = true;
		}
		else
		{
			unsigned long result = GetLastError();

			error(_error_silent, "CryptHashData failed: 0x%x", result);
		}
	}

	return success;
}

bool c_crypto_hasher::get_hash(crypto_hash *hash)
{
	bool success = false;

	if (m_hash)
	{
		unsigned long hash_length = sizeof(*hash);

		csmemset(hash, 0, sizeof(*hash));

		if (CryptGetHashParam(m_hash, HP_HASHVAL, (BYTE *)hash, &hash_length, 0))
		{
			match_assert(THIS_FILE, 563, hash_length <= sizeof(crypto_hash));
			success = true;
		}
		else
		{
			unsigned long result = GetLastError();

			error(_error_silent, "CryptGetHashParam failed: 0x%x", result);
		}
	}

	return success;
}
