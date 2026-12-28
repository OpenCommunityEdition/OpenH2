/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\tag_files\\tag_groups.cpp"

#define STRING_ID_INDEX(id) ((id) & MASK(STRING_ID_INDEX_BITS))
#define STRING_ID_BUILD(length, index) ((string_id)(((length) << STRING_ID_INDEX_BITS) | (index)))

enum
{
	STRING_ID_INDEX_BITS = 24,

	k_string_id_length = 128,
	k_maximum_string_ids = 24576,
	k_maximum_string_id_storage = 393216
};

/* ---------- prototypes */

static char const *tag_block_get_name(tag_block const *block);
static void string_id_read_from_cache_file(unsigned long index, char *string);
static char const *string_id_get_from_cache_file(unsigned long index);

/* ---------- globals */

static char g_string_id_storage[k_maximum_string_id_storage];
static long g_string_id_index_buffer[k_maximum_string_ids];
static long g_string_id_count;
static long g_string_id_buffers_offset;

/* ---------- code */

void tag_load_missing_tags_reset(void)
{
}

void tag_load_missing_tags_report(void)
{
}

void *tag_data_get_pointer(tag_data const *data, long offset, long size)
{
	match_assert(THIS_FILE, 4824, size>=0);
	match_assert(THIS_FILE, 4825, offset>=0 && offset+size<=data->size);

	return (byte *)data->address + offset;
}

void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size)
{
	match_assert(THIS_FILE, 4928, block);
	match_assert(THIS_FILE, 4929, block->count>=0);

	if (index < 0 || index >= block->count)
	{
		match_vassert(THIS_FILE, 4965, false,
			csnzprintf(temporary, sizeof(temporary), "#%d is not a valid %s index in [#0, #%d)",
				index, tag_block_get_name(block), block->count));
	}

	match_assert(THIS_FILE, 4969, block->address);

	return (byte *)block->address + index * element_size;
}

static char const *tag_block_get_name(tag_block const *block)
{
	char const *block_name = "";

	block_name = "<unknown>";

	return block_name;
}

#ifdef DEBUG
void *tag_block_get_range_with_size(tag_block const *block, long index, long count, long element_size)
{
	void *address = tag_block_get_element_with_size(block, index, element_size);

	if (count > 1 && index + count > block->count)
	{
		match_vassert(THIS_FILE, 5015, false,
			csnzprintf(temporary, sizeof(temporary), "[#%d, #%d) is not a valid %s range in [#0, #%d)",
				index, index + count, tag_block_get_name(block), block->count));
	}

	return address;
}
#endif

void *tag_block_get_element_within_range_with_size(tag_block const *block, long offset_index, long base_index, long count, long element_size)
{
	char const *block_definition_name = "<unknown>";

	match_assert(THIS_FILE, 5033, block);
	match_assert(THIS_FILE, 5034, block->count>=0);
	match_vassert(THIS_FILE, 5054, offset_index >= 0 && offset_index < count,
		csnzprintf(temporary, sizeof(temporary), "#%d is not a valid index in range [#0, #%d) embedded at #%d in [#0, #%d) block '%s'",
			offset_index, count, base_index, block->count, block_definition_name));

	return tag_block_get_element_with_size(block, base_index + offset_index, element_size);
}

void string_id_convert_string(char *string)
{
	for (char *character = string; *character; character++)
	{
		if (*character >= 'A' && *character <= 'Z')
		{
			*character -= 'A';
			*character += 'a';
		}

		if (*character == ' ' || *character == '-')
		{
			*character = '_';
		}
	}
}

