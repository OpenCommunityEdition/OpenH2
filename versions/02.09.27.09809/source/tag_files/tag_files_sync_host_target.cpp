/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "cseries/runtime_platform.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "shell/shell_xbox.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_cache_builder.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_file_system.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync_host_target.h"
#include "tag_files/tag_groups.h"
#include "tool/xsync.h"
#include "toolbox/simple_persist_streams.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_files_sync_host_target.cpp"

#define TAG_FILE_INDEX_NAME "tag_file_index_3.dat"
#define BACKUP_TAG_FILE_INDEX_NAME "backup_tag_file_index_3.dat"

/* ---------- types */

/* The names of the types and functions of this file are inferred. */

struct s_target_file_entry
{
	unsigned long target_offset;
	unsigned long temp_file_offset;
	unsigned long buffer_size;
};

struct s_target_file_copy
{
	char local_path[256];
	c_static_string<256> remote_path;
	bool only_if_modified;
};

/* ---------- prototypes */

bool sync_copy_files(c_sync_target *target, s_xbox_sync_file const *files, long file_count, bool show_progress, long progress_base, long progress_total);
bool sync_copy_miscellaneous_files(c_sync_target *target, char const *target_directory, s_xbox_sync_file const *extra_copy_parameters, long extra_copy_count);
bool tag_file_system_save(c_persist_stream *persist_stream, void const *tag_file_index, c_tag_file_cache_builder const *cache_builder);

/* ---------- globals */

static char const *g_tag_cache_file_name = "maps\\tag_cache.map";

/* ---------- code */

/* Keeps on this computer what is written for the target, until all of it is copied at once. */
class c_cached_sync_target : public c_sync_target
{
public:
	c_cached_sync_target(c_sync_target *target, s_file_reference const *temp_directory, char const *cache_file_name, unsigned long flags) :
		m_target(target),
		m_cache_file_name(cache_file_name),
		m_temp_stream(temp_directory, "hugh_jass_temp_file.splat", FLAG(_permission_read_bit) | FLAG(_permission_write_bit) | 0x60),
		m_max_temp_file_entry_size(0),
		m_direct(TEST_BIT(flags, _tag_files_sync_custom_bit))
	{
		file_reference_create(&m_temp_file, NONE);
		file_reference_copy(&m_temp_file, temp_directory);
	}

	virtual bool copy_file_from(char const *remote_path, char const *local_path)
	{
		return m_target->copy_file_from(remote_path, local_path);
	}

	virtual bool copy_directory_to(char const *local_path, char const *remote_path, bool recursive, bool only_if_modified)
	{
		match_vassert(THIS_FILE, 86, false, "cached target file system does not support directory copying");

		return false;
	}

	virtual bool delete_file(char const *remote_path)
	{
		return m_target->delete_file(remote_path);
	}

	virtual bool rename_file(char const *old_remote_path, char const *new_remote_path)
	{
		return m_target->rename_file(old_remote_path, new_remote_path);
	}

	virtual bool file_exists(char const *remote_path)
	{
		return m_target->file_exists(remote_path);
	}

	virtual bool create_file(char const *remote_path, unsigned long size, bool overwrite, bool always_set_size)
	{
		return m_target->create_file(remote_path, size, overwrite, always_set_size);
	}

	virtual bool read_file(char const *remote_path, unsigned long offset, void *buffer, unsigned long size, unsigned long *out_size_read)
	{
		return m_target->read_file(remote_path, offset, buffer, size, out_size_read);
	}

