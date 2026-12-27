/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "memory/crc.h"
#include "memory/persist.h"
#include "memory/wrapped_arrays.h"
#include "architect/h2alang/h2alang.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#ifdef TAG_BUILD
#include "tag_files/tag_files_sync_host_target.h"
#endif
#include "tag_files/tag_groups.h"
#include "toolbox/simple_persist_streams.h"
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\tag_file_index.cpp"

#define TAGS_DIRECTORY "\\tags\\"

/* Every short name consists of two numbers with this many values. */
#define TAG_FILE_SHORT_NAME_RADIX 100

/* ---------- types */

struct tag_file_index_entry
{
	unsigned long group_tag;
	s_file_last_modification_date last_modification_date;
	unsigned long unused;
	long version;
	unsigned long short_name_offset;
	unsigned long name_offset;
};

struct tag_file_index_header
{
	unsigned long size;
	unsigned long version;
	unsigned long next_short_name_index;
	unsigned long target_system_hash;
	system_unique_identifier creator_tag;
	long tag_file_count;
	unsigned long files_offset;
	unsigned long files_size;
	tag_file_index_entry *files;
	unsigned long name_buffer_offset;
	unsigned long name_buffer_size;
	char const *name_buffer;
};

struct tag_file_index_accelerated_file
{
	unsigned long checksum;
	long file_index;
};

struct tag_file_index_accelerator
{
	tag_file_index_header const *header;
	long file_count;
	tag_file_index_accelerated_file *files;
};

/* ---------- prototypes */

static int __cdecl tag_file_index_build_qsort_proc(void const *a, void const *b);

static unsigned long build_target_system_identifier(char const *target_system_name);
static bool tag_file_index_header_valid(tag_file_index_header const *header);
static tag_file_index_header const *tag_file_index_verify(void const *tag_file_index);
static char const *tag_file_index_get_name(tag_file_index_header const *index, unsigned long name_offset);

static unsigned long tag_file_index_accelerator_checksum_name_and_group(unsigned long group_tag, char const *name);
static tag_file_index_entry *tag_file_index_accelerator_lookup_file(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name);
static int __cdecl tag_file_index_accelerated_file_qsort_proc(tag_file_index_accelerated_file const *a, tag_file_index_accelerated_file const *b);

/* ---------- globals */

static void const *global_tag_file_index = NULL;

/* the date of a file that has to be looked up */
static s_file_last_modification_date const k_unknown_last_modification_date = { 0 };

/* ---------- code */

void *tag_file_index_load(char const *path)
{
	c_simple_file_persist_stream index_stream(path, FLAG(_permission_read_bit));

	return tag_file_index_load_from_stream(&index_stream);
}

void *tag_file_index_load_from_stream(c_persist_stream *persist_stream)
{
	void *result = NULL;
	unsigned long index_size;

	if (persist_stream->get_total_size(&index_size) && index_size >= sizeof(tag_file_index_header))
	{
		void *tag_file_index = match_malloc(THIS_FILE, 120, index_size);

		if (tag_file_index)
		{
			if (persist_stream->read(tag_file_index, index_size))
			{
				tag_file_index_header *header = (tag_file_index_header *)tag_file_index;

				if (header->size <= index_size &&
					header->version == TAG_FILE_INDEX_VERSION &&
					header->files_offset <= header->size &&
					header->files_size == header->tag_file_count * sizeof(tag_file_index_entry) &&
					header->files_offset + header->files_size <= header->size &&
					header->name_buffer_offset <= header->size &&
					header->name_buffer_offset + header->name_buffer_size <= header->size)
				{
					header->files = (tag_file_index_entry *)offset_pointer(header, header->files_offset);
					header->name_buffer = (char *)offset_pointer(header, header->name_buffer_offset);
					result = tag_file_index;
				}
				else
				{
					error(_error_silent, c_string_resource(0x1052).c_str()); // "tag file index looked corrupted"
				}
			}
			else
			{
				error(_error_silent, c_string_resource(0x1053).c_str()); // "tag file index couldn't be read into memory"
			}

			if (!result)
			{
				match_free(THIS_FILE, 160, tag_file_index);
			}
		}
		else
		{
			error(_error_silent, c_string_resource(0x1054).c_str()); // "tag file index couldn't be allocated"
		}
	}

	return result;
}

