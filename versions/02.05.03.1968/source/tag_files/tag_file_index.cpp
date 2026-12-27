/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "memory/crc.h"
#include "memory/data_packets.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tag_file_index.cpp"

/* Every short name consists of two numbers with this many values. */
#define TAG_FILE_SHORT_NAME_RADIX 100

/* ---------- types */

struct tag_file_index_header
{
	unsigned long size;
	unsigned long version;
	unsigned long next_short_name_index;
	unsigned long target_system_hash;
	system_unique_identifier creator_tag;
};

struct tag_file_index_accelerated_file
{
	unsigned long checksum;
	tag_file_index_file const *file;
};

struct tag_file_index_accelerator
{
	void const *tag_file_index;
	long file_count;
	tag_file_index_accelerated_file *files;
};

/* ---------- prototypes */

static int __cdecl tag_file_index_build_qsort_proc(void const *a, void const *b);
static unsigned long tag_file_index_get_group_tag(file_reference const *reference);
static unsigned long build_target_system_identifier(char const *target_system_name);
static tag_file_index_header const *tag_file_index_verify(void const *tag_file_index);
static bool tag_file_index_group_matches(tag_group const *group, unsigned long group_tag);
static unsigned long tag_file_index_accelerator_checksum_name_and_group(unsigned long group_tag, char const *name);
static tag_file_index_file const *tag_file_index_accelerator_lookup_file(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name);
static int __cdecl tag_file_index_accelerated_file_qsort_proc(tag_file_index_accelerated_file const *a, tag_file_index_accelerated_file const *b);

/* ---------- globals */

static void const *global_tag_file_index = NULL;

static data_packet_field tag_file_index_file_packet_fields[] =
{
	{ __pack_char, sizeof(unsigned long) },
	{ __pack_char, sizeof(file_last_modification_date) },
	{ __pack_string, TAG_FILE_NAME_LENGTH },
	{ __pack_string, TAG_FILE_NAME_LENGTH },
	{ __pack_end }
};

static data_packet_definition tag_file_index_file_packet =
{
	"tag_file_index_file_packet",
	0,
	sizeof(tag_file_index_file),
	0,
	tag_file_index_file_packet_fields
};

/* ---------- public code */