	virtual bool write_file(char const *remote_path, unsigned long offset, void const *buffer, unsigned long size)
	{
		bool success = false;

		if (!m_direct)
		{
			if (m_cache_file_name.is_equal(remote_path))
			{
				unsigned long temp_file_offset;

				if (m_temp_stream.get_position(&temp_file_offset) && m_temp_stream.write(buffer, size))
				{
					s_target_file_entry *entry = m_file_entries.get_new_element();

					entry->target_offset = offset;
					entry->buffer_size = size;
					entry->temp_file_offset = temp_file_offset;
					m_max_temp_file_entry_size = MAX(m_max_temp_file_entry_size, size);
					success = true;
				}
			}
		}
		else
		{
			success = m_target->write_file(remote_path, offset, buffer, size);
		}

		return success;
	}
	virtual bool copy_file_to(char const *local_path, char const *remote_path, bool only_if_modified)
	{
		bool success = false;

		if (!m_direct)
		{
			s_file_reference source;
			s_file_reference destination;

			file_reference_create_from_path(&source, local_path, false);
			file_reference_copy(&destination, &m_temp_file);
			file_reference_set_name(&destination, tag_name_strip_path(local_path));
			if (file_copy_to(&source, &destination, true))
			{
				s_target_file_copy *file_copy = m_file_copies.get_new_element();

				file_reference_get_fullpath(&destination, file_copy->local_path);
				file_copy->remote_path.set(remote_path);
				file_copy->only_if_modified = only_if_modified;
				success = true;
			}
		}
		else
		{
			success = m_target->copy_file_to(local_path, remote_path, only_if_modified);
		}

		return success;
	}
	bool commit()
	{
		bool success = true;

		if (m_file_entries.size() > 0)
		{
			progress_new("commiting cache data");

			void *buffer = debug_malloc(m_max_temp_file_entry_size, false, THIS_FILE, 170, NULL, NULL, 0);
			c_stop_watch stop_watch;
			long entry_count = m_file_entries.size();

			for (long entry_index = 0; entry_index < entry_count; entry_index++)
			{
				progress_update(entry_index, entry_count);

				s_target_file_entry const *target_file_entry = m_file_entries.get_element(entry_index);

				match_assert(THIS_FILE, 176, m_max_temp_file_entry_size>=target_file_entry->buffer_size);

				if (!m_temp_stream.set_position(target_file_entry->temp_file_offset) ||
					!m_temp_stream.read(buffer, target_file_entry->buffer_size) ||
					!m_target->write_file(m_cache_file_name.get_string(), target_file_entry->target_offset, buffer, target_file_entry->buffer_size))
				{
					success = false;
				}
			}

			debug_free(buffer, THIS_FILE, 190);
			progress_done();
		}

		progress_new("copying cached tags");

		long copy_count = m_file_copies.size();

		for (long copy_index = 0; copy_index < copy_count; copy_index++)
		{
			progress_update(copy_index, copy_count);

			s_target_file_copy const *file_copy = m_file_copies.get_element(copy_index);

			success &= m_target->copy_file_to(file_copy->local_path, file_copy->remote_path.get_string(), file_copy->only_if_modified);
		}

		progress_done();

		return success;
	}

	void delete_temporary_files()
	{
		printf("cleaning up temp files... ");

		long copy_count = m_file_copies.size();

		for (long copy_index = 0; copy_index < copy_count; copy_index++)
		{
			s_file_reference file;

			s_target_file_copy const *file_copy = m_file_copies.get_element(copy_index);

			file_reference_create_from_path(&file, file_copy->local_path, false);
			file_delete(&file);
		}

		m_temp_stream.close();
		file_delete(&m_temp_file);

		printf("DONE\r\n");
	}

private:
	c_sync_target *m_target;
	c_static_string<256> m_cache_file_name;
	s_file_reference m_temp_file;
	c_simple_file_persist_stream m_temp_stream;
	unsigned long m_max_temp_file_entry_size;
	array_template<s_target_file_entry> m_file_entries;
	array_template<s_target_file_copy> m_file_copies;
	bool m_direct;
};

bool sync_copy_files(
	c_sync_target *target,
	s_xbox_sync_file const *files,
	long file_count,
	bool show_progress,
	long progress_base,
	long progress_total)
{
	bool success = true;

	for (long file_index = 0; file_index < file_count; file_index++)
	{
		s_xbox_sync_file const *file = &files[file_index];

		if (show_progress)
		{
			progress_update_with_description(file_index + progress_base, progress_total, file->source_path);
		}

		switch (file->type)
		{
		case _sync_copy_file:
			success &= target->copy_file_to(file->source_path, file->destination_path, true) || file->optional;
			break;

		case _sync_copy_directory:
			success &= target->copy_directory_to(file->source_path, file->destination_path, true, true) || file->optional;
			break;

		default:
			match_vwarn(THIS_FILE, 325, false, NULL);
			break;
		}
	}

	return success;
}

