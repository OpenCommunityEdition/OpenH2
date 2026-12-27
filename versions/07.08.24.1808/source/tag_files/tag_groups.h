#ifndef __TAG_GROUPS_H__
#define __TAG_GROUPS_H__
#pragma once


#ifdef TAG_BUILD

/* ---------- headers */

#include "memory/byte_swapping.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

enum e_field_type
{
	_field_string = 0,
	_field_long_string,
	_field_string_id,
	_field_old_string_id,
	_field_char_integer,
	_field_short_integer,
	_field_long_integer,
	_field_angle,
	_field_tag,
	_field_char_enum,
	_field_enum,
	_field_long_enum,
	_field_long_flags,
	_field_word_flags,
	_field_byte_flags,
	_field_point2d,
	_field_rectangle2d,
	_field_rgb_color,
	_field_argb_color,
	_field_real,
	_field_real_fraction,
	_field_real_point2d,
	_field_real_point3d,
	_field_real_vector2d,
	_field_real_vector3d,
	_field_real_quaternion,
	_field_real_euler_angles2d,
	_field_real_euler_angles3d,
	_field_real_plane2d,
	_field_real_plane3d,
	_field_real_rgb_color,
	_field_real_argb_color,
	_field_real_hsv_color,
	_field_real_ahsv_color,
	_field_short_integer_bounds,
	_field_angle_bounds,
	_field_real_bounds,
	_field_real_fraction_bounds,
	_field_tag_reference,
	_field_block,
	_field_long_block_flags,
	_field_word_block_flags,
	_field_byte_block_flags,
	_field_char_block_index,
	_field_char_block_index_custom_search,
	_field_short_block_index,
	_field_short_block_index_custom_search,
	_field_long_block_index,
	_field_long_block_index_custom_search,
	_field_data,
	_field_vertex_buffer,
	_field_array_start,
	_field_array_end,
	_field_pad,
	_field_useless_pad,
	_field_skip,
	_field_explanation,
	_field_custom,
	_field_struct,
	_field_terminator,
	NUMBER_OF_TAG_FIELD_TYPES
};

enum
{
	_tag_data_never_streamed_bit = 0,
	_tag_data_is_text_bit,
	_tag_data_not_in_cache_file_bit,
	NUMBER_OF_TAG_DATA_DEFINITION_FLAGS
};

enum
{
	_tag_reference_unused_bit = 0,
	_tag_reference_non_resolving_bit,
	_tag_reference_sound_bit,
	NUMBER_OF_TAG_GROUP_TAG_REFERENCE_FLAGS
};

enum
{
	_tag_group_is_game_critical_bit = 0,
	_tag_group_is_local_bit,
	_tag_group_is_not_editable_bit,
	_tag_group_can_be_reloaded_bit,
	_tag_group_is_part_of_scenario_bit,
	/* a guess: sounds, the resources of scenarios and cellular automata have it */
	_tag_group_is_not_in_cache_file_bit,
	NUMBER_OF_TAG_GROUP_FLAGS
};

enum
{
	/* the byte swap codes are not enough to read an element: its fields have children */
	_tag_field_set_has_children_bit = 0,
	_tag_field_set_has_structs_bit,
	_tag_field_set_needs_construction_bit,
	_tag_field_set_has_old_string_ids_bit,
	_tag_field_set_has_useless_padding_bit,
	/* its elements are smaller in a cache file */
	_tag_field_set_shrinks_in_cache_file_bit,
	NUMBER_OF_TAG_FIELD_SET_FLAGS
};

/* flags of tag_load() */
enum
{
	_tag_load_for_editing_bit = 0,
	_tag_load_fail_silently_bit,
	_tag_load_without_children_bit,
	_tag_load_orphan_bit,
	_tag_load_report_errors_bit,
	_tag_load_accept_corrupt_data_bit,
	_tag_load_without_postprocess_bit,
	_tag_load_without_default_bit,
	NUMBER_OF_TAG_LOAD_FLAGS
};

enum
{
	MAXIMUM_CHILDREN_PER_TAG = 16
};

/* ---------- macros */

