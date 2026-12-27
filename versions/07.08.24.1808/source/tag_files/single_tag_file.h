#ifndef __SINGLE_TAG_FILE_H__
#define __SINGLE_TAG_FILE_H__
#pragma once

/* ---------- headers */

#include "tag_files/files.h"

/* ---------- constants */

enum
{
	TAG_HEADER_SIGNATURE = 'BLM!',
	TAG_HEADER_SIGNATURE_USELESS_PADDING = 'MLAB',
	TAG_HEADER_SIGNATURE_OLD_STRING_IDS = 'LAMB',
	TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS = 'ambl',
	TAG_HEADER_SIGNATURE_OLD = 'blam',
	TAG_HEADER_SIGNATURE_BYTE_SWAPPED = 'malb'
};

enum
{
	_tag_file_open_success = 0,
	_tag_file_open_not_found,
	_tag_file_open_access_denied,
	_tag_file_open_bad_path,
	_tag_file_open_bad_version,
	_tag_file_open_corrupt,
	NUMBER_OF_TAG_FILE_OPEN_RESULTS
};

/* ---------- types */

struct tag_header
{
	char unused[36];
	unsigned long group_tag;
	unsigned long checksum;
	long data_offset;
	long data_length;
	unsigned long user_reserved;
	short version;
	char foundation_tag_file_index;
	char owner_index;
	unsigned long signature;
};

struct byte_swap_definition;

class c_single_tag_file
{
public:
	c_single_tag_file();
	void initialize();
	void dispose();
	bool create(unsigned long group_tag, char const *name);
	bool open(unsigned long group_tag, char const *name, bool write_permission, bool fail_silently, long *result_code);
	void close();
	bool is_open() const;
	void get_tag_header(tag_header *header) const;
	bool read_only() const;
	unsigned long checksum() const;
	long size() const;
	bool needs_byteswapping() const;
	bool has_broken_field_set_definitions() const;
	bool has_old_string_ids() const;
	bool has_useless_padding() const;
	bool read_failed() const { return m_read_failed; }
	bool seek(long position);
	bool read(long position, long size, bool fail_silently, void *buffer);
	bool write(long position, long size, void *buffer);

private:
	void enable_byte_swapping_internal(bool enable);
	void byteswap_be_internal(byte_swap_definition *definition, void *data, long count);
	bool read_header_internal(unsigned long group_tag, bool fail_silently, long *result_code);
	bool write_header_internal(tag_header *header);
	bool read_from_buffer_or_file(long position, long size, bool fail_silently, void *buffer);

	static long const k_max_buffer_size = 0x40000;

	bool m_tag_is_open;
	bool m_write_permission;
	bool m_needs_byteswapping;
	char m_name[k_maximum_filename_length];
	s_file_reference m_file;
	tag_header m_header;
	byte *m_buffer;
	long m_buffer_size;

	/* a read has failed since the file was opened; the name is ours */
	bool m_read_failed;
};

/* ---------- prototypes */

bool tag_file_checksum(unsigned long group_tag, char const *name, unsigned long *out_checksum);

#endif // __SINGLE_TAG_FILE_H__