bool tag_file_index_save(void const *tag_file_index, char const *path)
{
	bool success = false;
	c_simple_file_persist_stream index_stream(path, FLAG(_permission_write_bit));

	if (tag_file_index_save_to_stream(tag_file_index, &index_stream))
	{
		unsigned long index_size;

		index_stream.get_position(&index_size);
		success = index_stream.set_total_size(index_size);
	}

	return success;
}

bool tag_file_index_save_to_stream(void const *tag_file_index, c_persist_stream *persist_stream)
{
	bool success = false;
	tag_file_index_header const *header = tag_file_index_verify(tag_file_index);

	if (header)
	{
		success = persist_stream->write(header, header->size);
	}

	return success;
}

void *tag_file_index_build_custom(void const *old_index, char const *target_system_name, s_tag_file_index_builder *index_builder, bool verbose)
{
	match_assert(THIS_FILE, 277, index_builder);

	if (index_builder->new_proc)
	{
		index_builder->new_proc(index_builder->user_data);
	}

	void *result = NULL;
	tag_file_index_accelerator *accelerator = old_index ? tag_file_index_accelerator_new(old_index) : NULL;
	tag_file_index_file *files = (tag_file_index_file *)match_malloc(THIS_FILE, 287, k_maximum_tag_files_per_index * sizeof(tag_file_index_file));
	long old_file_count = 0;
	long tag_file_count = 0;
	unsigned long name_buffer_size = 0;

	if (files && (!old_index || accelerator))
	{
		unsigned long next_short_name_index = 0;

		if (old_index)
		{
			tag_file_index_header const *old_header = tag_file_index_verify(old_index);

			next_short_name_index = old_header->next_short_name_index;
		}

		wchar_t message_buffer[512];

		// the last text is given as an object, not as a pointer: a mistake of the original without effect
		csnzprintf(message_buffer, NUMBEROF(message_buffer), c_string_resource(0x13a0).c_str(), target_system_name ? c_string_converter(target_system_name).get_wide() : L"* ", // "building index file for %s%s..."
			!old_index ? c_string_resource(0x13a1) : c_string_resource(0x13a2)); // " from scratch", " from old index file"
		progress_new(message_buffer);
		progress_update(0, 3);

		if (index_builder->update_existing_files && old_index)
		{
			tag_file_index_header const *old_header = tag_file_index_verify(old_index);
			tag_file_index_iterator old_index_iterator;

			old_file_count = old_header->tag_file_count;
			tag_file_index_iterator_new(&old_index_iterator, old_index, NONE, NULL, false);

			while (tag_file_index_iterator_next(&old_index_iterator, &files[tag_file_count]))
			{
				name_buffer_size += strlen(files[tag_file_count].short_name) + 1;
				name_buffer_size += strlen(files[tag_file_count].name) + 1;
				tag_file_count++;
			}
		}

		s_file_reference file;
		s_file_last_modification_date file_date;

		while (index_builder->next_proc(index_builder->user_data, &file, &file_date))
		{
			char full_name_buffer[k_maximum_filename_length];
			char *name;
			unsigned long group_tag;
			char extension[k_maximum_filename_length];

			file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), full_name_buffer);
			csstrnlwr(full_name_buffer, sizeof(full_name_buffer));

			/* the names in the index do not contain the directory of the tags */
			if (PathIsRelativeA(full_name_buffer))
			{
				name = strchr(full_name_buffer, '\\');
				if (!name)
				{
					name = full_name_buffer;
				}
				else
				{
					name++;
				}
			}
			else
			{
				name = full_name_buffer;
			}

			file_reference_get_name(&file, FLAG(_name_extension_bit), extension);
			csstrnlwr(extension, sizeof(extension));
			group_tag = group_name_to_group_tag(extension);

			if (group_tag != NONE)
			{
				bool new_file = !index_builder->update_existing_files;
				tag_file_index_entry const *old_entry;

				match_assert(THIS_FILE, 412, tag_file_count<k_maximum_tag_files_per_index);

				csmemset(&files[tag_file_count], 0, sizeof(files[tag_file_count]));
				files[tag_file_count].cache_file_block_index = NONE;

				if (old_index && (old_entry = tag_file_index_accelerator_lookup_file(accelerator, group_tag, name)) != NULL)
				{
					if (new_file)
					{
						csstrnzcpy(files[tag_file_count].short_name, tag_file_index_get_name(accelerator->header, old_entry->short_name_offset), sizeof(files[tag_file_count].short_name));
						files[tag_file_count].cache_file_block_index = old_entry->version;
					}
					else
					{
						tag_file_index_file key_file;
						tag_file_index_file *old_file;

						key_file.group_tag = group_tag;
						csstrnzcpy(key_file.name, name, sizeof(key_file.name));
						old_file = (tag_file_index_file *)bsearch(&key_file, files, old_file_count, sizeof(tag_file_index_file), tag_file_index_build_qsort_proc);
						match_assert(THIS_FILE, 438, old_file);
						old_file->last_modification_date = file_date;
					}
				}
				else
				{
					unsigned long short_name_index = next_short_name_index++;

					new_file = true;
					csnzprintf(files[tag_file_count].short_name, sizeof(files[tag_file_count].short_name), sizeof(files[tag_file_count].short_name), "%03d\\%02d", short_name_index / TAG_FILE_SHORT_NAME_RADIX, short_name_index % TAG_FILE_SHORT_NAME_RADIX);
				}

				if (new_file)
				{
					csstrnzcpy(files[tag_file_count].name, name, sizeof(files[tag_file_count].name));
					files[tag_file_count].last_modification_date = file_date;
					files[tag_file_count].group_tag = group_tag;
					name_buffer_size += strlen(files[tag_file_count].short_name) + 1;
					name_buffer_size += strlen(files[tag_file_count].name) + 1;
					tag_file_count++;
				}
			}
		}

		progress_update(1, tag_file_count + 3);
		qsort(files, tag_file_count, sizeof(tag_file_index_file), tag_file_index_build_qsort_proc);

		unsigned long index_size = tag_file_count * sizeof(tag_file_index_entry) + name_buffer_size + sizeof(tag_file_index_header);
		void *tag_file_index = match_malloc(THIS_FILE, 482, index_size);

		if (tag_file_index)
		{
			tag_file_index_header *header = (tag_file_index_header *)tag_file_index;

			csmemset(header, 0, sizeof(*header));
			header->size = index_size;
			header->version = TAG_FILE_INDEX_VERSION;
			header->next_short_name_index = next_short_name_index;
			header->target_system_hash = build_target_system_identifier(target_system_name);
			system_unique_identifier_get(&header->creator_tag);
			header->tag_file_count = tag_file_count;
			header->files_offset = sizeof(tag_file_index_header);
			header->files_size = tag_file_count * sizeof(tag_file_index_entry);
			header->files = (tag_file_index_entry *)offset_pointer(tag_file_index, header->files_offset);
			header->name_buffer_offset = header->files_offset + header->files_size;
			header->name_buffer_size = name_buffer_size;
			header->name_buffer = (char *)offset_pointer(tag_file_index, header->name_buffer_offset);

			c_wrapped_array<tag_file_index_entry> compressed_tag_entries(header->files, tag_file_count);
			char *name_buffer = (char *)header->name_buffer;
			unsigned long next_name_buffer_offset = 0;

			for (long file_index = 0; file_index < tag_file_count; file_index++)
			{
				tag_file_index_entry *entry = &compressed_tag_entries[file_index];
				unsigned long tag_name_buffer_size;
				unsigned long short_name_buffer_size;

				entry->group_tag = files[file_index].group_tag;
				entry->last_modification_date = files[file_index].last_modification_date;
				entry->version = files[file_index].cache_file_block_index;
				entry->name_offset = next_name_buffer_offset;

				tag_name_buffer_size = strlen(files[file_index].name) + 1;
				match_assert(THIS_FILE, 520, next_name_buffer_offset+tag_name_buffer_size<=name_buffer_size);
				csstrnzcpy(name_buffer + next_name_buffer_offset, files[file_index].name, tag_name_buffer_size);
				next_name_buffer_offset += tag_name_buffer_size;

				entry->short_name_offset = next_name_buffer_offset;
				short_name_buffer_size = strlen(files[file_index].short_name) + 1;
				match_assert(THIS_FILE, 526, next_name_buffer_offset+short_name_buffer_size<=name_buffer_size);
				csstrnzcpy(name_buffer + next_name_buffer_offset, files[file_index].short_name, short_name_buffer_size);
				next_name_buffer_offset += short_name_buffer_size;

				if (file_compare_last_modification_dates(&entry->last_modification_date, &k_unknown_last_modification_date) == 0)
				{
					s_file_reference tag_file_reference;

					tag_file_get_file_reference(&tag_file_reference, files[file_index].group_tag, files[file_index].name);
					file_get_last_modification_date(&tag_file_reference, &entry->last_modification_date);
				}

				progress_update(file_index + 1, tag_file_count + 3);
			}

			match_assert(THIS_FILE, 540, next_name_buffer_offset==name_buffer_size);
			result = tag_file_index;
		}

		progress_update(tag_file_count + 3, tag_file_count + 3);
		progress_done();
	}

	if (accelerator)
	{
		tag_file_index_accelerator_delete(accelerator);
	}

	if (files)
	{
		match_free(THIS_FILE, 576, files);
	}

	tag_files_flush();

	return result;
}

