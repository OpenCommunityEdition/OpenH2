#ifndef __CACHE_FILES_H__
#define __CACHE_FILES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	k_cache_file_header_signature = 'head',
	k_cache_file_footer_signature = 'foot',
	k_cache_file_tags_header_signature = 'tags',
	k_cache_file_structure_bsp_header_signature = 'sbsp',
	k_cache_file_version = 6,
	k_maximum_cache_file_size = 0x10600000,
	k_tag_cache_size = 0xD95800
};

/* ---------- macros */

#ifndef DEBUG
#define tag_get(group_tag, tag_index) (::global_tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)].base_address)
#endif

/* ---------- forward declarations */

struct D3DVertexBuffer;
struct tag_instance_datum;
struct scenario_structure_bsp_reference;

/* ---------- types */

struct cache_file_header
{
	long header_signature;
	long version;
	long size;
	long compressed_file_padding;
	long tags_offset;
	long tags_size;
	char name[32];
	char build_number[32];
	short scenario_type;
	unsigned long checksum;
	bool compressed;
	byte pad61[3];
	file_last_modification_date slot_modification_date;
	long low_detail_texture_number;
	long low_detail_texture_offset;
	long low_detail_texture_byte_count;
	long string_id_buffers_offset;
	long string_id_count;
	long string_id_data_count;
	long string_id_index_offset;
	long string_id_data_offset;
	byte unknown8C[0x770];
	long footer_signature;
};

struct cache_file_tag_instance
{
	unsigned long group_tag;
	unsigned long parent_group_tags[2];
	long tag_index;
	char *name;
	void *base_address;
	unsigned long unused[2];
};

struct cache_file_tags_header
{
	cache_file_tag_instance *tag_instances;
	long scenario_tag_index;
	unsigned long tags_checksum;
	long tag_count;
	long vertex_buffer_count;
	D3DVertexBuffer *vertex_buffers;
	unsigned long signature;
};

struct cache_file_structure_bsp_header
{
	structure_bsp *structure_bsp;
	structure_lightmap *structure_lightmap;
	long vertex_buffer_count;
	D3DVertexBuffer *vertex_buffers;
	long unused[2];
	unsigned long signature;
};

struct tag_iterator
{
	union
	{
		/* What the users of the iterator ask for its index. */
		c_data_iterator<tag_instance_datum> data_iterator;

		struct
		{
			void *datum;
			s_data_iterator iterator;
		};
	};

	unsigned long key_group_tag;
};

/* ---------- prototypes */

char *cache_files_map_directory(void);
void cache_file_get_path(char const *map_name, char *path);
bool cache_file_header_verify(cache_file_header *header, char const *name, bool fatal);
cache_file_header const *cache_files_get_header(void);
void scenario_tags_load(char const *name);
void scenario_tags_unload(void);
bool scenario_structure_bsp_load(scenario_structure_bsp_reference *reference);
void scenario_structure_bsp_unload(scenario_structure_bsp_reference *reference);
void tag_files_open(void);
void tag_files_close(void);
unsigned long tag_get_group_tag(long tag_index);
unsigned long tag_groups_checksum(void);
unsigned long cache_files_get_checksum(void);
long tag_loaded(unsigned long group_tag, char const *name);
void cache_files_enable_writes(void);
void cache_files_disable_writes(void);
void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag);
long tag_iterator_next(tag_iterator *iterator);
long cache_file_read(long tag_index, long offset, long size, void *buffer, bool *completion_flag_reference, async_priority priority);
char *tag_get_name(long tag_index);

#ifdef DEBUG
void *tag_get(unsigned long expected_group_tag, long tag_index);
#endif

/* ---------- globals */

extern char const *k_cache_file_extension;
extern cache_file_tag_instance *global_tag_instances;

#endif // __CACHE_FILES_H__
