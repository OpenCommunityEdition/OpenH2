#include "cache/cache_file_header.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\tag_groups.cpp"

bool cache_file_blocking_read(long tag_index, long offset, long size, void *buffer);
long cache_file_round_up_read_size(long size);

#define STRING_ID_INDEX(id) ((id) & MASK(STRING_ID_INDEX_BITS))
#define STRING_ID_BUILD(length, index) ((string_id)(((length) << STRING_ID_INDEX_BITS) | (index)))

enum
{
	STRING_ID_INDEX_BITS = 24,

	k_string_id_length = 128,
	k_maximum_string_ids = 24576,
	k_maximum_string_id_storage = k_maximum_string_ids * 300
};

s_tags_working_set g_tags_working_set;
static char g_string_id_storage[k_maximum_string_id_storage];
static long g_string_id_index_buffer[k_maximum_string_ids];
static long g_string_id_count;

static void string_id_read_from_cache_file(unsigned long index, char *string);
static char const *string_id_get_from_cache_file(unsigned long index);

void tag_address_set_base(void *address, long size)
{
	match_assert(THIS_FILE, 5949, address);
	match_assert(THIS_FILE, 5950, size>=0);

	g_tags_working_set.base_address = (byte *)address;
	g_tags_working_set.size = size;
}

long tag_address_to_offset(void const *address)
{
	long offset = NONE;
	byte const *absolute_address = (byte const *)address;

	if (address)
	{
		if (absolute_address >= g_tags_working_set.geom_cache_address && absolute_address < g_tags_working_set.geom_cache_address + g_tags_working_set.geom_cache_size)
		{
			offset = (long)(absolute_address - g_tags_working_set.geom_cache_address) | 0x80000000;
		}
		else if (absolute_address > g_tags_working_set.base_address)
		{
			size_t offset_long = absolute_address - g_tags_working_set.base_address;
			match_assert(THIS_FILE, 5981, offset_long < g_tags_working_set.geom_cache_size);
			offset = (long)offset_long;
		}
		else
		{
			match_assert(THIS_FILE, 5986, false);
		}
	}

	return offset;
}

static char const *tag_block_get_name(tag_block const *block)
{
	return "<unknown>";
}

void *tag_data_get_pointer(tag_data const *data, long offset, long size)
{
	match_assert(THIS_FILE, 5853, size>=0);
	match_assert(THIS_FILE, 5854, offset>=0 && offset+size<=data->size);

	return (byte *)tag_data_get_address(data) + offset;
}

void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size)
{
	match_assert(THIS_FILE, 6068, block);
	match_assert(THIS_FILE, 6069, block->count>=0);

	if (index == 0 && block->count == 0)
	{
		error(_error_silent, "asked for index=0 with block->count=0");
		return NULL;
	}

	match_vassert(THIS_FILE, 6118, index >= 0 && index < block->count,
		csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "#%d is not a valid %s index in [#0, #%d)",
			index, tag_block_get_name(block), block->count));

	match_assert(THIS_FILE, 6126, tag_block_get_address(block));

	void *result = (byte *)tag_block_get_address(block) + index * element_size;

	match_assert(THIS_FILE, 6131, result);

	return result;
}

void *tag_block_get_range_with_size(tag_block const *block, long index, long count, long element_size)
{
	void *address = tag_block_get_element_with_size(block, index, element_size);

	if (count > 1 && index + count > block->count)
	{
		match_vassert(THIS_FILE, 6176, false,
			csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "[#%d, #%d) is not a valid %s range in [#0, #%d)",
				index, index + count, tag_block_get_name(block), block->count));
	}

	return address;
}