void *tag_file_index_build(void const *old_index, char const *target_system_name, char const *directory_name, bool verbose)
{
	void *tag_file_index = NULL;
	s_find_file_data tag_file_find_data;
	s_file_reference directory;
	s_tag_file_index_builder default_index_builder;

	default_index_builder.user_data = &tag_file_find_data;
	default_index_builder.next_proc = (tag_file_index_builder_next_proc)find_files_next;
	default_index_builder.new_proc = NULL;
	default_index_builder.update_existing_files = false;

	tag_file_get_file_reference(&directory, NONE, directory_name);
	find_files_start(&tag_file_find_data, FLAG(_find_files_recursive_bit), &directory);
	tag_file_index = tag_file_index_build_custom(old_index, target_system_name, &default_index_builder, verbose);
	find_files_end(&tag_file_find_data);

	return tag_file_index;
}

/* The new index keeps the files of the old one that are not in the directory. The name is ours. */
void *tag_file_index_build_update(void const *old_index, char const *target_system_name, char const *directory_name, bool verbose)
{
	void *tag_file_index = NULL;
	s_find_file_data tag_file_find_data;
	s_file_reference directory;
	s_tag_file_index_builder default_index_builder;

	default_index_builder.user_data = &tag_file_find_data;
	default_index_builder.next_proc = (tag_file_index_builder_next_proc)find_files_next;
	default_index_builder.new_proc = NULL;
	default_index_builder.update_existing_files = true;

	tag_file_get_file_reference(&directory, NONE, directory_name);
	find_files_start(&tag_file_find_data, FLAG(_find_files_recursive_bit), &directory);
	tag_file_index = tag_file_index_build_custom(old_index, target_system_name, &default_index_builder, verbose);
	find_files_end(&tag_file_find_data);

	return tag_file_index;
}

