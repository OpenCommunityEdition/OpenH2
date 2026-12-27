/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "memory/byte_swapping.h"
#include "memory/crc.h"
#include "tag_files/single_tag_file.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\single_tag_file.cpp"

#define DIRECTORY_SEPARATOR '\\'

/* ---------- globals */

/* the time that is spent with opening and reading tags */
static c_stop_watch g_single_tag_file_stop_watch;

/* ---------- public code */

c_single_tag_file::c_single_tag_file() :
	m_buffer(NULL)
{
}

void c_single_tag_file::initialize()
{
	m_tag_is_open = false;
	m_buffer_size = 0;
	match_assert(THIS_FILE, 24, m_buffer==NULL);
	m_buffer = (byte *)match_malloc(THIS_FILE, 25, k_max_buffer_size);
}

void c_single_tag_file::dispose()
{
	close();

	if (m_buffer)
	{
		match_free(THIS_FILE, 37, m_buffer);
		m_buffer = NULL;
	}
}

void c_single_tag_file::enable_byte_swapping_internal(bool enable)
{
	m_needs_byteswapping = enable;
}

void c_single_tag_file::get_tag_header(tag_header *header) const
{
	match_assert(THIS_FILE, 55, m_tag_is_open);

	*header = m_header;
}

bool c_single_tag_file::read_only() const
{
	match_assert(THIS_FILE, 64, m_tag_is_open);

	return file_read_only(&m_file);
}

unsigned long c_single_tag_file::checksum() const
{
	match_assert(THIS_FILE, 71, m_tag_is_open);

	return m_header.checksum;
}

long c_single_tag_file::size() const
{
	unsigned long file_size;

	match_assert(THIS_FILE, 78, m_tag_is_open);

	file_get_size(&m_file, &file_size);

	return file_size - sizeof(tag_header);
}

bool c_single_tag_file::is_open() const
{
	return m_tag_is_open;
}

bool c_single_tag_file::needs_byteswapping() const
{
	match_assert(THIS_FILE, 89, m_tag_is_open);

	return m_needs_byteswapping;
}

void c_single_tag_file::byteswap_be_internal(byte_swap_definition *definition, void *data, long count)
{
	if (needs_byteswapping())
	{
		byte_swap_data(definition, data, count);
	}
}

bool c_single_tag_file::has_broken_field_set_definitions() const
{
	return m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS;
}

bool c_single_tag_file::has_old_string_ids() const
{
	return m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS ||
		m_header.signature == TAG_HEADER_SIGNATURE_OLD_STRING_IDS;
}

bool c_single_tag_file::has_useless_padding() const
{
	return m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS ||
		m_header.signature == TAG_HEADER_SIGNATURE_OLD_STRING_IDS ||
		m_header.signature == TAG_HEADER_SIGNATURE_USELESS_PADDING;
}

bool c_single_tag_file::open(unsigned long group_tag, char const *name, bool write_permission, bool fail_silently, long *result_code)
{
	g_single_tag_file_stop_watch.start();

	tag_group *group = tag_group_get(group_tag);
	unsigned long dwErrorCode = _file_open_ok;
	unsigned long flags;

	match_assert(THIS_FILE, 119, group);

	close();

	if (name[0] == DIRECTORY_SEPARATOR)
	{
		tag_file_report_error(fail_silently, result_code, _tag_file_open_bad_path);
		error(_error_silent, "the %s tag '%s' starts with a directory character.", group->name, name);

		return false;
	}

	if (!tag_file_get_file_reference(&m_file, group_tag, name))
	{
		if (tag_file_report_error(fail_silently, result_code, _tag_file_open_not_found))
		{
			error(_error_silent, "the %s tag '%s' was not found in the index file.", group->name, name);
		}

		return false;
	}

	csstrnzcpy(m_name, name, sizeof(m_name));

	flags = FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit);

	if (write_permission)
	{
		flags |= FLAG(_permission_write_bit) | FLAG(_permission_write_append_bit);
	}

	if (!file_open(&m_file, flags, &dwErrorCode))
	{
		if (tag_file_report_error(fail_silently, result_code, dwErrorCode == _file_open_no_exist ? _tag_file_open_not_found : (dwErrorCode == _file_open_bad_path || dwErrorCode == _file_open_bad_drive) ? _tag_file_open_bad_path : dwErrorCode == _file_open_access_denied ? _tag_file_open_access_denied : _tag_file_open_not_found))
		{
			char namebuf[k_maximum_filename_length];

			error(_error_silent, "couldn't open %s tag '%s'%s.", group->name, file_reference_get_name(&m_file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf), write_permission ? " for writing" : "");
		}

		return false;
	}
	else
	{
		unsigned long file_size;

		m_tag_is_open = true;
		m_write_permission = write_permission;

		if (file_get_size(&m_file, &file_size) && m_buffer)
		{
			m_buffer_size = MIN(file_size, k_max_buffer_size);

			if (!file_read_from_position(&m_file, 0, m_buffer_size, true, m_buffer))
			{
				m_buffer_size = 0;
			}
		}
	}

	g_single_tag_file_stop_watch.hold();

	return m_write_permission || read_header_internal(group_tag, fail_silently, result_code);
}