void *tag_block_get_element_within_range_with_size(tag_block const *block, long offset_index, long base_index, long count, long element_size)
{
	char const *block_definition_name = "<unknown>";

	match_assert(THIS_FILE, 6194, block);
	match_assert(THIS_FILE, 6195, block->count>=0);

	match_vassert(THIS_FILE, 6215, offset_index >= 0 && offset_index < count,
		csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "#%d is not a valid index in range [#0, #%d) embedded at #%d in [#0, #%d) block '%s'",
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

	g_string_id_count = header->string_id_count;

	if (success)
	{
		long offset = header->string_id_index_offset;
		long read_count = cache_file_round_up_read_size(header->string_id_count * sizeof(long));

		match_assert(THIS_FILE, 6536, read_count < sizeof(g_string_id_index_buffer));
		success = cache_file_blocking_read(NONE, offset, read_count, g_string_id_index_buffer);
	}

	if (success)
	{
		long offset = header->string_id_data_offset;
		long read_count = cache_file_round_up_read_size(header->string_id_data_count);

		match_assert(THIS_FILE, 6551, read_count < sizeof(g_string_id_storage));
		cache_file_blocking_read(NONE, offset, read_count, g_string_id_storage);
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
		if (strcmp_debug(local_string, cache_file_string) == 0)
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

	match_assert(THIS_FILE, 6586, index < g_string_id_count);

	csmemset(string, 0, k_string_id_length);
	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 6596, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	csstrnzcpy(string, &g_string_id_storage[storage_index], k_string_id_length);
}

char *string_id_get_string(string_id id, char *buffer)
{
	unsigned long index = STRING_ID_INDEX(id);

	csmemset(buffer, 0, k_string_id_length);
	match_vwarn(THIS_FILE, 6678, index < g_string_id_count, "string id out of range");
	if (index < g_string_id_count)
	{
		string_id_read_from_cache_file(index, buffer);
	}

	return buffer;
}

char const *string_id_get_string_const(string_id id)
{
	size_t index = STRING_ID_INDEX(id);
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

	match_assert(THIS_FILE, 6569, index < g_string_id_count);

	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 6574, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	text = &g_string_id_storage[storage_index];

	return text;
}

// The name is inferred from the exact string comparison.
string_id string_id_exists_exact(char const *string)
{
	string_id id = _string_id_invalid;
	long count = g_string_id_count;

	for (long index = 0; index < count; index++)
	{
		if (strcmp_debug(string, string_id_get_from_cache_file(index)) == 0)
		{
			id = STRING_ID_BUILD(strlen_debug(string), index);
			break;
		}
	}

	return id;
}

char const *c_old_string_id::get_string() const
{
	return string_id_get_string_const(m_id);
}

// These names are inferred from the reference fields and shared index conversions.
bool tag_reference_is_valid(tag_reference const *reference)
{
	match_assert(THIS_FILE, 5742, reference);

	bool valid = false;
	if (reference && reference->group_tag != NONE && reference->index != NONE)
	{
		valid = true;
	}

	return valid;
}

char const *tag_reference_get_short_name(tag_reference const *reference)
{
	return tag_name_strip_path(tag_get_name(reference->index));
}

long tag_reference_get_index(tag_reference const *reference)
{
	return reference ? reference->index : NONE;
}

long tag_absolute_index_from_shared_index(long absolute_shared_index)
{
	match_assert(THIS_FILE, 6045, absolute_shared_index != NONE);
	return absolute_shared_index + k_first_shared_tag_index;
}

bool tag_absolute_index_is_local(long absolute_tag_index)
{
	return absolute_tag_index < k_first_shared_tag_index;
}

bool tag_absolute_index_is_shared(long absolute_tag_index)
{
	return absolute_tag_index >= k_first_shared_tag_index;
}

long tag_absolute_index_to_shared_index(long absolute_tag_index)
{
	match_assert(THIS_FILE, 6037, absolute_tag_index != NONE);
	return absolute_tag_index - k_first_shared_tag_index;
}

bool tag_index_is_local(long tag_index)
{
	return tag_index != NONE && tag_absolute_index_is_local(tag_index & 0xFFFF);
}

bool tag_index_is_shared(long tag_index)
{
	return tag_index != NONE && tag_absolute_index_is_shared(tag_index & 0xFFFF);
}

long tag_index_to_shared_index(long tag_index)
{
	long index = tag_index & 0xFFFF;
	return tag_absolute_index_is_shared(index) ? index - k_first_shared_tag_index : NONE;
}

void tag_address_set_geometry_cache(void *address, long size)
{
	g_tags_working_set.geom_cache_address = (byte *)address;
	g_tags_working_set.geom_cache_size = size;
}

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	char const *print(char const *format, ...);

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};


struct cache_file_tag_instance
{
	unsigned long group_tag;
	long tag_index;
	long offset_from_base_address;
	long size;
};

cache_file_tag_instance *cache_file_tag_instance_get(long tag_index);
char const *cache_file_tag_group_get_name(unsigned long group_tag);
char *tag_to_string(unsigned long group_tag, char *string);
bool string_is_not_empty(char const *string);

struct c_string_builder
{
	char text[256];
	c_string_builder(char const *format, ...);
};

c_string_builder tag_get_full_name(long tag_index)
{
	return tag_index != NONE
		? c_string_builder("%s.%s", tag_get_name(tag_index), cache_file_tag_group_get_name(cache_file_tag_instance_get(tag_index)->group_tag))
		: c_string_builder("NONE!");
}

void tag_load_missing_tags_report(void)
{
}

void tag_load_missing_tags_reset(void)
{
}

char const *tag_reference_get_name(tag_reference const *reference)
{
	return tag_get_name(reference->index);
}

char const *tag_reference_get_string(tag_reference const *reference, c_static_string<256> *string)
{
	((char *)string)[0] = 0;
	if (!reference)
	{
		csstrnzcpy((char *)string, "<null_tag_reference>", 256);
	}
	else if (reference->group_tag != NONE)
	{
		char group_string[5];
		group_string[0] = 0;
		char const *group = cache_file_tag_group_get_name(reference->group_tag);
		if (!string_is_not_empty(group))
		{
			group = tag_to_string(reference->group_tag, group_string);
		}
		char const *name = tag_reference_get_name(reference);
		if (!string_is_not_empty(name))
		{
			string->print("%s.%s", name, group);
		}
	}

	if (!string->get_string()[0])
	{
		csstrnzcpy((char *)string, "<empty_reference>", 256);
	}

	return string->get_string();
}