void *tag_file_index_load(char const *path)
{
	void *tag_file_index = NULL;
	file_reference reference;

	file_reference_create_from_path(&reference, path, false);

	if (file_exists(&reference) && !file_read_only(&reference))
	{
		unsigned long size;
		tag_file_index_header *header = (tag_file_index_header *)file_read_into_memory(&reference, &size);

		if (header)
		{
			if (header->size == size && header->version == TAG_FILE_INDEX_VERSION)
			{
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
	}

	return tag_file_index;
}

bool tag_file_index_save(void const *tag_file_index, char const *path)
{
	tag_file_index_header const *header = tag_file_index_verify(tag_file_index);
	bool success = false;
	file_reference reference;

	file_reference_create_from_path(&reference, path, false);

	if (file_create(&reference))
	{
		unsigned long error_code = 0;

		if (file_open(&reference, FLAG(_permission_write_bit), &error_code))
		{
			if (file_write(&reference, header->size, tag_file_index))
			{
				success = true;
			}

			file_close(&reference);
		}
	}

	return success;
}

void *tag_file_index_build(void const *old_index, char const *target_system_name, char const *directory, bool verbose)
{
	void *tag_file_index;
	s_tag_file_index_builder default_index_builder;
	file_reference reference;
	find_file_data tag_file_find_data;

	default_index_builder.user_data = &tag_file_find_data;
	default_index_builder.next_proc = (tag_file_index_builder_next_proc)find_files_next;
	default_index_builder.update_existing_files = false;

	tag_file_get_file_reference(&reference, NONE, directory);
	find_files_start(&tag_file_find_data, FLAG(_find_files_recursive_bit), &reference);
	tag_file_index = tag_file_index_build_custom(old_index, target_system_name, &default_index_builder, verbose);
	find_files_end(&tag_file_find_data);

	return tag_file_index;
}

void *tag_file_index_build_custom(void const *old_index, char const *target_system_name, s_tag_file_index_builder *index_builder, bool verbose)
{
	void *new_index;
	tag_file_index_accelerator *accelerator;
	tag_file_index_file *files;
	byte *buffer;
	long old_file_count;
	long tag_file_count;

	match_assert(THIS_FILE, 174, index_builder);

	new_index = NULL;
	if (old_index)
	{
		accelerator = tag_file_index_accelerator_new(old_index);
	}
	else
	{
		accelerator = NULL;
	}

	files = (tag_file_index_file *)match_malloc(THIS_FILE, 179, MAXIMUM_TAG_FILES_PER_INDEX * sizeof(tag_file_index_file));
	buffer = (byte *)match_malloc(THIS_FILE, 181, MAXIMUM_TAG_FILES_PER_INDEX * sizeof(tag_file_index_file));
	old_file_count = 0;
	tag_file_count = 0;

	if (files && (!old_index || accelerator) && buffer)
	{
		unsigned long next_short_name_index = 0;
		tag_file_index_header *header;
		long size;
		short file_index;

		if (old_index)
		{
			next_short_name_index = tag_file_index_verify(old_index)->next_short_name_index;
		}

		{
			char message_buffer[512];

			_snprintf(message_buffer, sizeof(message_buffer) - 1, "building index file for %s%s...", target_system_name, !old_index ? " from scratch" : " from old index file");
			message_buffer[sizeof(message_buffer) - 1] = '\0';
			progress_new(message_buffer);
		}

		progress_update(0, 3);

		if (index_builder->update_existing_files)
		{
			tag_file_index_header const *old_header = tag_file_index_verify(old_index);
			unsigned long offset = sizeof(tag_file_index_header);

			while (offset < old_header->size)
			{
				short encoded_size;

				if (data_packet_decode(&tag_file_index_file_packet, (byte *)old_header + offset, (short)MIN((long)(old_header->size - offset), SHRT_MAX), &files[tag_file_count], NULL, &encoded_size))
				{
					tag_file_count++;
					offset += encoded_size;
				}
				else
				{
					match_halt(THIS_FILE, 235);
				}
			}

			old_file_count = tag_file_count;
		}

		{
			file_reference tag_file_reference;
			file_last_modification_date file_date;
			char full_name_buffer[MAXIMUM_FILENAME_LENGTH + 1];

			while (index_builder->next_proc(index_builder->user_data, &tag_file_reference, &file_date))
			{
				char *name;
				unsigned long group_tag;

				file_reference_get_name(&tag_file_reference, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), full_name_buffer);
				csstrlwr(full_name_buffer);
				name = strchr(full_name_buffer, '\\');
				if (!name)
				{
					name = full_name_buffer;
				}
				else
				{
					name++;
				}

				group_tag = tag_file_index_get_group_tag(&tag_file_reference);

				if (group_tag != NONE)
				{
					tag_file_index_file *file = &files[tag_file_count];
					bool add_file = !index_builder->update_existing_files;
					char const *old_short_name = NULL;

					match_assert(THIS_FILE, 285, tag_file_count<MAXIMUM_TAG_FILES_PER_INDEX);

					csmemset(file, 0, sizeof(*file));

					if (old_index)
					{
						old_short_name = tag_file_index_accelerator_lookup_short_filename(accelerator, group_tag, name);
					}

					if (old_short_name)
					{
						if (add_file)
						{
							strcpy(file->short_name, old_short_name);
						}
						else
						{
							tag_file_index_file key_file;
							tag_file_index_file *old_file;

							key_file.group_tag = group_tag;
							strcpy(key_file.name, name);
							old_file = (tag_file_index_file *)bsearch(&key_file, files, old_file_count, sizeof(tag_file_index_file), tag_file_index_build_qsort_proc);
							match_assert(THIS_FILE, 308, old_file);
							csmemcpy(&old_file->last_modification_date, &file_date, sizeof(file_date));
						}
					}
					else
					{
						unsigned long short_name_index = next_short_name_index++;

						sprintf(file->short_name, "%03d\\%03d", short_name_index / TAG_FILE_SHORT_NAME_RADIX, short_name_index % TAG_FILE_SHORT_NAME_RADIX);
						add_file = true;
					}

					if (add_file)
					{
						strncpy(file->name, name, TAG_FILE_NAME_LENGTH);
						csmemcpy(&file->last_modification_date, &file_date, sizeof(file_date));
						file->group_tag = group_tag;
						tag_file_count++;
					}
				}
			}
		}

		progress_update(1, 3);
		qsort(files, tag_file_count, sizeof(tag_file_index_file), tag_file_index_build_qsort_proc);

		size = sizeof(tag_file_index_header);
		for (file_index = 0; file_index < tag_file_count; file_index++)
		{
			short encoded_size;

			if (data_packet_encode(&tag_file_index_file_packet, 0, &files[file_index], buffer + size, &encoded_size, (short)MIN((long)(MAXIMUM_TAG_FILES_PER_INDEX * sizeof(tag_file_index_file)) - size, SHRT_MAX)))
			{
				size += encoded_size;
			}
			else
			{
				match_halt(THIS_FILE, 362);
			}
		}

		header = (tag_file_index_header *)buffer;
		csmemset(header, 0, sizeof(*header));
		header->size = size;
		header->version = TAG_FILE_INDEX_VERSION;
		header->next_short_name_index = next_short_name_index;
		header->target_system_hash = build_target_system_identifier(target_system_name);
		system_unique_identifier_get(&header->creator_tag);

		new_index = debug_realloc(buffer, size, 0, THIS_FILE, 378, NULL, NULL, NULL);
		if (new_index)
		{
			buffer = NULL;
		}

		progress_update(3, 3);
		progress_done();
	}

	if (accelerator)
	{
		tag_file_index_accelerator_delete(accelerator);
	}

	if (files)
	{
		match_free(THIS_FILE, 387, files);
	}

	if (!new_index && buffer)
	{
		match_free(THIS_FILE, 388, buffer);
	}

	tag_files_flush();

	return new_index;
}

void tag_file_index_free(void const *tag_file_index)
{
	tag_file_index_verify(tag_file_index);
	match_free(THIS_FILE, 399, (void *)tag_file_index);
}

long tag_file_index_size(void const *tag_file_index)
{
	tag_file_index_header const *header = tag_file_index_verify(tag_file_index);

	return header ? header->size : NONE;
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

void tag_file_index_iterator_new(tag_file_index_iterator *iterator, void const *tag_file_index, unsigned long key_group_tag, char const *key_name, bool match_path_prefix)
{
	match_assert(THIS_FILE, 436, key_group_tag==NONE || tag_group_get(key_group_tag));
	match_assert(THIS_FILE, 437, !key_name || strlen(key_name)<=TAG_FILE_NAME_LENGTH);

	tag_file_index_verify(tag_file_index);
	iterator->index = tag_file_index;
	iterator->offset = sizeof(tag_file_index_header);
	iterator->group = tag_group_get(key_group_tag);
	iterator->key_name = key_name;
	iterator->match_path_prefix = match_path_prefix;
}

bool tag_file_index_iterator_next(tag_file_index_iterator *iterator, tag_file_index_file *file)
{
	tag_file_index_header const *header = tag_file_index_verify(iterator->index);
	bool found = false;
	bool success = false;
	short encoded_size;

	while (data_packet_decode(&tag_file_index_file_packet, (byte *)header + iterator->offset, (short)MIN(header->size - iterator->offset, SHRT_MAX), file, NULL, &encoded_size))
	{
		iterator->offset += encoded_size;

		if (!iterator->group || tag_file_index_group_matches(iterator->group, file->group_tag))
		{
			if (!iterator->key_name)
			{
				found = true;
			}
			else if (iterator->match_path_prefix)
			{
				found = csstrnicmp(iterator->key_name, file->name, strlen(iterator->key_name)) == 0;
			}
			else
			{
				char const *name = strrchr(file->name, '\\');

				if (!name)
				{
					name = file->name;
				}
				else
				{
					name++;
				}

				found = csstricmp(iterator->key_name, name) == 0;
			}
		}

		success = true;
		if (found)
		{
			break;
		}
		success = false;
	}

	return success;
}

bool tag_file_indices_creator_tags_equal(void const *index0, void const *index1)
{
	tag_file_index_header const *header0 = tag_file_index_verify(index0);
	tag_file_index_header const *header1 = tag_file_index_verify(index1);

	return system_unique_identifiers_equal(&header1->creator_tag, &header0->creator_tag);
}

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

	if (old_index)
	{
		tag_file_index_iterator_new(&difference->old_iterator, old_index, NONE, NULL, false);
	}
}

/* Both indices are sorted, so that one pass over them finds the files that are new or have changed. */
bool tag_file_indices_difference_next(tag_file_indices_difference *difference, tag_file_index_file *file)
{
	bool different = false;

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
				if (file_compare_last_modification_dates(&difference->old_file.last_modification_date, &file->last_modification_date) != 0)
				{
					different = true;
				}
			}
			else
			{
				match_assert(THIS_FILE, 645, sort_order<0);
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

/* ---------- private code */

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

static unsigned long tag_file_index_get_group_tag(file_reference const *reference)
{
	char extension[MAXIMUM_FILENAME_LENGTH + 1];

	file_reference_get_name(reference, FLAG(_name_extension_bit), extension);
	csstrlwr(extension);

	return group_name_to_group_tag(extension);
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

	match_assert(THIS_FILE, 672, header);

	if (header->version == TAG_FILE_INDEX_VERSION)
	{
		valid = true;
	}

	return valid ? header : NULL;
}

/* A file also belongs to the groups that its group is derived from. */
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

tag_file_index_accelerator *tag_file_index_accelerator_new(void const *tag_file_index)
{
	tag_file_index_accelerator *accelerator = (tag_file_index_accelerator *)match_malloc(THIS_FILE, 707, sizeof(tag_file_index_accelerator));

	if (accelerator)
	{
		bool success = false;

		tag_file_index_verify(tag_file_index);
		csmemset(accelerator, 0, sizeof(*accelerator));
		accelerator->tag_file_index = tag_file_index;
		accelerator->files = (tag_file_index_accelerated_file *)match_malloc(THIS_FILE, 719, MAXIMUM_TAG_FILES_PER_INDEX * sizeof(tag_file_index_accelerated_file));

		if (accelerator->files)
		{
			tag_file_index_iterator iterator;
			tag_file_index_file file;
			tag_file_index_file const *encoded_file;

			tag_file_index_iterator_new(&iterator, tag_file_index, NONE, NULL, false);
			encoded_file = (tag_file_index_file const *)((byte const *)tag_file_index + sizeof(tag_file_index_header));

			while (tag_file_index_iterator_next(&iterator, &file))
			{
				match_assert(THIS_FILE, 734, accelerator->file_count<MAXIMUM_TAG_FILES_PER_INDEX);

				accelerator->files[accelerator->file_count].checksum = tag_file_index_accelerator_checksum_name_and_group(file.group_tag, file.name);
				accelerator->files[accelerator->file_count].file = encoded_file;
				accelerator->file_count++;
				encoded_file = (tag_file_index_file const *)((byte const *)iterator.index + iterator.offset);
			}

			accelerator->files = (tag_file_index_accelerated_file *)debug_realloc(accelerator->files, accelerator->file_count * sizeof(tag_file_index_accelerated_file), 0, THIS_FILE, 747, NULL, NULL, NULL);
			if (accelerator->files)
			{
				qsort(accelerator->files, accelerator->file_count, sizeof(tag_file_index_accelerated_file), (int (__cdecl *)(void const *, void const *))tag_file_index_accelerated_file_qsort_proc);
				success = true;
			}
		}

		if (!success)
		{
			match_free(THIS_FILE, 773, accelerator);
			accelerator = NULL;
		}
	}

	return accelerator;
}

void tag_file_index_accelerator_delete(tag_file_index_accelerator *accelerator)
{
	match_free(THIS_FILE, 784, accelerator->files);
	csmemset(accelerator, 0, sizeof(*accelerator));
	match_free(THIS_FILE, 786, accelerator);
}

static unsigned long tag_file_index_accelerator_checksum_name_and_group(unsigned long group_tag, char const *name)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, name, strlen(name));
	crc_checksum_buffer(&checksum, &group_tag, sizeof(group_tag));

	return checksum;
}

