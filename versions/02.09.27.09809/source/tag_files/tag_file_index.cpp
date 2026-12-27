/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "memory/crc.h"
#include "memory/persist.h"
#include "memory/wrapped_arrays.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#ifdef TAG_BUILD
#include "tag_files/tag_files_sync_host_target.h"
#endif
#include "tag_files/tag_groups.h"
#include "toolbox/simple_persist_streams.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_file_index.cpp"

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
	char *name_buffer;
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
static unsigned long tag_file_index_get_group_tag(s_file_reference const *reference);
static unsigned long build_target_system_identifier(char const *target_system_name);
static bool tag_file_index_header_valid(tag_file_index_header const *header);
static tag_file_index_header const *tag_file_index_verify(void const *tag_file_index);
static char const *tag_file_index_get_name(tag_file_index_header const *index, unsigned long name_offset);
static bool tag_file_index_group_matches(tag_group const *group, unsigned long group_tag);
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
	void *tag_file_index = NULL;
	unsigned long index_size;

	if (persist_stream->get_total_size(&index_size) && index_size >= sizeof(tag_file_index_header))
	{
		tag_file_index_header *header = (tag_file_index_header *)match_malloc(THIS_FILE, 115, index_size);

		if (header)
		{
			if (persist_stream->read(header, index_size))
			{
				if (header->size <= index_size &&
					header->version == TAG_FILE_INDEX_VERSION &&
					header->files_offset <= header->size &&
					header->files_size == header->tag_file_count * sizeof(tag_file_index_entry) &&
					header->files_offset + header->files_size <= header->size &&
					header->name_buffer_offset <= header->size &&
					header->name_buffer_offset + header->name_buffer_size <= header->size)
				{
					header->files = (tag_file_index_entry *)((byte *)header + header->files_offset);
					header->name_buffer = (char *)header + header->name_buffer_offset;
					tag_file_index = header;
				}
				else
				{
					error(_error_silent, "tag file index looked corrupted");
				}
			}
			else
			{
				error(_error_silent, "tag file index couldn't be read into memory");
			}

			if (!tag_file_index)
			{
				match_free(THIS_FILE, 147, header);
			}
		}
		else
		{
			error(_error_silent, "tag file index couldn't be allocated");
		}
	}

	return tag_file_index;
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
	match_assert(THIS_FILE, 232, index_builder);

	if (index_builder->new_proc)
	{
		index_builder->new_proc(index_builder->user_data);
	}

	void *result = NULL;
	tag_file_index_accelerator *accelerator = old_index ? tag_file_index_accelerator_new(old_index) : NULL;
	tag_file_index_file *files = (tag_file_index_file *)match_malloc(THIS_FILE, 242, k_maximum_tag_files_per_index * sizeof(tag_file_index_file));
	long old_file_count = 0;
	long tag_file_count = 0;
	unsigned long name_buffer_size = 0;

	if (files)
	{
		if (!old_index || accelerator)
		{
			unsigned long next_short_name_index = 0;

			if (old_index)
			{
				next_short_name_index = tag_file_index_verify(old_index)->next_short_name_index;
			}

			{
				char message_buffer[512];

				csnzprintf(message_buffer, sizeof(message_buffer), "building index file for %s%s...", target_system_name, !old_index ? " from scratch" : " from old index file");
				progress_new(message_buffer);
			}
			progress_update(0, 3);

			if (index_builder->update_existing_files && old_index)
			{
				tag_file_index_iterator old_index_iterator;

				old_file_count = tag_file_index_verify(old_index)->tag_file_count;
				tag_file_index_iterator_new(&old_index_iterator, old_index, NONE, NULL, false);

				while (tag_file_index_iterator_next(&old_index_iterator, &files[tag_file_count]))
				{
					name_buffer_size += strlen(files[tag_file_count].short_name) + 1;
					name_buffer_size += strlen(files[tag_file_count].name) + 1;
					tag_file_count++;
				}
			}

			{
				s_file_reference file;
				s_file_last_modification_date file_date;

				while (index_builder->next_proc(index_builder->user_data, &file, &file_date))
				{
					char full_name_buffer[k_maximum_filename_length];
					char *name;
					unsigned long group_tag;

					file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), full_name_buffer);
					csstrnlwr(full_name_buffer, sizeof(full_name_buffer));

					/* the names in the index do not contain the directory of the tags */
					name = strchr(full_name_buffer, '\\');
					if (!name)
					{
						name = full_name_buffer;
					}
					else
					{
						name++;
					}

					group_tag = tag_file_index_get_group_tag(&file);
					if (group_tag != NONE)
					{
						bool new_file = !index_builder->update_existing_files;
						tag_file_index_file *file = &files[tag_file_count];
						tag_file_index_entry const *old_entry = NULL;

						match_assert(THIS_FILE, 338, tag_file_count<k_maximum_tag_files_per_index);

						csmemset(file, 0, sizeof(*file));
						file->cache_file_block_index = NONE;

						if (old_index)
						{
							old_entry = tag_file_index_accelerator_lookup_file(accelerator, group_tag, name);
						}

						if (old_entry)
						{
							if (new_file)
							{
								csstrnzcpy(file->short_name, tag_file_index_get_name(accelerator->header, old_entry->short_name_offset), sizeof(file->short_name));
								file->cache_file_block_index = old_entry->version;
							}
							else
							{
								tag_file_index_file key_file;
								tag_file_index_file *old_file;

								key_file.group_tag = group_tag;
								csstrnzcpy(key_file.name, name, sizeof(key_file.name));
								old_file = (tag_file_index_file *)bsearch(&key_file, files, old_file_count, sizeof(tag_file_index_file), tag_file_index_build_qsort_proc);
								match_assert(THIS_FILE, 364, old_file);
								old_file->last_modification_date = file_date;
							}
						}
						else
						{
							unsigned long short_name_index = next_short_name_index++;

							csnzprintf(file->short_name, sizeof(file->short_name), "%03d\\%02d", short_name_index / TAG_FILE_SHORT_NAME_RADIX, short_name_index % TAG_FILE_SHORT_NAME_RADIX);
							new_file = true;
						}

						if (new_file)
						{
							csstrnzcpy(file->name, name, sizeof(file->name));
							file->last_modification_date = file_date;
							file->group_tag = group_tag;
							name_buffer_size += strlen(file->short_name) + 1;
							name_buffer_size += strlen(file->name) + 1;
							tag_file_count++;
						}
					}
				}
			}

			progress_update(1, tag_file_count + 3);
			qsort(files, tag_file_count, sizeof(tag_file_index_file), tag_file_index_build_qsort_proc);

			unsigned long files_size = tag_file_count * sizeof(tag_file_index_entry);
			tag_file_index_header *header = (tag_file_index_header *)match_malloc(THIS_FILE, 407, sizeof(tag_file_index_header) + files_size + name_buffer_size);

			if (header)
			{
				csmemset(header, 0, sizeof(*header));
				header->size = sizeof(tag_file_index_header) + files_size + name_buffer_size;
				header->version = TAG_FILE_INDEX_VERSION;
				header->next_short_name_index = next_short_name_index;
				header->target_system_hash = build_target_system_identifier(target_system_name);
				system_unique_identifier_get(&header->creator_tag);
				header->tag_file_count = tag_file_count;
				header->files_offset = sizeof(tag_file_index_header);
				header->files_size = files_size;
				header->files = (tag_file_index_entry *)((byte *)header + header->files_offset);
				header->name_buffer_offset = sizeof(tag_file_index_header) + files_size;
				header->name_buffer_size = name_buffer_size;
				header->name_buffer = (char *)header + header->name_buffer_offset;

				c_wrapped_array<tag_file_index_entry> compressed_tag_entries(header->files, tag_file_count);
				char *name_buffer = header->name_buffer;
				unsigned long next_name_buffer_offset = 0;

				for (long file_index = 0; file_index < tag_file_count; file_index++)
				{
					tag_file_index_file const *file = &files[file_index];
					tag_file_index_entry *entry = &compressed_tag_entries[file_index];
					unsigned long tag_name_buffer_size;
					unsigned long short_name_buffer_size;

					entry->group_tag = file->group_tag;
					entry->last_modification_date = file->last_modification_date;
					entry->version = file->cache_file_block_index;
					entry->name_offset = next_name_buffer_offset;

					tag_name_buffer_size = strlen(file->name) + 1;
					match_assert(THIS_FILE, 445, next_name_buffer_offset+tag_name_buffer_size<=name_buffer_size);
					csstrnzcpy(name_buffer + next_name_buffer_offset, file->name, tag_name_buffer_size);
					next_name_buffer_offset += tag_name_buffer_size;

					entry->short_name_offset = next_name_buffer_offset;
					short_name_buffer_size = strlen(file->short_name) + 1;
					match_assert(THIS_FILE, 451, next_name_buffer_offset+short_name_buffer_size<=name_buffer_size);
					csstrnzcpy(name_buffer + next_name_buffer_offset, file->short_name, short_name_buffer_size);
					next_name_buffer_offset += short_name_buffer_size;

					if (file_compare_last_modification_dates(&entry->last_modification_date, &k_unknown_last_modification_date) == 0)
					{
						s_file_reference tag_file_reference;

						tag_file_get_file_reference(&tag_file_reference, file->group_tag, file->name);
						file_get_last_modification_date(&tag_file_reference, &entry->last_modification_date);
					}

					progress_update(file_index + 1, tag_file_count + 3);
				}

				match_assert(THIS_FILE, 465, next_name_buffer_offset==name_buffer_size);
				result = header;
			}

			progress_update(tag_file_count + 3, tag_file_count + 3);
			progress_done();
		}
	}

	if (accelerator)
	{
		tag_file_index_accelerator_delete(accelerator);
	}

	if (files)
	{
		match_free(THIS_FILE, 492, files);
	}

	tag_files_flush();

	return result;
}

