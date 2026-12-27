#ifndef __TNP_CACHE_ENGINE_H__
#define __TNP_CACHE_ENGINE_H__
#pragma once

/* "Tray and Play": the game runs from the disc while a process of its own, TnPCacheEngine.exe, copies the files to the hard disk.
   The client of that process is a library of Microsoft in halo2.exe (0x7fe200 to 0x804000); only what the game calls is declared here.
   The library has no names, all of them are ours. */

/* ---------- types */

class c_tnp_cache_engine
{
public:
	/* how many files have been moved to their place since the start */
	long get_moved_file_count(void);

	long get_cache_directory(wchar_t **out_directory);
	long get_source_directory(wchar_t **out_directory);
	long add_bytes_copied(__int64 byte_count);
	long file_copy_done(void);
	long get_error(unsigned long *out_error_code);
	long clear_error(void);
	long kill_engine(void);
	long get_percent_done(long *out_percent);

	/* the files of the disc in the order in which they are to be copied */
	long get_next_file(wchar_t *out_file_name);
	long skip_next_file(void);

	/* where a file is on the disc; compressed ones have another extension there */
	long get_source_path(wchar_t *out_path, wchar_t const *path, unsigned int path_length);
	long get_file_size(wchar_t const *file_name, long *out_size_high, unsigned long *out_size);
	long move_file(wchar_t const *source_path, wchar_t const *destination_path);

	/* copies are written under a name that ends with "tnptemp"; the file is the handle of Windows (all of them return an HRESULT) */
	long open_file(wchar_t const *path, unsigned long access_mode, unsigned long sharing_mode, unsigned long creation_disposition, unsigned long flags_and_attributes, void * volatile *out_file);
	long close_file(void *file);
	long write_file(void *file, void const *buffer, unsigned long size, unsigned long *bytes_written, unsigned long offset);
	long flush_file(void *file);
	/* reads from the disc are rounded up to a multiple of this */
	long get_read_alignment(unsigned long *out_alignment);

private:
	wchar_t m_cache_directory[260];
	wchar_t m_source_directory[260];
	byte m_unknown410[0x344];
};

/* reads the compressed files of the disc (.dtz) from the start to the end, 0x800820 to 0x800a90 of the same library */
class c_tnp_compressed_file
{
public:
	c_tnp_compressed_file(void);
	~c_tnp_compressed_file(void);

	void open(wchar_t const *path);
	void close(void);
	/* returns the number of bytes; the offset has to be where the last read ended */
	unsigned long read(unsigned long offset, void *buffer, unsigned long size);
	void *get_file(void) const { return m_file; }

private:
	wchar_t m_path[260];
	void *m_file;
	byte m_zlib_stream[0x38];
	void *m_buffer;
	long m_initialized;
};

/* ---------- globals */

extern c_tnp_cache_engine g_tnp_cache_engine;

#endif // __TNP_CACHE_ENGINE_H__