/*
A definitions file looks like this:

	TAG_ENUM(fruit_type_enum, NUMBER_OF_FRUIT_TYPES)
	{
		"apple",
		"pear"
	};

	TAG_REFERENCE_DEFINITION(global_fruit_reference, FRUIT_DEFINITION_TAG);

	TAG_BLOCK(fruit_block, MAXIMUM_FRUITS_PER_BASKET, sizeof(basket_fruit), NULL, NULL, NULL)
	{
		{ _field_enum, "type", &fruit_type_enum },
		FIELD_PAD(2),
		{ _field_tag_reference, "fruit^", &global_fruit_reference },
		{ _field_terminator }
	};

	TAG_GROUP(basket, BASKET_DEFINITION_TAG, 1, sizeof(basket_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
	{
		{ _field_block, "fruits", &fruit_block },
		{ _field_terminator }
	};

The blocks are static, except with GLOBAL_. A block or group with several versions has its arrays of fields and of TAG_FIELD_SETs written out:

	tag_field fruit_fields_v1[] = {...};
	tag_field fruit_fields_v2[] = {...};

	static tag_field_set fruit_field_sets[] =
	{
		TAG_FIELD_SET(fruit_fields_v1, 0, load_old_fruit, sizeof(old_fruit)),
		TAG_FIELD_SET(fruit_fields_v2, 0, NULL, sizeof(fruit))
	};

	static TAG_BLOCK_WITH_FIELD_SETS(fruit_block, "fruit_block", MAXIMUM_FRUITS_PER_BASKET, fruit_field_sets, NULL, NULL, NULL, NULL);
*/

/* ---------- fields */

#define FIELD_PAD(size) { _field_pad, NULL, (void *)(size) }
#define FIELD_USELESS_PAD(size) { _field_useless_pad, NULL, (void *)(size) }
#define FIELD_SKIP(size) { _field_skip, NULL, (void *)(size) }
#define FIELD_ARRAY_START(count) { _field_array_start, NULL, (void *)(count) }
#define FIELD_ARRAY_END { _field_array_end }
#define FIELD_EXPLANATION(name, text) { _field_explanation, name, text }
#define FIELD_CUSTOM(id) { _field_custom, NULL, NULL, id }
#define FIELD_STRUCT(name, struct_definition) { _field_struct, name, &struct_definition }
#define FIELD_TERMINATOR { _field_terminator }

/* ---------- field sets */