void tag_file_index_free(void const *tag_file_index)
{
	tag_file_index_verify(tag_file_index);
	match_free(THIS_FILE, 587, (void *)tag_file_index);
}

static int __cdecl tag_file_index_build_qsort_proc(void const *a, void const *b)
{
	tag_file_index_file const *file0 = (tag_file_index_file const *)a;
	tag_file_index_file const *file1 = (tag_file_index_file const *)b;
	int sort_order = strcmp(file0->name, file1->name);

	if (sort_order == 0)
	{
		if (file0->group_tag < file1->group_tag)
		{
			sort_order = -1;
		}
		else if (file0->group_tag > file1->group_tag)
		{
			sort_order = 1;
		}
	}

	return sort_order;
}


void tag_file_index_file_invalidate(tag_file_index_file *in_out_entry)
{
	match_assert(THIS_FILE, 611, in_out_entry);

	in_out_entry->last_modification_date = k_unknown_last_modification_date;
}

long tag_file_index_size(void const *tag_file_index)
{
	tag_file_index_header const *header = tag_file_index_verify(tag_file_index);

	return header ? header->size : NONE;
}

long tag_file_index_file_count(void const *tag_file_index)
{
	tag_file_index_header const *header = tag_file_index_verify(tag_file_index);

	return header ? header->tag_file_count : 0;
}