bool sync_copy_miscellaneous_files(
	c_sync_target *target,
	char const *target_directory,
	s_xbox_sync_file const *extra_copy_parameters,
	long extra_copy_count)
{
	char debug_name[256];
	char tag_debug_name[256];
	char profile_name[256];
	char nearship_name[256];
	bool success;

	progress_new("copying miscellaneous files");

	csnzprintf(debug_name, sizeof(debug_name), "%sdebug.xbe", target_directory);
	csnzprintf(tag_debug_name, sizeof(tag_debug_name), "%stagdebug.xbe", target_directory);
	csnzprintf(profile_name, sizeof(profile_name), "%sprofile.xbe", target_directory);
	csnzprintf(nearship_name, sizeof(nearship_name), "%snearship.xbe", target_directory);

	s_xbox_sync_file const files[] =
	{
		{ _sync_copy_file, "bin\\halo2debug.xbe", debug_name },
		{ _sync_copy_file, "bin\\halo2debug.map", "halo2debug.map" },
		{ _sync_copy_file, "bin\\halo2tagdebug.xbe", tag_debug_name },
		{ _sync_copy_file, "bin\\halo2tagdebug.map", "halo2tagdebug.map" },
		{ _sync_copy_file, "bin\\halo2profile.xbe", profile_name },
		{ _sync_copy_file, "bin\\halo2profile.map", "halo2profile.map" },
		{ _sync_copy_file, "bin\\halo2nearship.xbe", nearship_name },
		{ _sync_copy_file, "init.txt", "init.txt" },
		{ _sync_copy_file, "cheats.txt", "cheats.txt" },
		{ _sync_copy_file, "bin\\debug_menu_init.txt", "debug_menu_init.txt" },
		{ _sync_copy_file, "bin\\debug_menu_user_init.txt", "debug_menu_user_init.txt" },
		{ _sync_copy_directory, "maps\\fonts", "maps\\fonts" },
		{ _sync_copy_directory, "XDemos", "XDemos", true }
	};
	long total_count = extra_copy_count + NUMBEROF(files);

	success = sync_copy_files(target, files, NUMBEROF(files), true, 0, total_count);
	if (extra_copy_count)
	{
		match_assert(THIS_FILE, 383, extra_copy_parameters);

		success &= sync_copy_files(target, extra_copy_parameters, extra_copy_count, true, NUMBEROF(files), total_count);
	}

	progress_done();

	return success;
}

/* The index and the tag file cache of one target. */
class c_tag_file_synchronizer
{
public:
	c_tag_file_synchronizer(char const *target_name) :
		m_target_name(target_name),
		m_cache_builder(NULL),
		m_old_index(NULL),
		m_new_index(NULL)
	{
	}

	~c_tag_file_synchronizer()
	{
		if (m_old_index)
		{
			tag_file_index_free(m_old_index);
			m_old_index = NULL;
		}
		if (m_new_index)
		{
			tag_file_index_free(m_new_index);
			m_new_index = NULL;
		}
		if (m_cache_builder)
		{
			tag_file_cache_builder_delete(m_cache_builder);
			m_cache_builder = NULL;
		}
	}

	bool load(c_sync_target *target, c_persist_stream *persist_stream, unsigned long flags)
	{
		bool index_loaded = false;
		bool cache_loaded = false;
		bool success = false;
		bool clean = TEST_BIT(flags, _tag_files_sync_clean_bit);

		if (!clean)
		{
			if (tag_file_system_read_index(persist_stream, &m_header, &m_old_index))
			{
				index_loaded = true;
				if (target->file_exists(g_tag_cache_file_name))
				{
					cache_loaded = true;

					c_relative_persist_stream cache_index_stream(persist_stream, m_header.cache_index_offset, m_header.cache_index_size);

					m_cache_builder = tag_file_cache_builder_new(flags, &cache_index_stream, g_tag_cache_file_name);
					if (m_cache_builder)
					{
						tag_file_index_iterator iterator;
						tag_file_index_file file;

						m_cache_builder->get_dirty_group_tags(&m_dirty_group_tags);

						tag_file_index_iterator_new(&iterator, m_old_index, NONE, NULL, false);
						while (tag_file_index_iterator_next(&iterator, &file))
						{
							if (!m_cache_builder->file_is_valid(&file))
							{
								error(_error_silent, "### WARNING tag '%s.%s' had an invalid tag cache entry, resyncing", file.name, tag_group_get(file.group_tag)->name);
								file.cache_file_block_index = NONE;
								tag_file_index_file_invalidate(&file);
								tag_file_index_update_file(m_old_index, iterator.file_index, &file);
							}
						}
					}
				}
			}
			else
			{
				error(_error_silent, "### ERROR could not load old tag file system");
			}
		}

		if (!cache_loaded)
		{
			m_cache_builder = tag_file_cache_builder_new(flags, NULL, g_tag_cache_file_name);
		}

		if (!m_cache_builder)
		{
			error(_error_silent, "### ERROR could not create/load tag file cache builder");
		}
		else
		{
			success = true;
			if (!index_loaded && !clean)
			{
				char message[256];

				success = shell_ask_user(
					csnzprintf(
						message,
						sizeof(message),
						"WARNING: your current tag index failed to load!\n"
						"    this xsync will require a complete copy of all tags\n"
						"    are you sure you want to xsync to xbox '%s'?",
						get_target_name()),
					"Xsync",
					(e_shell_user_query)0) == _shell_user_yes;
			}

			if (success)
			{
				success = target->create_file(g_tag_cache_file_name, 0x80000000, true, false);
			}
		}

		return success;
	}