void *tag_file_index_build(void const *old_index, char const *target_system_name, char const *directory, bool verbose)
{
	void *tag_file_index;
	s_tag_file_index_builder default_index_builder;
	s_file_reference reference;
	s_find_file_data tag_file_find_data;

	default_index_builder.user_data = &tag_file_find_data;
	default_index_builder.next_proc = (tag_file_index_builder_next_proc)find_files_next;
	default_index_builder.new_proc = NULL;
	default_index_builder.update_existing_files = false;

	tag_file_get_file_reference(&reference, NONE, directory);
	find_files_start(&tag_file_find_data, FLAG(_find_files_recursive_bit), &reference);
	tag_file_index = tag_file_index_build_custom(old_index, target_system_name, &default_index_builder, verbose);
	find_files_end(&tag_file_find_data);

	return tag_file_index;
}

void tag_file_index_free(void const *tag_file_index)
{
	tag_file_index_verify(tag_file_index);
	match_free(THIS_FILE, 503, (void *)tag_file_index);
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

static unsigned long tag_file_index_get_group_tag(s_file_reference const *reference)
{
	char extension[k_maximum_filename_length];

	file_reference_get_name(reference, FLAG(_name_extension_bit), extension);
	csstrnlwr(extension, sizeof(extension));

	return group_name_to_group_tag(extension);
}

void tag_file_index_file_invalidate(tag_file_index_file *in_out_entry)
{
	match_assert(THIS_FILE, 527, in_out_entry);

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
	tag_file_index_header const *index_header = tag_file_index_verify(tag_file_index);
	bool success = false;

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
	match_assert(THIS_FILE, 590, key_group_tag==NONE || tag_group_get(key_group_tag));
	match_assert(THIS_FILE, 591, !key_name || strlen(key_name)<k_tag_file_name_length);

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
	bool success = false;
	bool found = false;

	do
	{
		tag_file_index_entry const *entry;

		if (!IN_RANGE(iterator->next_file_index, 0, header->tag_file_count - 1))
		{
			success = false;
			break;
		}

		entry = &header->files[iterator->next_file_index];
		iterator->file_index = iterator->next_file_index++;

		if (!iterator->group || tag_file_index_group_matches(iterator->group, entry->group_tag))
		{
			char const *name;

			match_vassert(THIS_FILE, 651, entry->name_offset<=header->name_buffer_size, "tag file index looks corrupt");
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

				if (!filename)
				{
					filename = name;
				}
				else
				{
					filename++;
				}
				found = csstricmp(iterator->key_name, filename) == 0;
			}

			if (found)
			{
				char const *short_name;

				match_vassert(THIS_FILE, 672, entry->short_name_offset<=header->name_buffer_size, "tag file index looks corrupt");
				short_name = tag_file_index_get_name(header, entry->short_name_offset);

				file->group_tag = entry->group_tag;
				file->last_modification_date = entry->last_modification_date;
				file->cache_file_block_index = entry->version;
				csstrnzcpy(file->name, name, sizeof(file->name));
				csstrnzcpy(file->short_name, short_name, sizeof(file->short_name));
			}
		}

		success = true;
	} while (!found);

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
		tag_file_index_header target_header;
		unsigned long size_read;

		if (target->read_file(file_name, index_offset, &target_header, sizeof(target_header), &size_read) &&
			tag_file_index_header_valid(&target_header))
		{
			matches = system_unique_identifiers_equal(&target_header.creator_tag, &header->creator_tag);
		}
	}

	return matches;
}