static tag_file_index_file const *tag_file_index_accelerator_lookup_file(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name)
{
	tag_file_index_file const *result = NULL;
	unsigned long checksum = tag_file_index_accelerator_checksum_name_and_group(group_tag, name);
	tag_file_index_accelerated_file const *files = accelerator->files;
	long first_index = 0;
	long last_index = accelerator->file_count;

	while (first_index != last_index)
	{
		long index = (first_index + last_index) >> 1;

		if (checksum == files[index].checksum)
		{
			while (index > 0 && files[index - 1].checksum == checksum)
			{
				index--;
			}

			for (; index < accelerator->file_count && files[index].checksum == checksum; index++)
			{
				tag_file_index_file const *file = files[index].file;

				if (file->group_tag == group_tag && strcmp(file->name, name) == 0)
				{
					result = file;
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
	tag_file_index_file const *file = tag_file_index_accelerator_lookup_file(accelerator, group_tag, name);

	if (file)
	{
		short_name = file->name + strlen(file->name) + 1;
	}

	return short_name;
}

bool tag_file_index_accelerator_lookup_last_modification_date(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name, file_last_modification_date *date)
{
	bool success = false;
	tag_file_index_file const *file = tag_file_index_accelerator_lookup_file(accelerator, group_tag, name);

	if (file)
	{
		*date = file->last_modification_date;
		success = true;
	}

	return success;
}

static int __cdecl tag_file_index_accelerated_file_qsort_proc(tag_file_index_accelerated_file const *a, tag_file_index_accelerated_file const *b)
{
	return a->checksum == b->checksum ? 0 : (a->checksum > b->checksum ? 1 : -1);
}