#define TAG_FIELD_SET_FULL(fields, index, convert_proc, headerless_element_size, element_size, alignment_bits, parent_version) \
	{ \
		fields, \
		(index), \
		(convert_proc), \
		0, \
		(headerless_element_size), \
		(element_size), \
		(alignment_bits), \
		(parent_version), \
		fields, \
		#element_size, \
		{ #fields "_byte_swap_definition", (element_size), NULL, BYTE_SWAP_DEFINITION_SIGNATURE } \
	}

#define TAG_FIELD_SET(fields, index, convert_proc, element_size) \
	TAG_FIELD_SET_FULL(fields, index, convert_proc, NONE, element_size, 0, NONE)

/* ---------- blocks */

/* 'static' may stand in front of it. The string of the maximum has to be the one of the source, with macros replaced. */
#define TAG_BLOCK_DEFINITION(name, string, maximum_element_count, field_sets, postprocess, format, construct, delete_element, handle_missing) \
	tag_block_definition name = \
	{ \
		string, \
		#name, \
		0, \
		(maximum_element_count), \
		#maximum_element_count, \
		field_sets, \
		NUMBEROF(field_sets), \
		&field_sets[NUMBEROF(field_sets) - 1], \
		NULL, \
		(postprocess_block_proc)(postprocess), \
		(format_block_proc)(format), \
		(construct_block_element_proc)(construct), \
		(delete_block_proc)(delete_element), \
		(handle_missing_tag_proc)(handle_missing) \
	}

#define TAG_BLOCK_WITH_FIELD_SETS(name, string, maximum_element_count, field_sets, postprocess, format, delete_element, handle_missing) \
	TAG_BLOCK_DEFINITION(name, string, maximum_element_count, field_sets, postprocess, format, NULL, delete_element, handle_missing)

#define TAG_BLOCK_WITH_FIELDS_FULL(storage, name, string, fields, maximum_element_count, element_size, alignment_bits, postprocess, format, construct, delete_element, handle_missing) \
	extern tag_field fields[]; \
	extern tag_field_set name##_field_sets[1]; \
	storage TAG_BLOCK_DEFINITION(name, string, maximum_element_count, name##_field_sets, postprocess, format, construct, delete_element, handle_missing); \
	static tag_field_set name##_field_sets[1] = \
	{ \
		TAG_FIELD_SET_FULL(fields, 0, NULL, NONE, element_size, alignment_bits, 0) \
	}

#define TAG_BLOCK_WITH_FIELDS(storage, name, string, fields, maximum_element_count, element_size, alignment_bits, postprocess, format, delete_element, handle_missing) \
	TAG_BLOCK_WITH_FIELDS_FULL(storage, name, string, fields, maximum_element_count, element_size, alignment_bits, postprocess, format, NULL, delete_element, handle_missing)

#define TAG_BLOCK_FULL(storage, name, string, maximum_element_count, element_size, alignment_bits, postprocess, format, delete_element) \
	TAG_BLOCK_WITH_FIELDS(storage, name, string, name##_fields, maximum_element_count, element_size, alignment_bits, postprocess, format, delete_element, NULL); \
	static tag_field name##_fields[] =

/* 'construct' is called with the address of a new element, for structures with a constructor */
#define TAG_BLOCK_CONSTRUCTED(storage, name, string, maximum_element_count, element_size, postprocess, format, construct, delete_element) \
	TAG_BLOCK_WITH_FIELDS_FULL(storage, name, string, name##_fields, maximum_element_count, element_size, 0, postprocess, format, construct, delete_element, NULL); \
	static tag_field name##_fields[] =

#define TAG_BLOCK(name, maximum_element_count, element_size, postprocess, format, delete_element) \
	TAG_BLOCK_FULL(static, name, #name, maximum_element_count, element_size, 0, postprocess, format, delete_element)

#define TAG_BLOCK_NAMED(name, string, maximum_element_count, element_size, postprocess, format, delete_element) \
	TAG_BLOCK_FULL(static, name, string, maximum_element_count, element_size, 0, postprocess, format, delete_element)

#define TAG_BLOCK_ALIGNED(name, maximum_element_count, element_size, alignment_bits, postprocess, format, delete_element) \
	TAG_BLOCK_FULL(static, name, #name, maximum_element_count, element_size, alignment_bits, postprocess, format, delete_element)

#define GLOBAL_TAG_BLOCK(name, maximum_element_count, element_size, postprocess, format, delete_element) \
	TAG_BLOCK_FULL(extern, name, #name, maximum_element_count, element_size, 0, postprocess, format, delete_element)

#define GLOBAL_TAG_BLOCK_NAMED(name, string, maximum_element_count, element_size, postprocess, format, delete_element) \
	TAG_BLOCK_FULL(extern, name, string, maximum_element_count, element_size, 0, postprocess, format, delete_element)

#define GLOBAL_TAG_BLOCK_ALIGNED(name, maximum_element_count, element_size, alignment_bits, postprocess, format, delete_element) \
	TAG_BLOCK_FULL(extern, name, #name, maximum_element_count, element_size, alignment_bits, postprocess, format, delete_element)

/* ---------- structs */

#define TAG_STRUCT_CONSTRUCTED(storage, name, tag, display_name, element_size, postprocess, construct) \
	TAG_BLOCK_WITH_FIELDS_FULL(storage, name##_block, #name, name##_fields, 1, element_size, 0, postprocess, NULL, construct, NULL, NULL); \
	storage tag_struct_definition name = { #name, (tag), (display_name), &name##_block }; \
	static tag_field name##_fields[] =

#define TAG_STRUCT_FULL(storage, name, tag, display_name, element_size, postprocess) \
	TAG_STRUCT_CONSTRUCTED(storage, name, tag, display_name, element_size, postprocess, NULL)

/* 'headerless_element_size': the size in tags that were saved before the structure had a header of its own */
#define TAG_STRUCT_HEADERLESS(storage, name, tag, display_name, headerless_element_size, element_size) \
	extern tag_field name##_fields[]; \
	extern tag_field_set name##_block_field_sets[1]; \
	storage TAG_BLOCK_DEFINITION(name##_block, #name, 1, name##_block_field_sets, NULL, NULL, NULL, NULL, NULL); \
	storage tag_struct_definition name = { #name, (tag), (display_name), &name##_block }; \
	static tag_field_set name##_block_field_sets[1] = \
	{ \
		TAG_FIELD_SET_FULL(name##_fields, 0, NULL, headerless_element_size, element_size, 0, 0) \
	}; \
	static tag_field name##_fields[] =

#define TAG_STRUCT(name, tag, display_name, element_size) TAG_STRUCT_FULL(static, name, tag, display_name, element_size, NULL)
#define GLOBAL_TAG_STRUCT(name, tag, display_name, element_size) TAG_STRUCT_FULL(extern, name, tag, display_name, element_size, NULL)

/* ---------- groups */

#define TAG_GROUP_DEFINITION(name, group_tag, version, flags, parent_tag, postprocess, prepare_to_save, postprocess_for_sync, cache_type_flags, block) \
	tag_group name##_group = \
	{ \
		#name, \
		(flags), \
		(group_tag), \
		(parent_tag), \
		(version), \
		false, \
		(postprocess_tag_proc)(postprocess), \
		(prepare_to_save_tag_proc)(prepare_to_save), \
		(postprocess_tag_for_sync_proc)(postprocess_for_sync), \
		(cache_type_flags), \
		&block \
	}

#define TAG_GROUP_WITH_BLOCK(name, group_tag, version, flags, parent_tag, postprocess, block) \
	TAG_GROUP_DEFINITION(name, group_tag, version, flags, parent_tag, postprocess, NULL, NULL, 0, block)

/* the header block has procedures of its own */
#define TAG_GROUP_FULL(name, group_tag, version, element_size, flags, parent_tag, postprocess, postprocess_block, format_block, delete_block, handle_missing) \
	TAG_BLOCK_WITH_FIELDS(static, name##_block, #name, name##_block_fields, 1, element_size, 0, postprocess_block, format_block, delete_block, handle_missing); \
	TAG_GROUP_WITH_BLOCK(name, group_tag, version, flags, parent_tag, postprocess, name##_block); \
	static tag_field name##_block_fields[] =

#define TAG_GROUP(name, group_tag, version, element_size, flags, parent_tag, postprocess) \
	TAG_GROUP_FULL(name, group_tag, version, element_size, flags, parent_tag, postprocess, NULL, NULL, NULL, NULL)

/* ---------- other definitions */

#define TAG_STRINGS(storage, type, name, count) \
	extern char const *name##_strings[]; \
	storage type name = { (count), name##_strings }; \
	static char const *name##_strings[] =

#define TAG_ENUM(name, count) TAG_STRINGS(static, enum_definition, name, count)
#define TAG_FLAGS(name, count) TAG_STRINGS(static, flags_definition, name, count)
#define GLOBAL_TAG_ENUM(name, count) TAG_STRINGS(extern, enum_definition, name, count)
#define GLOBAL_TAG_FLAGS(name, count) TAG_STRINGS(extern, flags_definition, name, count)

#define TAG_REFERENCE_DEFINITION(name, group_tag) tag_reference_definition name = { 0, (group_tag) }

#define TAG_DATA_DEFINITION(name, flags, alignment_bits, maximum_size, byte_swap_data, copy_data) \
	tag_data_definition name = { #name, (flags), (alignment_bits), (maximum_size), #maximum_size, (byte_swap_data), (copy_data) }

#endif // TAG_BUILD

/* ---------- macros */

#ifndef DEBUG
#define tag_block_get_range_with_size(block, index, count, element_size) tag_block_get_element_with_size(block, index, element_size)
#endif

#ifdef DEBUG
#define TAG_BLOCK_GET_ELEMENT(block, index, type) \
	((type *)tag_block_get_element_with_size(block, index, sizeof(type)))
#else
#define TAG_BLOCK_GET_ELEMENT(block, index, type) \
	(&((type *)(block)->address)[index])
#endif

#ifdef DEBUG
#define TAG_BLOCK_GET_RANGE(block, index, count, type) \
	((type *)tag_block_get_range_with_size(block, index, count, sizeof(type)))
#else
#define TAG_BLOCK_GET_RANGE(block, index, count, type) \
	TAG_BLOCK_GET_ELEMENT(block, index, type)
#endif

#ifdef DEBUG
#define TAG_DATA_GET_POINTER(data, offset, size, type) \
	((type *)tag_data_get_pointer(data, offset, size))
#else
#define TAG_DATA_GET_POINTER(data, offset, size, type) \
	((type *)((byte *)(data)->address + (offset)))
#endif

/* ---------- forward declarations */

enum string_id;
struct s_cache_file_header;

#ifdef TAG_BUILD
enum e_tag_reload_stage;
struct tag_block;
struct tag_block_definition;
struct tag_data;
struct tag_data_definition;
struct tag_field;
struct tag_iterator;
struct tag_reference;
struct tag_struct_definition;
union real_rgb_color;
#endif

/* ---------- types */

#ifdef TAG_BUILD

typedef bool (*postprocess_block_proc)(long tag_index, void *element, bool for_editing);
typedef wchar_t *(*format_block_proc)(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
typedef void (*construct_block_element_proc)(void *element);
typedef void (*delete_block_proc)(tag_block *block, long element_index);
typedef void (*handle_missing_tag_proc)(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index);
typedef bool (*postprocess_tag_proc)(long tag_index, bool for_editing);
typedef void (*prepare_to_save_tag_proc)(long tag_index);
typedef bool (*postprocess_tag_for_sync_proc)(long tag_index);
typedef void (*tag_load_progress_callback)(unsigned long group_tag, char const *tag_name);
typedef void (*byte_swap_tag_data_proc)(void *block_element, void *address, long size);
typedef void (*copy_tag_data_proc)(void *block_element, void *destination, void const *source, long size, long unused);
typedef bool (*convert_field_set_proc)(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
typedef tag_block *(*block_index_custom_search_proc)(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
typedef bool (*block_index_custom_match_proc)(tag_field const *field, tag_block_definition const *block_definition);

struct tag_field
{
	e_field_type type;

	/* name:units#description, with ^ for the name of the element, * for a field that is only shown, ! for an expert's field */
	char const *name;
	void const *definition;
	unsigned long id;
};

struct enum_definition
{
	short count;
	char const **strings;
	real_rgb_color const *colors;
};

/* how the value of a real field is shown, for example a gain in decibels */
struct real_definition
{
	real (*convert_to_shown)(real value);
	real (*convert_from_shown)(real shown);
};

struct flags_definition
{
	short count;
	char const **strings;
	real_rgb_color const *colors; /* NULL in all of them: that it is the same as in enum_definition is a guess */
};

struct s_block_index_custom_search_definition
{
	block_index_custom_search_proc search;
	block_index_custom_match_proc match;
};

struct tag_reference_definition
{
	unsigned long flags;
	unsigned long group_tag;
	unsigned long const *group_tags;
};

struct tag_data_definition
{
	char const *name;
	unsigned long flags;
	long alignment_bits;
	long maximum_size;
	char const *maximum_size_string;
	byte_swap_tag_data_proc byte_swap_data;
	copy_tag_data_proc copy_data;
};

struct tag_struct_definition
{
	char const *name;
	unsigned long tag;
	char const *display_name;
	tag_block_definition *struct_block_definition;
};

struct tag_field_set
{
	/* original_fields or runtime_combined_fields */
	tag_field *field_ptr;
	long index;
	convert_field_set_proc convert;
	long unused;

	/* the size of an element in files that are older than the headers of the field sets, if it is not element_size */
	long headerless_element_size;
	long element_size;
	long alignment_bits;
	long parent_version;
	tag_field *original_fields;
	char const *element_size_string;
	byte_swap_definition bsd;
	unsigned long flags;

	/* the fields of the parents of a group in front of its own */
	tag_field *runtime_combined_fields;
	long cache_file_element_size;
	long useless_padding_size;
};

struct tag_block_definition
{
	char const *name;
	char const *block_name;
	unsigned long flags;
	long maximum_element_count;
	char const *maximum_element_count_string;
	tag_field_set *field_sets;
	unsigned long field_set_count;
	tag_field_set *current_field_set;
	void (*byte_swap_block)(void *element);
	postprocess_block_proc postprocess_block;
	format_block_proc format_block;
	construct_block_element_proc construct_element;
	delete_block_proc delete_block;
	handle_missing_tag_proc handle_missing_tag;
};

struct tag_group
{
	char const *name;
	unsigned long flags;
	unsigned long group_tag;
	unsigned long parent_tag;
	short version;
	bool byte_swap_codes_built;
	postprocess_tag_proc postprocess_tag;
	prepare_to_save_tag_proc prepare_to_save_tag;
	postprocess_tag_for_sync_proc postprocess_on_sync;
	unsigned long cache_type_flags;
	tag_block_definition *header_block_definition;
	unsigned long child_tags[MAXIMUM_CHILDREN_PER_TAG];
	short child_count;
	char const *default_directory;
};

#endif // TAG_BUILD

#ifdef TAG_BUILD

struct tag_block
{
	long count;
	union
	{
		void *address; // of 2004, for code that is not converted yet
		long offset_from_base_address;
	};
	tag_block_definition const *definition;
};

struct tag_data
{
	long size;
	unsigned long flags;
	long stream_position;
	union
	{
		void *address; // of 2004, for code that is not converted yet
		long offset_from_base_address;
	};
	tag_data_definition *definition;
};

struct tag_reference
{
	unsigned long group_tag;
	char *name;
	long name_length;
	long index;
};

/* the tags that are in the shared maps, sorted by group and name */
struct s_shared_tag
{
	unsigned long group_tag;
	char name[256];
	long tag_index;
};

struct s_shared_tag_list
{
	s_shared_tag tags[10000];
	long count;
};

#else

struct tag_block
{
	long count;
	union
	{
		void *address; // of 2004, for code that is not converted yet
		long offset_from_base_address;
	};
};

struct tag_data
{
	long size;
	union
	{
		void *address; // of 2004, for code that is not converted yet
		long offset_from_base_address;
	};
};

struct tag_reference
{
	unsigned long group_tag;
	long index;
};

#endif

class c_old_string_id
{
public:
	bool is_string(char const *string) const;
	char const *get_string() const;

#ifdef TAG_BUILD
	void set_string(char const *string);
#endif

	string_id m_id;
};

/* ---------- prototypes */

void tag_load_missing_tags_reset(void);
void tag_load_missing_tags_report(void);
void *tag_data_get_pointer(tag_data const *data, long offset, long size);
void *tag_block_get_element_within_range_with_size(tag_block const *block, long offset_index, long base_index, long count, long element_size);
void string_id_convert_string(char *string);
bool string_id_load_strings(s_cache_file_header *header);
string_id string_id_exists(char const *string);
char *string_id_get_string(string_id id, char *buffer);
char const *string_id_get_string_const(string_id id);

void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size);

#ifdef DEBUG
void *tag_block_get_range_with_size(tag_block const *block, long index, long count, long element_size);
#endif

#ifdef TAG_BUILD

/* tag groups */
void tag_groups_initialize(void);
void tag_groups_dispose(void);
void tag_groups_initialize_for_shared_tags(s_shared_tag_list const *shared_tags);
void tag_groups_dispose_shared_tags(void);
void tag_groups_dispose_from_old_map(void);
void tag_groups_unload_all(void);
void tag_groups_temporary_register(long group_count, tag_group const **group_list);
void tag_groups_dump_memory(void);
unsigned long tag_groups_checksum(void);
tag_group *tag_group_get_next(tag_group const *group);
tag_group *tag_group_get(unsigned long group_tag);
unsigned long tag_group_get_base_class(unsigned long group_tag);

/* tags */
long tag_new(unsigned long group_tag, char const *name);
long tag_load(unsigned long group_tag, char const *name, unsigned long flags);
void tag_load_children(long tag_index);
long tag_copy(long tag_index);
bool tag_save(long tag_index);
bool tag_rename(long tag_index, char const *new_name);
bool tag_verify(long tag_index);
bool tag_reprocess(unsigned long group_tag, char const *name);
void tag_unload(long tag_index);
void tag_orphan(long tag_index);
void tag_suppress_load_errors(long tag_index);
bool tag_is_orphan(long tag_index);
bool tag_exists(unsigned long group_tag, char const *name);
long tag_loaded(unsigned long group_tag, char const *name);
long tag_loaded_exact(unsigned long group_tag, char const *name);
void tags_verify_all(void);
void *tag_get(unsigned long expected_group_tag, long tag_index);
void *tag_try_and_get(unsigned long expected_group_tag, long tag_index);
unsigned long tag_get_group_tag(long tag_index);
tag_block *tag_get_root_block(long tag_index);
char const *tag_get_name(long tag_index);
void tag_get_path(long tag_index, char *path);
bool tag_read_only(long tag_index);
tag_load_progress_callback tag_set_progress_callback(tag_load_progress_callback callback);
void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag);
long tag_iterator_next(tag_iterator *iterator);

/* tags that are loaded again */
void tag_set_reload_stage(e_tag_reload_stage reload_stage);
e_tag_reload_stage tag_get_reload_stage(void);
bool tag_is_orphan(long tag_index);
void tags_clear_reloaded_flags(void);
void tag_suppress_load_errors(long tag_index);
void tag_mark_for_reload(long tag_index);
bool tag_needs_reloading(long tag_index);

/* tag data */
bool tag_data_load(void *block_element, tag_data *data, bool fail_silently, void *address);
bool tag_data_resize(tag_data *data, long size);
bool tag_data_realloc(tag_data *data, long size);
void tag_data_free(tag_data *data);
void reassign_tag_data_and_memory(tag_data *dest, tag_data *src);

/* tag blocks */
void tag_block_initialize(tag_block *block, tag_block_definition const *definition);
void *tag_block_get_element(tag_block const *block, long index);
long tag_block_add_element(tag_block *block);
long tag_block_insert_element(tag_block *block, long index);
void tag_block_delete_element(tag_block *block, long index);
void tag_block_delete_elements(tag_block *block, unsigned long const *deleted_items_bit_vector);
void tag_block_delete_element_range(tag_block *block, long first_index, long count);
void tag_block_delete_all_elements(tag_block *block);
bool tag_block_swap_elements(tag_block *block, long index0, long index1);
bool tag_block_resize(tag_block *block, long element_count);
bool tag_block_realloc(tag_block *block, long element_count);
void tag_block_free(tag_block *block);
void tag_block_move(tag_block *destination_block, tag_block *source_block);
long tag_block_size(tag_block const *block);
void tag_struct_construct(tag_struct_definition const *definition, void *address);
bool duplicate_recursive_tag_block(tag_block const *source_block, long source_index, tag_block *destination_block, long destination_index);
bool duplicate_recursive_tag_block_elements(tag_block const *source_block, tag_block *destination_block);

/* tag references */
char *tag_name_new(char const *name);
void tag_name_delete(char *name);
void tag_reference_set(tag_reference *reference, unsigned long group_tag, char const *name);
void tag_reference_copy(tag_reference const *src, tag_reference *dst);
bool tag_references_match(tag_reference const *lhs, tag_reference const *rhs);
bool resolve_tag_reference(tag_reference *reference);
void destroy_tag_reference(tag_reference *reference);
void tag_reference_clear(tag_reference *reference);
void reassign_tag_reference_and_memory(tag_reference *dest, tag_reference *src);

/* tag fields */
long tag_field_size(tag_field const *field);
long tag_field_useless_padding_size(tag_field const *field);
long tag_field_cache_file_size(tag_field const *field);
char const *tag_field_type_name(long field_type);
void const *tag_field_type_byte_swap_codes(long field_type);
void *tag_field_copy(tag_field const *field, void *field_address, void const *new_value);
long tag_field_get_enum(tag_field const *field, void const *address);
void tag_field_set_enum(tag_field const *field, void *address, long new_value);
unsigned long tag_field_get_flags(tag_field const *field, void const *address);
void tag_field_set_flags(tag_field const *field, void *address, unsigned long flags);
bool tag_field_test_flag(tag_field const *field, void const *address, long bit);
void tag_field_set_flag(tag_field const *field, void *address, long bit, bool value);
long tag_field_get_block_index(tag_field const *field, void const *address);
void tag_field_set_block_index(tag_field const *field, void *address, long index);
void tag_field_get_string(tag_field const *field, void const *address, char *out_string, long out_string_size);
void tag_field_set_string(tag_field const *field, void *address, char const *in_string);

/* without the terminating zero */
long tag_field_max_string_size(tag_field const *field);
tag_block *tag_block_index_resolve(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address);
tag_block *tag_block_index_resolve_with_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address, tag_block *parent_block);
void tag_block_indexes_adjust(long tag_index, tag_block *block, long *new_indexes, long count);

/* string ids */
string_id string_id_new(char const *string);
unsigned int string_id_length(string_id id);
void string_id_get_pointers(char ***strings, long *count);

#elif defined(DEBUG)

void *tag_get(unsigned long expected_group_tag, long tag_index);

#endif // TAG_BUILD

/* ---------- headers */

#include "tag_files/tag_group_access.h"

#endif // __TAG_GROUPS_H__
