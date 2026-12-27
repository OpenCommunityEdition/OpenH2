/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/byte_swapping.h"
#include "memory/crc.h"
#include "tag_files/single_tag_file.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\single_tag_file.cpp"

#define DIRECTORY_SEPARATOR '\\'

/* ---------- globals */

/* ---------- public code */

void c_single_tag_file::initialize()
{
	m_tag_is_open = false;
}

void c_single_tag_file::enable_byte_swapping_internal(bool enable)
{
	m_needs_byteswapping = enable;
}

void c_single_tag_file::get_tag_header(tag_header *header) const
{
	match_assert(THIS_FILE, 30, m_tag_is_open);

	*header = m_header;
}

bool c_single_tag_file::read_only() const
{
	match_assert(THIS_FILE, 39, m_tag_is_open);

	return file_read_only(&m_file);
}

unsigned long c_single_tag_file::checksum() const
{
	match_assert(THIS_FILE, 46, m_tag_is_open);

	return m_header.checksum;
}

long c_single_tag_file::size() const
{
	unsigned long file_size;

	match_assert(THIS_FILE, 53, m_tag_is_open);

	file_get_size(&m_file, &file_size);

	return file_size - sizeof(tag_header);
}

bool c_single_tag_file::is_open() const
{
	return m_tag_is_open;
}

bool c_single_tag_file::needs_byteswapping() const
{
	match_assert(THIS_FILE, 64, m_tag_is_open);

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

bool c_single_tag_file::open(unsigned long group_tag, char const *name, bool write_permission, bool fail_silently, long *result_code)
{
	tag_group *group = tag_group_get(group_tag);
	unsigned long dwErrorCode = _file_open_ok;
	unsigned long flags;

	match_assert(THIS_FILE, 92, group);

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
		flags |= FLAG(_permission_write_bit) | FLAG(_permission_append_bit);
	}

	if (!file_open(&m_file, flags, &dwErrorCode))
	{
		if (tag_file_report_error(fail_silently, result_code, dwErrorCode == _file_open_no_exist ? _tag_file_open_not_found : (dwErrorCode == _file_open_bad_path || dwErrorCode == _file_open_bad_drive) ? _tag_file_open_bad_path : dwErrorCode == _file_open_access_denied ? _tag_file_open_access_denied : _tag_file_open_not_found))
		{
			char namebuf[MAXIMUM_FILENAME_LENGTH + 1];

			error(_error_silent, "couldn't open %s tag '%s'%s.", group->name, file_reference_get_name(&m_file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf), write_permission ? " for writing" : "");
		}

		return false;
	}

	m_tag_is_open = true;
	m_write_permission = write_permission;

	return m_write_permission || read_header_internal(group_tag, fail_silently, result_code);
}

bool c_single_tag_file::create(unsigned long group_tag, char const *name)
{
	bool success = false;
	char namebuf[MAXIMUM_FILENAME_LENGTH + 1];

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

		if (open(group_tag, name, true, false, NULL) && write_header_internal(&header))
		{
			success = true;
		}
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
}

/* ---------- private code */

bool c_single_tag_file::read_header_internal(unsigned long group_tag, bool fail_silently, long *result_code)
{
	tag_group *group = tag_group_get(group_tag);
	bool success = false;
	char namebuf[MAXIMUM_FILENAME_LENGTH + 1];

	match_assert(THIS_FILE, 234, group);
	match_assert(THIS_FILE, 235, m_tag_is_open);

	if (file_read_from_position(&m_file, 0, sizeof(m_header), fail_silently, &m_header))
	{
		tag_group *file_group;

		if (m_header.signature == TAG_HEADER_SIGNATURE_BYTE_SWAPPED)
		{
			m_needs_byteswapping = true;
		}
		else if (m_header.signature == TAG_HEADER_SIGNATURE || m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS)
		{
			m_needs_byteswapping = false;
		}
		else
		{
			m_needs_byteswapping = true;
		}

		if (needs_byteswapping())
		{
			byte_swap_data(&tag_header_bs_definition, &m_header, 1);
		}

		file_group = tag_group_get(m_header.group_tag);

		if (file_group && (m_header.signature == TAG_HEADER_SIGNATURE_OLD || m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS || m_header.signature == TAG_HEADER_SIGNATURE))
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

	match_assert(THIS_FILE, 320, m_tag_is_open);
	match_assert(THIS_FILE, 323, !needs_byteswapping());

	success = file_write_to_position(&m_file, 0, sizeof(*header), header);
	csmemmove(&m_header, header, sizeof(m_header));

	return success;
}

bool c_single_tag_file::read(long position, long size, bool fail_silently, void *buffer)
{
	bool success;

	match_assert(THIS_FILE, 346, m_tag_is_open);

	success = file_read_from_position(&m_file, position + sizeof(tag_header), size, fail_silently, buffer);

	if (!success && !fail_silently)
	{
		char namebuf[MAXIMUM_FILENAME_LENGTH + 1];

		error(_error_silent, "couldn't read #%d bytes from offset #%d in local tag '%s'", size, position, file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
	}

	return success;
}

bool c_single_tag_file::write(long position, long size, void *buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 375, m_tag_is_open);
	match_assert(THIS_FILE, 376, m_write_permission);

	if (file_write_to_position(&m_file, position + sizeof(tag_header), size, buffer))
	{
		crc_checksum_buffer(&m_header.checksum, buffer, size);
		success = true;
	}
	else
	{
		char namebuf[MAXIMUM_FILENAME_LENGTH + 1];

		error(_error_silent, "couldn't write #%d bytes to offset #%d in local tag '%s'", position, size, file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf));
	}

	return success;
}

bool c_single_tag_file::seek(long position)
{
	return file_set_position(&m_file, position + sizeof(tag_header), true);
}