bool c_single_tag_file::create(unsigned long group_tag, char const *name)
{
	bool success = false;
	char namebuf[k_maximum_filename_length];

	close();
	tag_file_get_file_reference(&m_file, group_tag, name);
	file_create_parent_directories_if_not_present(&m_file);

	if (!file_read_only(&m_file))
	{
		if (file_create(&m_file))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "couldn't create tag file '%s'", file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
		}
	}
	else
	{
		error(_error_silent, "couldn't overwrite read-only tag file '%s'", file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
	}

	if (success)
	{
		tag_group *group = tag_group_get(group_tag);
		tag_header header;

		csmemset(&header, 0, sizeof(header));
		header.group_tag = group_tag;
		crc_new(&header.checksum);
		header.version = group->version;
		header.owner_index = NONE;
		header.signature = TAG_HEADER_SIGNATURE;
		header.data_offset = sizeof(header);
		m_needs_byteswapping = false;

		success = open(group_tag, name, true, false, NULL) && write_header_internal(&header);
	}

	return success;
}

void c_single_tag_file::close()
{
	if (m_tag_is_open)
	{
		if (m_write_permission)
		{
			write_header_internal(&m_header);
		}

		m_tag_is_open = false;
		file_close(&m_file);
	}

	if (m_buffer)
	{
		m_buffer_size = 0;
	}
}

/* ---------- private code */

bool c_single_tag_file::read_header_internal(unsigned long group_tag, bool fail_silently, long *result_code)
{
	tag_group *group = tag_group_get(group_tag);
	bool success = false;
	char namebuf[k_maximum_filename_length];

	match_assert(THIS_FILE, 302, group);
	match_assert(THIS_FILE, 303, m_tag_is_open);

	if (read_from_buffer_or_file(0, sizeof(m_header), fail_silently, &m_header))
	{
		tag_group *file_group;

		if (m_header.signature == TAG_HEADER_SIGNATURE_BYTE_SWAPPED)
		{
			m_needs_byteswapping = true;
		}
		else if (m_header.signature == TAG_HEADER_SIGNATURE ||
			m_header.signature == TAG_HEADER_SIGNATURE_USELESS_PADDING ||
			m_header.signature == TAG_HEADER_SIGNATURE_OLD_STRING_IDS ||
			m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS)
		{
			m_needs_byteswapping = false;
		}
		else
		{
			m_needs_byteswapping = true;
		}

		byteswap_be_internal(&tag_header_bs_definition, &m_header, 1);

		file_group = tag_group_get(m_header.group_tag);

		if (file_group && (m_header.signature == TAG_HEADER_SIGNATURE_OLD ||
			m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS ||
			m_header.signature == TAG_HEADER_SIGNATURE_OLD_STRING_IDS ||
			m_header.signature == TAG_HEADER_SIGNATURE_USELESS_PADDING ||
			m_header.signature == TAG_HEADER_SIGNATURE))
		{
			if (m_header.group_tag == group_tag)
			{
				if (m_header.version >= group->version)
				{
					if (m_header.version == group->version)
					{
						success = true;
					}
					else if (tag_file_report_error(fail_silently, result_code, _tag_file_open_bad_version))
					{
						error(_error_silent, "the tag '%s' was a new version", file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
					}
				}
				else if (tag_file_report_error(fail_silently, result_code, _tag_file_open_bad_version))
				{
					error(_error_silent, "the %s tag '%s' was an old version", group->name, m_name);
				}
			}
			else
			{
				tag_file_report_error(fail_silently, result_code, _tag_file_open_corrupt);
				error(_error_silent, "the tag '%s' was the wrong group type ('%s' instead of '%s')", m_name, file_group->name, group->name);
			}
		}
		else
		{
			tag_file_report_error(fail_silently, result_code, _tag_file_open_corrupt);
			error(_error_silent, "the %s tag '%s' (%s) had an invalid tag_file_header", group->name, m_name, file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
		}
	}
	else
	{
		tag_file_report_error(fail_silently, result_code, _tag_file_open_corrupt);
		error(_error_silent, "couldn't read tag_file_header from the %s tag '%s' (%s)", group->name, m_name, file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
	}

	return success;
}

bool c_single_tag_file::write_header_internal(tag_header *header)
{
	bool success;

	match_assert(THIS_FILE, 396, m_tag_is_open);
	match_assert(THIS_FILE, 399, !needs_byteswapping());

	success = file_write_to_position(&m_file, 0, sizeof(*header), header);
	csmemmove(&m_header, header, sizeof(m_header));

	return success;
}

bool c_single_tag_file::read(long position, long size, bool fail_silently, void *buffer)
{
	bool success;

	g_single_tag_file_stop_watch.start();
	match_assert(THIS_FILE, 424, m_tag_is_open);

	success = read_from_buffer_or_file(position + sizeof(tag_header), size, fail_silently, buffer);

	if (!success && !fail_silently)
	{
		char namebuf[k_maximum_filename_length];

		error(_error_silent, "couldn't read #%d bytes from offset #%d in local tag '%s'", size, position, file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
	}

	g_single_tag_file_stop_watch.hold();

	return success;
}

bool c_single_tag_file::write(long position, long size, void *buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 474, m_tag_is_open);
	match_assert(THIS_FILE, 475, m_write_permission);

	if (file_write_to_position(&m_file, position + sizeof(tag_header), size, buffer))
	{
		crc_checksum_buffer(&m_header.checksum, buffer, size);
		success = true;
	}
	else
	{
		char namebuf[k_maximum_filename_length];

		error(_error_silent, "couldn't write #%d bytes to offset #%d in local tag '%s'", position, size, file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
	}

	return success;
}

bool c_single_tag_file::seek(long position)
{
	return file_set_position(&m_file, position + sizeof(tag_header), true);
}

bool c_single_tag_file::read_from_buffer_or_file(long position, long size, bool fail_silently, void *buffer)
{
	bool success = true;

	if (m_buffer && position + size <= m_buffer_size)
	{
		csmemcpy(buffer, m_buffer + position, size);
	}
	else
	{
		success = file_read_from_position(&m_file, position, size, fail_silently, buffer);
	}

	return success;
}