	bool check_target_index(c_sync_target *target)
	{
		bool success = true;
		bool copy_all_tags = false;

		if (m_old_index)
		{
			bool index_valid = true;

			progress_new("checking xbox index file");

			if (target->file_exists(TAG_FILE_INDEX_NAME))
			{
				if (!tag_file_system_matches_target(m_old_index, target, TAG_FILE_INDEX_NAME))
				{
					error(_error_silent, "index files do not match: copying all tags from scratch!");
					error(_error_silent, "(somebody else has probably been synchronizing with this xbox)");
					index_valid = false;
				}
			}
			else if (target->file_exists(BACKUP_TAG_FILE_INDEX_NAME))
			{
				if (tag_file_system_matches_target(m_old_index, target, BACKUP_TAG_FILE_INDEX_NAME))
				{
					error(_error_silent, "using backup index file to xsync");
				}
				else
				{
					error(_error_silent, "backup index files do not match: copying all tags from scratch!");
					error(_error_silent, "(somebody else has probably been synchronizing with this xbox)");
					index_valid = false;
				}
			}
			else
			{
				error(_error_silent, "couldn't find index file on xbox: copying all tags from scratch!");
				index_valid = false;
			}

			if (!index_valid)
			{
				tag_file_index_free(m_old_index);
				m_old_index = NULL;
				m_cache_builder->clear();
				copy_all_tags = true;
			}

			progress_done();

			if (copy_all_tags)
			{
				char message[256];

				success = shell_ask_user(
					csnzprintf(
						message,
						sizeof(message),
						"WARNING: this xsync will require a complete copy of all tags\n"
						"    are you sure you want to xsync to xbox '%s'?",
						get_target_name()),
					"Xsync",
					(e_shell_user_query)0) == _shell_user_yes;
			}
		}
		else
		{
			error(_error_silent, "there was no local index file: copying all tags from scratch!");
		}

		return success;
	}
	bool build_new_index(sync_file_index_builder *index_builder)
	{
		m_new_index = index_builder ? tag_file_index_build_custom(m_old_index, m_target_name, (s_tag_file_index_builder *)index_builder, true) : tag_file_index_build(m_old_index, m_target_name, NULL, true);

		return m_new_index != NULL;
	}
	bool prepare(c_sync_target *target, unsigned long flags, long *out_total_copy_count, bool *out_differences)
	{
		tag_file_indices_difference difference;
		tag_file_index_file file;

		match_assert(THIS_FILE, 776, out_total_copy_count);
		match_assert(THIS_FILE, 777, out_differences);

		long total_copy_count = 0;

		if (m_old_index)
		{
			bool recache_failed_tags = TEST_BIT(flags, _tag_files_sync_recache_failed_tags_bit);

			if (recache_failed_tags)
			{
				tag_file_index_iterator iterator;

				tag_file_index_iterator_new(&iterator, m_old_index, NONE, NULL, false);
				while (tag_file_index_iterator_next(&iterator, &file))
				{
					if (!tag_files_sync_ignore_tag(file.group_tag, file.name) &&
						file.cache_file_block_index == NONE &&
						tag_group_get(file.group_tag)->cache_type_flags)
					{
						tag_file_index_file_invalidate(&file);
						tag_file_index_update_file(m_old_index, iterator.file_index, &file);
					}
				}
			}

			/* the tags that are gone */
			tag_file_indices_difference_new(&difference, m_new_index, m_old_index);
			while (tag_file_indices_difference_next(&difference, &file))
			{
				if (!difference.found_in_old_index && !m_cache_builder->remove_file(&file))
				{
					error(_error_silent, "### WARNING could not remove cache entry for '%s.%s' from the tag file cache", file.name, tag_group_get(file.group_tag)->name);
				}
			}
		}

		tag_file_indices_difference_new_with_forced_groups(&difference, m_old_index, m_new_index, m_dirty_group_tags.get_elements(), m_dirty_group_tags.size());
		while (tag_file_indices_difference_next(&difference, &file))
		{
			if (!tag_files_sync_ignore_tag(file.group_tag, file.name))
			{
				if (m_cache_builder->remove_file(&file))
				{
					match_assert(THIS_FILE, 842, m_new_index==difference.new_iterator.index);

					tag_file_index_update_file(m_new_index, difference.new_iterator.file_index, &file);
					if (m_old_index)
					{
						tag_file_index_file_invalidate(&file);
						tag_file_index_update_file(m_old_index, difference.old_iterator.file_index, &file);
					}
				}
				else
				{
					error(_error_silent, "### WARNING could not remove cache entry for '%s.%s' from the tag file cache", file.name, tag_group_get(file.group_tag)->name);
				}
				total_copy_count++;
			}
		}

		*out_total_copy_count = total_copy_count;
		*out_differences = total_copy_count > 0;

		return true;
	}
	bool copy_tags(c_sync_target *target, c_cached_sync_target *cached_target, unsigned long flags, long total_copy_count, bool *out_differences)
	{
		tag_file_indices_difference difference;
		tag_file_index_file file;
		long copy_count;
		bool success = true;

		match_assert(THIS_FILE, 888, out_differences);

		progress_new("precaching tags");

		unsigned long start_time = system_milliseconds();

		copy_count = 0;
		tag_file_indices_difference_new_with_forced_groups(&difference, m_old_index, m_new_index, m_dirty_group_tags.get_elements(), m_dirty_group_tags.size());
		while (tag_file_indices_difference_next(&difference, &file))
		{
			if (!tag_files_sync_ignore_tag(file.group_tag, file.name))
			{
				char local_path[256];
				char remote_path[256];

				tag_file_get_path(file.group_tag, file.name, local_path);
				csnzprintf(remote_path, sizeof(remote_path), "%s\\%s", tag_files_get_root_directory_path(), file.short_name);

				match_assert(THIS_FILE, 915, file.cache_file_block_index==NONE);

				if (precache_tag(&file, cached_target, local_path, remote_path))
				{
					tag_file_index_update_file(m_new_index, difference.new_iterator.file_index, &file);
					*out_differences = true;
				}
				else
				{
					error(_error_silent, "### FAILED TO PRECACHE '%s'", local_path, remote_path);
				}
				copy_count++;
				progress_update_with_description(copy_count, total_copy_count, local_path);
			}
		}

		unsigned long elapsed_time = system_milliseconds() - start_time;

		error(
			_error_silent,
			"=> sync precache: %d.%d%d%d seconds",
			elapsed_time / 1000,
			elapsed_time / 100 % 10,
			elapsed_time / 10 % 10,
			elapsed_time % 10);
		progress_done();

		m_cache_builder->flush(cached_target);
		target->delete_file(TAG_FILE_INDEX_NAME);

		/* what fails is reported, but does not end the synchronization */
		if (success)
		{
			if (!cached_target->commit())
			{
				error(_error_silent, "### FAILED TO COMMIT CACHEABLE TAGS (this will result in a lot of files not loading correctly)");

				tag_file_indices_difference_new_with_forced_groups(&difference, m_old_index, m_new_index, m_dirty_group_tags.get_elements(), m_dirty_group_tags.size());
				while (tag_file_indices_difference_next(&difference, &file))
				{
					if (!tag_files_sync_ignore_tag(file.group_tag, file.name))
					{
						char local_path[256];
						char remote_path[256];

						tag_file_get_path(file.group_tag, file.name, local_path);
						csnzprintf(remote_path, sizeof(remote_path), "%s\\%s", tag_files_get_root_directory_path(), file.short_name);
						file.cache_file_block_index = NONE;
						tag_file_index_update_file(m_new_index, difference.new_iterator.file_index, &file);
					}
				}
			}

			if (success)
			{
				progress_new("copying tags");

				copy_count = 0;
				tag_file_indices_difference_new_with_forced_groups(&difference, m_old_index, m_new_index, m_dirty_group_tags.get_elements(), m_dirty_group_tags.size());
				while (tag_file_indices_difference_next(&difference, &file))
				{
					if (!tag_files_sync_ignore_tag(file.group_tag, file.name))
					{
						char local_path[256];
						char remote_path[256];

						tag_file_get_path(file.group_tag, file.name, local_path);
						csnzprintf(remote_path, sizeof(remote_path), "%s\\%s", tag_files_get_root_directory_path(), file.short_name);

						if (copy_tag(&file, target, local_path, remote_path))
						{
							tag_file_index_update_file(m_new_index, difference.new_iterator.file_index, &file);
							*out_differences = true;
						}
						else
						{
							tag_file_index_file_invalidate(&file);
							tag_file_index_update_file(m_new_index, difference.new_iterator.file_index, &file);
							error(_error_silent, "### FAILED TO COPY '%s'", local_path, remote_path);
						}
						copy_count++;
						progress_update_with_description(copy_count, total_copy_count, local_path);
					}
				}

				progress_done();
			}
		}

		return success;
	}
	bool save_old_index(c_persist_stream *persist_stream) const
	{
		return tag_file_system_save(persist_stream, m_old_index, m_cache_builder);
	}
	bool save_new_index(c_persist_stream *persist_stream) const
	{
		return tag_file_system_save(persist_stream, m_new_index, m_cache_builder);
	}
	bool has_old_index() const
	{
		return m_old_index != NULL;
	}
	char const *get_target_name() const
	{
		return m_target_name ? m_target_name : "<unknown>";
	}
private:
	bool precache_tag(tag_file_index_file *file, c_sync_target *target, char const *local_path, char const *remote_path)
	{
		bool success = true;

		if (tag_group_get(file->group_tag)->postprocess_on_sync)
		{
			success = m_cache_builder->add_file(file, target, remote_path);
		}

		return success;
	}
	bool copy_tag(tag_file_index_file *file, c_sync_target *target, char const *local_path, char const *remote_path)
	{
		bool success = true;

		/* the others were copied when they were put into the tag file cache */
		if (!tag_group_get(file->group_tag)->postprocess_on_sync)
		{
			char path[256];

			m_cache_builder->remove_file(file);
			tag_file_get_path(file->group_tag, file->name, path);
			success = target->copy_file_to(path, remote_path, false);
		}

		return success;
	}
	char const *m_target_name;
	s_tag_file_system_header m_header;
	c_tag_file_cache_builder *m_cache_builder;
	array_template<unsigned long> m_dirty_group_tags;
	void *m_old_index;
	void *m_new_index;
};