bool string_id_load_strings(s_cache_file_header *header)
{
	bool success = true;

#ifdef OPENH2_NATIVE
	/* port: check both transfers before reading or publishing a table. */
	g_string_id_count = 0;
	g_string_id_buffers_offset = 0;
	if (!header || header->string_id_count <= 0 || header->string_id_count > k_maximum_string_ids ||
		header->string_id_data_count <= 0 || header->string_id_data_count > k_maximum_string_id_storage)
		return false;

	auto valid_read = [header](long offset, long size, long capacity)
	{
		long read_count = cache_file_round_up_read_size(size);
		return offset >= (long)sizeof(*header) && offset % cache_file_round_up_read_size(1) == 0 &&
			offset <= header->size && read_count <= header->size - offset && read_count <= capacity;
	};
	if (!valid_read(header->string_id_index_offset, header->string_id_count * sizeof(long), sizeof(g_string_id_index_buffer)) ||
		!valid_read(header->string_id_data_offset, header->string_id_data_count, sizeof(g_string_id_storage)))
		return false;
#else
	g_string_id_buffers_offset = header->string_id_buffers_offset;
	g_string_id_count = header->string_id_count;
#endif

	if (success)
	{
		long offset = header->string_id_index_offset;
		long read_count = cache_file_round_up_read_size(header->string_id_count * sizeof(long));

#ifndef OPENH2_NATIVE
		/* port: the native check above accepts an exact fit. */
		match_assert(THIS_FILE, 5357, read_count < sizeof(g_string_id_index_buffer));
#endif
		success = cache_file_blocking_read(NONE, offset, read_count, g_string_id_index_buffer);
	}

	if (success)
	{
		long offset = header->string_id_data_offset;
		long read_count = cache_file_round_up_read_size(header->string_id_data_count);

#ifdef OPENH2_NATIVE
		/* port: require the complete data and a terminated string for every index. */
		if (!cache_file_blocking_read(NONE, offset, read_count, g_string_id_storage))
			return false;

		for (long index = 0; index < header->string_id_count; index++)
		{
			long start = g_string_id_index_buffer[index];
			if (start < 0 || start >= header->string_id_data_count)
				return false;
			long remaining = header->string_id_data_count - start;
			if (!memchr(g_string_id_storage + start, 0, remaining < k_string_id_length ? remaining : k_string_id_length))
				return false;
		}
		g_string_id_buffers_offset = header->string_id_buffers_offset;
		g_string_id_count = header->string_id_count;
#else
		match_assert(THIS_FILE, 5372, read_count < sizeof(g_string_id_storage));
		cache_file_blocking_read(NONE, offset, read_count, g_string_id_storage);
#endif
	}

	return success;
}

string_id string_id_exists(char const *string)
{
	string_id id = _string_id_invalid;
	long count = g_string_id_count;
	long index;
	char local_string[k_string_id_length];
	char cache_file_string[k_string_id_length];

	csstrnzcpy(local_string, string, sizeof(local_string));
	string_id_convert_string(local_string);

	for (index = 0; index < count; index++)
	{
		string_id_read_from_cache_file(index, cache_file_string);
		if (strcmp(local_string, cache_file_string) == 0)
		{
			id = STRING_ID_BUILD(strlen_debug(local_string), index);
			break;
		}
	}

	return id;
}

static void string_id_read_from_cache_file(unsigned long index, char *string)
{
	long storage_index;

	match_assert(THIS_FILE, 5418, index >= 0);
	match_assert(THIS_FILE, 5419, index < g_string_id_count);

#ifdef DEBUG
	csmemset(string, 0, k_string_id_length);
#endif
	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 5430, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	csstrnzcpy(string, &g_string_id_storage[storage_index], k_string_id_length);
}

char *string_id_get_string(string_id id, char *buffer)
{
	unsigned long index = STRING_ID_INDEX(id);

	csmemset(buffer, 0, k_string_id_length);
	match_vwarn(THIS_FILE, 5503, index < g_string_id_count, "string id out of range");
	if (index < g_string_id_count)
	{
		string_id_read_from_cache_file(index, buffer);
	}

	return buffer;
}

char const *string_id_get_string_const(string_id id)
{
	unsigned long index = STRING_ID_INDEX(id);
	char const *text = NULL;

	if (index >= 0 && index < g_string_id_count)
	{
		text = string_id_get_from_cache_file(index);
	}

	return text;
}

static char const *string_id_get_from_cache_file(unsigned long index)
{
	long storage_index;
	char const *text;

	match_assert(THIS_FILE, 5390, index >= 0);
	match_assert(THIS_FILE, 5391, index < g_string_id_count);

	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 5397, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	text = &g_string_id_storage[storage_index];

	return text;
}

bool c_old_string_id::is_string(char const *string) const
{
	return m_id != _string_id_invalid && m_id == string_id_exists(string);
}

char const *c_old_string_id::get_string() const
{
	return string_id_get_string_const(m_id);
}