void tag_file_index_set(void const *tag_file_index)
{
	tag_file_index_verify(tag_file_index);
	global_tag_file_index = tag_file_index;
}

void const *tag_file_index_get()
{
	return global_tag_file_index;
}

bool tag_file_index_get_file(void const *tag_file_index, long file_index, tag_file_index_file *file)
{
	bool success = false;
	tag_file_index_header const *index_header = tag_file_index_verify(tag_file_index);

	match_assert(THIS_FILE, 625, index_header);

	if (IN_RANGE(file_index, 0, index_header->tag_file_count))
	{
		tag_file_index_entry const *entry = &index_header->files[file_index];
		char const *name = tag_file_index_get_name(index_header, entry->name_offset);
		char const *short_name = tag_file_index_get_name(index_header, entry->short_name_offset);

		file->group_tag = entry->group_tag;
		file->last_modification_date = entry->last_modification_date;
		file->cache_file_block_index = entry->version;
		csstrnzcpy(file->name, name, sizeof(file->name));
		csstrnzcpy(file->short_name, short_name, sizeof(file->short_name));
		success = true;
	}

	return success;
}

bool tag_file_index_update_file(void *tag_file_index, long file_index, tag_file_index_file const *file)
{
	bool success = false;
	tag_file_index_header const *index_header = tag_file_index_verify(tag_file_index);

	match_assert(THIS_FILE, 653, index_header);
	if (IN_RANGE(file_index, 0, index_header->tag_file_count))
	{
		tag_file_index_entry *entry = &index_header->files[file_index];

		if (strcmp(file->name, tag_file_index_get_name(index_header, entry->name_offset)) == 0 &&
			strcmp(file->short_name, tag_file_index_get_name(index_header, entry->short_name_offset)) == 0)
		{
			entry->last_modification_date = file->last_modification_date;
			entry->version = file->cache_file_block_index;
		}
	}

	return success;
}

void tag_file_index_iterator_new(tag_file_index_iterator *iterator, void const *tag_file_index, unsigned long key_group_tag, char const *key_name, bool match_path_prefix)
{
	match_assert(THIS_FILE, 677, key_group_tag==NONE || tag_group_get(key_group_tag));
	match_assert(THIS_FILE, 678, !key_name || strlen(key_name)<k_tag_file_name_length);

	tag_file_index_verify(tag_file_index);
	iterator->index = tag_file_index;
	iterator->file_index = NONE;
	iterator->next_file_index = 0;
	iterator->group = tag_group_get(key_group_tag);
	iterator->key_name = key_name;
	iterator->match_path_prefix = match_path_prefix;
}