#endif

bool tag_file_indices_target_systems_equal(void const *tag_file_index, char const *target_system_name)
{
	tag_file_index_header const *header = tag_file_index_verify(tag_file_index);
	unsigned long target_system_hash = build_target_system_identifier(target_system_name);

	bool equal;

	if (header->target_system_hash && target_system_hash)
	{
		equal = header->target_system_hash == target_system_hash;
	}
	else
	{
		equal = true;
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

	difference->found_in_old_index = false;

	while (!different && tag_file_index_iterator_next(&difference->new_iterator, file))
	{
		if (difference->old_index)
		{
			int sort_order = -1;

			do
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
			} while (sort_order > 0);

			if (sort_order == 0)
			{
				bool changed = different;

				if (file_compare_last_modification_dates(&difference->old_file.last_modification_date, &file->last_modification_date) != 0 ||
					difference->old_file.cache_file_block_index != file->cache_file_block_index ||
					file_compare_last_modification_dates(&difference->old_file.last_modification_date, &k_unknown_last_modification_date) == 0)
				{
					different = changed = true;
				}
				else if (difference->forced_group_tags && difference->forced_group_tag_count > 0)
				{
					unsigned long const *forced_group_tags_end = difference->forced_group_tags + difference->forced_group_tag_count;

					different = changed = std::find(difference->forced_group_tags, forced_group_tags_end, difference->old_file.group_tag) != forced_group_tags_end;
				}

				if (changed)
				{
					difference->found_in_old_index = true;
				}
			}
			else
			{
				match_assert(THIS_FILE, 875, sort_order<0);
				different = true;
			}
		}
		else
		{
			different = true;
		}
	}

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

	match_assert(THIS_FILE, 902, header);

	if (tag_file_index_header_valid(header))
	{
		valid = true;
	}

	return valid ? header : NULL;
}