bool tag_file_system_save(
	c_persist_stream *persist_stream,
	void const *tag_file_index,
	c_tag_file_cache_builder const *cache_builder)
{
	bool success = false;
	array_template<byte> index_data;
	array_template<byte> cache_index_data;
	c_dynamic_memory_persist_stream index_stream(&index_data, true);
	c_dynamic_memory_persist_stream cache_index_stream(&cache_index_data, true);

	if (tag_file_index_save_to_stream(tag_file_index, &index_stream) && cache_builder->persist(&cache_index_stream))
	{
		s_tag_file_system_header header;

		header.signature = TAG_FILE_SYSTEM_SIGNATURE;
		header.version = TAG_FILE_SYSTEM_VERSION;
		header.index_offset = sizeof(header);
		header.index_size = index_data.size();
		header.cache_index_offset = sizeof(header) + index_data.size();
		header.cache_index_size = cache_index_data.size();

		if (persist_stream->write(&header, sizeof(header)) &&
			persist_stream->write(index_data.get_elements(), index_data.size()) &&
			persist_stream->write(cache_index_data.get_elements(), cache_index_data.size()))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "### ERROR failed to store index data");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to retrieve index data");
	}

	return success;
}

bool tag_files_sync_to_target(
	unsigned long flags,
	char const *index_path,
	sync_file_index_builder *index_builder,
	s_xbox_sync_file const *extra_copy_parameters,
	long extra_copy_count,
	char const *target_name,
	char const *target_directory,
	c_sync_target *target)
{
	unsigned long start_time = system_milliseconds();
	unsigned long sync_start_time = start_time;
	bool success = false;
	e_runtime_platform_type old_platform = set_runtime_platform_type(_runtime_platform_xbox);
	bool miscellaneous_files_only = TEST_BIT(flags, _tag_files_sync_misc_bit);
	bool differences = TEST_BIT(flags, _tag_files_sync_import_bit);

	if (!miscellaneous_files_only)
	{
		target->delete_file("tag_sync_marker");
	}

	c_stop_watch stop_watch;

	if (!differences)
	{
		differences = sync_copy_miscellaneous_files(target, target_directory, extra_copy_parameters, extra_copy_count);
	}
	else
	{
		differences = true;
	}
	error(_error_silent, "misc copy time: %.2f seconds", stop_watch.total_elapsed_time_in_seconds());

	if (!miscellaneous_files_only)
	{
		c_simple_file_persist_stream index_file(index_path, FLAG(_permission_read_bit));
		c_tag_file_synchronizer synchronizer(target_name);

		if (synchronizer.load(target, &index_file, flags))
		{
			index_file.close();
			differences = false;

			if (synchronizer.check_target_index(target) && synchronizer.build_new_index(index_builder))
			{
				s_file_reference temp_directory;
				long total_copy_count;

				sync_start_time = system_milliseconds();
				file_reference_create_from_path(&temp_directory, "temp_tag_directory", true);
				file_create_parent_directories_if_not_present(&temp_directory);

				c_cached_sync_target cached_target(target, &temp_directory, g_tag_cache_file_name, flags);

				if (synchronizer.prepare(&cached_target, flags, &total_copy_count, &differences))
				{
					if (!TEST_BIT(flags, _tag_files_sync_custom_bit) && differences && synchronizer.has_old_index())
					{
						bool backup_created = false;

						if (index_file.open(FLAG(_permission_write_bit)) && synchronizer.save_old_index(&index_file) && index_file.close())
						{
							if (target->file_exists(TAG_FILE_INDEX_NAME) && target->file_exists(BACKUP_TAG_FILE_INDEX_NAME))
							{
								error(_error_silent, "### WARNING Old backup index file still exists, overwriting with current old index file");
								target->delete_file(BACKUP_TAG_FILE_INDEX_NAME);
							}
							backup_created = target->copy_file_to(index_path, BACKUP_TAG_FILE_INDEX_NAME, false);
						}

						if (!backup_created)
						{
							error(_error_silent, "### WARNING: failed to create backup index file on xbox; if this xsync fails you're screwed.");
						}
					}

					if (synchronizer.copy_tags(target, &cached_target, flags, total_copy_count, &differences))
					{
						if (!TEST_BIT(flags, _tag_files_sync_custom_bit) && index_file.open(FLAG(_permission_write_bit)) && synchronizer.save_new_index(&index_file) && index_file.close())
						{
							if (target->copy_file_to(index_path, TAG_FILE_INDEX_NAME, false))
							{
								if (!differences)
								{
									printf("found nothing newer to copy to xbox");
									if (target_name)
									{
										printf(" %s", target_name);
									}
									printf(" (use xsync-clean if you know better)\n");
								}
								else
								{
									printf("successfully synchronized with xbox");
									if (target_name)
									{
										printf(" %s", target_name);
									}
									printf("!!!\n");
								}
								target->delete_file(BACKUP_TAG_FILE_INDEX_NAME);
								success = true;
							}
							else
							{
								error(_error_silent, "### FAILED TO COPY INDEX FILE (this is bad)");
							}
						}
						else
						{
							error(_error_silent, "### FAILED TO SAVE INDEX FILE (this is bad)");
						}
					}
					else
					{
						error(_error_silent, "### FAILED TO COPY FILES TO XBOX (could not connect?)");
					}
				}

				cached_target.delete_temporary_files();
			}
		}
		else
		{
			printf("aborting xsync\n");
		}
	}
	else
	{
		success = differences;
	}

	set_runtime_platform_type(old_platform);

	unsigned long elapsed_time = system_milliseconds() - start_time;

	printf(
		"total sync time: %d.%d%d%d seconds\r\n",
		elapsed_time / 1000,
		elapsed_time / 100 % 10,
		elapsed_time / 10 % 10,
		elapsed_time % 10);
	if (success)
	{
		elapsed_time = system_milliseconds() - sync_start_time;
		printf(
			"actual syncing time: %d.%d%d%d seconds\r\n",
			elapsed_time / 1000,
			elapsed_time / 100 % 10,
			elapsed_time / 10 % 10,
			elapsed_time % 10);
	}

	return success;
}