bool tag_file_index_iterator_next(tag_file_index_iterator *iterator, tag_file_index_file *file)
{
	tag_file_index_header const *header = tag_file_index_verify(iterator->index);
	bool success;
	bool found;

	match_assert(THIS_FILE, 697, header);

	success = false;
	found = false;
	do
	{
		if (IN_RANGE(iterator->next_file_index, 0, header->tag_file_count - 1))
		{
			tag_file_index_entry const *entry = &header->files[iterator->next_file_index];
			bool group_matches = false;
			tag_group const *group;

			iterator->file_index = iterator->next_file_index++;

			group = iterator->group;
			if (!group || entry->group_tag == group->group_tag)
			{
				group_matches = true;
			}
			else
			{
				for (short child_index = 0; child_index < group->child_count; child_index++)
				{
					if (entry->group_tag == group->child_tags[child_index])
					{
						group_matches = true;
						break;
					}
				}
			}

			if (group_matches)
			{
				char const *name;

				match_vassert(THIS_FILE, 739, entry->name_offset<=header->name_buffer_size, "tag file index looks corrupt");
				name = tag_file_index_get_name(header, entry->name_offset);

				if (!iterator->key_name)
				{
					found = true;
				}
				else if (iterator->match_path_prefix)
				{
					found = csstrnicmp(iterator->key_name, name, strlen(iterator->key_name)) == 0;
				}
				else
				{
					char const *filename = strrchr(name, '\\');

					filename = !filename ? name : filename + 1;
					found = csstricmp(iterator->key_name, filename) == 0;
				}

				if (found)
				{
					char const *short_name;

					match_vassert(THIS_FILE, 760, entry->short_name_offset<=header->name_buffer_size, "tag file index looks corrupt");
					short_name = tag_file_index_get_name(header, entry->short_name_offset);

					file->group_tag = entry->group_tag;
					file->last_modification_date = entry->last_modification_date;
					file->cache_file_block_index = entry->version;
					csstrnzcpy(file->name, name, sizeof(file->name));
					csstrnzcpy(file->short_name, short_name, sizeof(file->short_name));
				}
			}

			success = true;
		}
		else
		{
			success = false;
		}
	} while (!found && success);

	return success;
}

bool tag_file_indices_creator_tags_equal(void const *index0, void const *index1)
{
	tag_file_index_header const *header0 = tag_file_index_verify(index0);
	tag_file_index_header const *header1 = tag_file_index_verify(index1);

	return system_unique_identifiers_equal(&header1->creator_tag, &header0->creator_tag);
}

#ifdef TAG_BUILD

/* The name is inferred: does the index in this file of the target have the same creator tag? */
bool tag_file_index_matches_target(void const *tag_file_index, c_sync_target *target, unsigned long index_offset, char const *file_name)
{
	bool matches = false;
	tag_file_index_header const *header = tag_file_index_verify(tag_file_index);

	if (header)
	{
		tag_file_index_header remote_header;

		matches = system_unique_identifiers_equal(&remote_header.creator_tag, &header->creator_tag);
	}

	return matches;
}

#endif

bool tag_file_indices_target_systems_equal(void const *tag_file_index, char const *target_system_name)
{
	tag_file_index_header const *old_header = tag_file_index_verify(tag_file_index);
	unsigned long target_system_hash;
	bool equal;

	match_assert(THIS_FILE, 843, old_header);

	target_system_hash = build_target_system_identifier(target_system_name);
	equal = true;

	if (!old_header->target_system_hash || !target_system_hash)
	{
		equal = true;
	}
	else
	{
		equal = old_header->target_system_hash == target_system_hash;
	}

	return equal;
}

void tag_file_indices_difference_new(tag_file_indices_difference *difference, void const *old_index, void const *new_index)
{
	if (old_index)
	{
		tag_file_index_verify(old_index);
	}
	tag_file_index_verify(new_index);

	difference->new_index = new_index;
	tag_file_index_iterator_new(&difference->new_iterator, new_index, NONE, NULL, false);
	difference->old_index = old_index;
	difference->old_file_valid = false;
	difference->found_in_old_index = false;

	if (old_index)
	{
		tag_file_index_iterator_new(&difference->old_iterator, old_index, NONE, NULL, false);
	}

	difference->forced_group_tags = NULL;
	difference->forced_group_tag_count = 0;
}

void tag_file_indices_difference_new_with_forced_groups(
	tag_file_indices_difference *difference,
	void const *old_index,
	void const *new_index,
	unsigned long const *forced_group_tags,
	long forced_group_tag_count)
{
	tag_file_indices_difference_new(difference, old_index, new_index);
	difference->forced_group_tags = forced_group_tags;
	difference->forced_group_tag_count = forced_group_tag_count;
}

