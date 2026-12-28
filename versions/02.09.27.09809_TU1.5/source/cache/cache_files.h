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
	k_cache_file_version = 8
};

enum e_shared_resource_database_type
{
	_shared_resource_database_type_none = NONE,
	_shared_resource_database_type_first = 0,
	_shared_resource_database_type_ui = _shared_resource_database_type_first,
	_shared_resource_database_type_multiplayer,
	_shared_resource_database_type_single_player,
	k_shared_resource_database_type_count
};

enum e_cache_file_progress_type
{
	_cache_file_progress_completed = 0,
	_cache_file_megabytes_remaining
};

/* ---------- macros */

#if !defined(DEBUG) && !defined(OPENH2_NATIVE) /* port: native lookups always check the loaded table. */
#define tag_get(group_tag, tag_index) (::global_tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)].base_address)
#endif

/* ---------- forward declarations */

struct s_tag_instance_datum;
struct scenario_structure_bsp_reference;

/* ---------- types */

struct s_cache_file_header
{
	long header_signature;
	long version;
	long size;
	long compressed_file_padding;
	long tags_offset;
	long tags_header_size;
	long tag_data_size;
	long total_tags_size;
	c_static_string<256> path;
	c_static_string<32> build_number;
	short scenario_type;
	unsigned long checksum;
	byte compressed[4];
	s_file_last_modification_date slot_modification_date;
	long low_detail_texture_number;
	long low_detail_texture_offset;
	long low_detail_texture_byte_count;
	long string_id_buffers_offset;
	long string_id_count;
	long string_id_data_count;
	long string_id_index_offset;
	long string_id_data_offset;
	c_static_array<bool, k_shared_resource_database_type_count> shared_map_usage;
	byte pad177[1];
	s_file_last_modification_date creation_date;
	s_file_last_modification_date shared_creation_dates[k_shared_resource_database_type_count];
	c_static_string<32> name;
	e_language language;
	c_static_string<256> tag_path;
	long minor_version_number;
	long debug_tag_name_count;
	long debug_tag_name_data_offset;
	long debug_tag_name_data_size;
	long debug_tag_name_index_offset;
	unsigned long realtime_checksum;
	byte unused[0x528];
	long footer_signature;
};

struct s_cache_file_tag_group
{
	unsigned long group_tag;
	unsigned long parent_group_tags[2];
};

struct cache_file_tag_instance
{
	unsigned long group_tag;
	long tag_index;
	void *base_address;
	long size;
};

struct cache_file_tags_header
{
	s_cache_file_tag_group *tag_groups;
	long tag_group_count;
	cache_file_tag_instance *tag_instances;
	long scenario_tag_index;
	long game_globals_tag_index;
	unsigned long tags_checksum;
	long tag_count;
	unsigned long signature;
};

struct tag_iterator
{
	union
	{
		/* What the users of the iterator ask for its index. */
		c_data_iterator<s_tag_instance_datum> data_iterator;

		struct
		{
			void *datum;
			s_data_iterator iterator;
		};
	};

	unsigned long key_group_tag;
};

inline ENUM_POSTFIX_INCREMENT(e_shared_resource_database_type)

/* ---------- prototypes */

e_shared_resource_database_type cache_file_offset_get_shared_type(long offset);
long cache_file_offset_set_shared_type(long offset, e_shared_resource_database_type type);
long cache_file_offset_make_not_shared(long offset);
char const *cache_files_map_directory(void);
void cache_file_get_path(char const *scenario_name, char *cache_file_path, long cache_file_path_size);
bool cache_file_header_verify(s_cache_file_header *header, char const *name, bool fatal);
bool cache_file_header_verify_and_version(s_cache_file_header *header, char const *name, bool fatal);
bool cache_file_tag_group_is_read_only(unsigned long group_tag);
s_cache_file_header const *cache_files_get_header(void);
bool scenario_tags_load(char const *name);
void scenario_tags_unload(void);
bool scenario_structure_bsp_load(short structure_bsp_index, scenario_structure_bsp_reference *reference);
void scenario_structure_bsp_unload(short structure_bsp_index, scenario_structure_bsp_reference *reference);
void tag_files_open(void);
void tag_files_close(void);
void *tag_try_and_get_unsafe(unsigned long expected_group_tag, long tag_index);
char const *tag_get_name_safe(long tag_index);
unsigned long tag_get_group_tag(long tag_index);
unsigned long tag_groups_checksum(void);
unsigned long cache_files_get_checksum(void);
long tag_loaded(unsigned long group_tag, char const *name);
cache_file_tags_header const *cache_file_globals_get_tags_header(void);
long cache_file_globals_get_tag_header_size(void);
void cache_files_enable_writes(void);
void cache_files_disable_writes(void);
bool valid_cache_files_address(void *address);
void cache_files_enable_write_range(void *address, long size);
void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag);
long tag_iterator_next(tag_iterator *iterator);
long cache_file_read(long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority);
real cache_file_map_progress_estimated_megabytes_remaining(e_scenario_type scenario_type, char const *map_name);
long cache_file_map_progress_estimated_miliseconds_remaining(e_scenario_type scenario_type, char const *map_name);
real cache_file_map_progress(e_scenario_type scenario_type, char const *map_name);
real cache_file_map_progress_helper(e_scenario_type scenario_type, char const *map_name, e_cache_file_progress_type progress_type);
unsigned long compute_realtime_checksum(char *buffer, int len);
bool cache_file_blocking_read(long tag_index, long offset, long size, void *buffer);
void const *cache_file_globals_get_tag_cache_base_address(void);
long cache_files_get_total_tags_size(void);
char const *tag_get_name(long tag_index);

#if defined(DEBUG) || defined(OPENH2_NATIVE) /* port: use the same function in both native builds. */
void *tag_get(unsigned long expected_group_tag, long tag_index);
#endif

#ifdef OPENH2_NATIVE
/* port: geometry resources must belong to the active tag or BSP. */
bool cache_file_tag_contains(long tag_index, void const *address, long count, unsigned long element_size);
#endif

/* ---------- globals */

extern char const *k_multiplayer_shared_scenario_tag;
extern char const *k_single_player_shared_scenario_tag;
extern char const *k_main_menu_scenario_tag;
extern char const *k_introduction_scenario_tag;
extern char const *k_cache_file_extension;
extern cache_file_tag_instance *global_tag_instances;

#endif // __CACHE_FILES_H__