static bool tag_file_index_header_valid(tag_file_index_header const *header)
{
	match_assert(THIS_FILE, 914, header);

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
	tag_file_index_accelerator *accelerator = (tag_file_index_accelerator *)match_malloc(THIS_FILE, 944, sizeof(tag_file_index_accelerator));

	if (accelerator)
	{
		bool success = true;
		tag_file_index_header const *header = tag_file_index_verify(tag_file_index);

		csmemset(accelerator, 0, sizeof(*accelerator));
		accelerator->header = header;

		if (header->tag_file_count)
		{
			tag_file_index_accelerated_file *files = (tag_file_index_accelerated_file *)match_malloc(THIS_FILE, 963, header->tag_file_count * sizeof(tag_file_index_accelerated_file));

			if (files)
			{
				for (long file_index = 0; file_index < header->tag_file_count; file_index++)
				{
					tag_file_index_entry const *entry = &header->files[file_index];
					char const *name = tag_file_index_get_name(header, entry->name_offset);

					match_assert(THIS_FILE, 973, accelerator->file_count<header->tag_file_count);

					files[accelerator->file_count].checksum = tag_file_index_accelerator_checksum_name_and_group(entry->group_tag, name);
					files[accelerator->file_count].file_index = file_index;
					accelerator->file_count++;
				}

				qsort(files, accelerator->file_count, sizeof(tag_file_index_accelerated_file), (int (__cdecl *)(void const *, void const *))tag_file_index_accelerated_file_qsort_proc);
				accelerator->files = files;
			}
			else
			{
				success = false;
			}
		}

		if (!success)
		{
			match_free(THIS_FILE, 999, accelerator);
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
			match_free(THIS_FILE, 1014, accelerator->files);
		}

		csmemset(accelerator, 0, sizeof(*accelerator));
		match_free(THIS_FILE, 1018, accelerator);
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
		long index = (first_index + last_index) >> 1;

		if (checksum == files[index].checksum)
		{
			/* several files can have this checksum */
			while (index > 0 && files[index - 1].checksum == checksum)
			{
				index--;
			}

			for (; index < accelerator->file_count && files[index].checksum == checksum; index++)
			{
				tag_file_index_entry *entry = &header->files[files[index].file_index];
				char const *entry_name = tag_file_index_get_name(accelerator->header, entry->name_offset);

				if (entry->group_tag == group_tag && strcmp(name, entry_name) == 0)
				{
					result = entry;
					break;
				}
			}

			break;
		}
		else if (checksum < files[index].checksum)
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

static bool tag_file_index_group_matches(tag_group const *group, unsigned long group_tag)
{
	short child_index;

	if (group_tag == group->group_tag)
	{
		return true;
	}

	for (child_index = 0; child_index < group->child_count; child_index++)
	{
		if (group_tag == group->child_tags[child_index])
		{
			return true;
		}
	}

	return false;
}

static char const *tag_file_index_get_name(tag_file_index_header const *index, unsigned long name_offset)
{
	match_assert(THIS_FILE, 1106, name_offset<index->name_buffer_size);

	return &index->name_buffer[name_offset];
}