bool tag_file_indices_difference_next(tag_file_indices_difference *difference, tag_file_index_file *file)
{
	bool different = false;
	bool finished = false;

	difference->found_in_old_index = false;

	do
	{
		if (tag_file_index_iterator_next(&difference->new_iterator, file))
		{
			if (difference->old_index)
			{
				int sort_order = -1;

				while (true)
				{
					if (!difference->old_file_valid && tag_file_index_iterator_next(&difference->old_iterator, &difference->old_file))
					{
						difference->old_file_valid = true;
					}

					if (difference->old_file_valid)
					{
						sort_order = tag_file_index_build_qsort_proc(file, &difference->old_file);

						if (sort_order >= 0)
						{
							difference->old_file_valid = false;
						}
					}

					if (sort_order <= 0)
					{
						break;
					}
				}

				if (sort_order == 0)
				{
					if (file_compare_last_modification_dates(&difference->old_file.last_modification_date, &file->last_modification_date) != 0 ||
						difference->old_file.cache_file_block_index != file->cache_file_block_index ||
						file_compare_last_modification_dates(&difference->old_file.last_modification_date, &k_unknown_last_modification_date) == 0)
					{
						different = true;
					}
					else if (difference->forced_group_tags && difference->forced_group_tag_count > 0)
					{
						unsigned long const *forced_group_tags_end = difference->forced_group_tags + difference->forced_group_tag_count;

						different = std::find(difference->forced_group_tags, forced_group_tags_end, difference->old_file.group_tag) != forced_group_tags_end;
					}

					if (different)
					{
						difference->found_in_old_index = true;
					}
				}
				else
				{
					match_assert(THIS_FILE, 969, sort_order<0);
					different = true;
				}
			}
			else
			{
				different = true;
			}
		}
		else
		{
			finished = true;
		}
	} while (!finished && !different);

	return different;
}

static unsigned long build_target_system_identifier(char const *target_system_name)
{
	unsigned long hash = 0;

	if (target_system_name && strcmp(target_system_name, "") != 0)
	{
		hash = string_hash(target_system_name);
	}

	return hash;
}

static tag_file_index_header const *tag_file_index_verify(void const *tag_file_index)
{
	tag_file_index_header const *header = (tag_file_index_header const *)tag_file_index;
	bool valid = false;

	match_assert(THIS_FILE, 996, header);

	if (tag_file_index_header_valid(header))
	{
		valid = true;
	}

	return valid ? header : NULL;
}

static bool tag_file_index_header_valid(tag_file_index_header const *header)
{
	match_assert(THIS_FILE, 1008, header);

	return header->version == TAG_FILE_INDEX_VERSION;
}

static int __cdecl tag_file_index_accelerated_file_qsort_proc(tag_file_index_accelerated_file const *a, tag_file_index_accelerated_file const *b)
{
	return a->checksum == b->checksum ? 0 : (a->checksum > b->checksum ? 1 : -1);
}

static unsigned long tag_file_index_accelerator_checksum_name_and_group(unsigned long group_tag, char const *name)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, name, strlen(name));
	crc_checksum_buffer(&checksum, &group_tag, sizeof(group_tag));

	return checksum;
}

tag_file_index_accelerator *tag_file_index_accelerator_new(void const *tag_file_index)
{
	tag_file_index_accelerator *accelerator = (tag_file_index_accelerator *)match_malloc(THIS_FILE, 1038, sizeof(tag_file_index_accelerator));

	if (accelerator)
	{
		tag_file_index_header const *header = tag_file_index_verify(tag_file_index);
		bool success = false;

		csmemset(accelerator, 0, sizeof(*accelerator));
		accelerator->header = header;

		if (header->tag_file_count == 0)
		{
			success = true;
		}
		else
		{
			tag_file_index_accelerated_file *files = (tag_file_index_accelerated_file *)match_malloc(THIS_FILE, 1057, header->tag_file_count * sizeof(tag_file_index_accelerated_file));

			if (files)
			{
				for (long file_index = 0; file_index < header->tag_file_count; file_index++)
				{
					tag_file_index_entry const *entry = &header->files[file_index];
					char const *name = tag_file_index_get_name(header, entry->name_offset);

					match_assert(THIS_FILE, 1067, accelerator->file_count<header->tag_file_count);

					files[accelerator->file_count].checksum = tag_file_index_accelerator_checksum_name_and_group(entry->group_tag, name);
					files[accelerator->file_count].file_index = file_index;
					accelerator->file_count++;
				}

				qsort(files, accelerator->file_count, sizeof(tag_file_index_accelerated_file), (int (__cdecl *)(void const *, void const *))tag_file_index_accelerated_file_qsort_proc);
				accelerator->files = files;
				success = true;
			}
		}

		if (!success)
		{
			match_free(THIS_FILE, 1093, accelerator);
			accelerator = NULL;
		}
	}

	return accelerator;
}

void tag_file_index_accelerator_delete(tag_file_index_accelerator *accelerator)
{
	if (accelerator)
	{
		if (accelerator->files)
		{
			match_free(THIS_FILE, 1108, accelerator->files);
		}

		csmemset(accelerator, 0, sizeof(*accelerator));
		match_free(THIS_FILE, 1112, accelerator);
	}
}

static tag_file_index_entry *tag_file_index_accelerator_lookup_file(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name)
{
	tag_file_index_entry *result = NULL;
	unsigned long checksum = tag_file_index_accelerator_checksum_name_and_group(group_tag, name);
	tag_file_index_header const *header = accelerator->header;
	tag_file_index_accelerated_file const *files = accelerator->files;
	long first_index = 0;
	long last_index = accelerator->file_count;

	while (first_index != last_index)
	{
		long index = (last_index + first_index) >> 1;
		unsigned long file_checksum = files[index].checksum;

		if (checksum == file_checksum)
		{
			/* several files can have this checksum */
			while (index > 0 && files[index - 1].checksum == checksum)
			{
				index--;
			}

			while (index < accelerator->file_count && files[index].checksum == checksum)
			{
				tag_file_index_entry *entry = &header->files[files[index].file_index];
				char const *entry_name = tag_file_index_get_name(accelerator->header, entry->name_offset);

				if (entry->group_tag == group_tag && strcmp(name, entry_name) == 0)
				{
					result = entry;
					break;
				}
				else
				{
					index++;
				}
			}

			break;
		}
		else if (checksum < file_checksum)
		{
			last_index = index;
		}
		else
		{
			first_index = index + 1;
		}
	}

	return result;
}

char const *tag_file_index_accelerator_lookup_short_filename(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name)
{
	char const *short_name = NULL;
	tag_file_index_entry const *entry = tag_file_index_accelerator_lookup_file(accelerator, group_tag, name);

	if (entry)
	{
		short_name = tag_file_index_get_name(accelerator->header, entry->short_name_offset);
	}

	return short_name;
}

bool tag_file_index_accelerator_lookup_last_modification_date(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name, s_file_last_modification_date *date)
{
	bool success = false;
	tag_file_index_entry const *file = tag_file_index_accelerator_lookup_file(accelerator, group_tag, name);

	if (file)
	{
		*date = file->last_modification_date;
		success = true;
	}

	return success;
}

long tag_file_index_accelerator_lookup_version(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name)
{
	long version = NONE;
	tag_file_index_entry const *entry = tag_file_index_accelerator_lookup_file(accelerator, group_tag, name);

	if (entry)
	{
		version = entry->version;
	}

	return version;
}


static char const *tag_file_index_get_name(tag_file_index_header const *index, unsigned long name_offset)
{
	match_assert(THIS_FILE, 1200, name_offset<index->name_buffer_size);

	/* only what follows the directory of the tags */
	if (strstr(&index->name_buffer[name_offset], TAGS_DIRECTORY))
	{
		return strstr(&index->name_buffer[name_offset], TAGS_DIRECTORY) + sizeof(TAGS_DIRECTORY) - 1;
	}
	else
	{
		return &index->name_buffer[name_offset];
	}
}
