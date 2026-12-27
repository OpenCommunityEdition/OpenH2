/* ---------- headers */

#include "architect/h2alang/h2alang.h"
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

#define THIS_FILE "..\\tag_files\\single_tag_file.cpp"

#define DIRECTORY_SEPARATOR '\\'

/* ---------- globals */

/* the time that is spent with opening and reading tags */
static c_stop_watch g_single_tag_file_stop_watch;

/* ---------- public code */

c_single_tag_file::c_single_tag_file() :
	m_buffer(NULL),
	m_read_failed(false)
{
}

void c_single_tag_file::initialize()
{
	m_tag_is_open = false;
	m_buffer_size = 0;
	match_assert(THIS_FILE, 27, m_buffer==NULL);
	m_buffer = (byte *)match_malloc(THIS_FILE, 28, k_max_buffer_size);
}

void c_single_tag_file::dispose()
{
	close();

	if (m_buffer)
	{
		match_free(THIS_FILE, 40, m_buffer);
		m_buffer = NULL;
	}
}

void c_single_tag_file::enable_byte_swapping_internal(bool enable)
{
	m_needs_byteswapping = enable;
}

void c_single_tag_file::get_tag_header(tag_header *header) const
{
	match_assert(THIS_FILE, 58, m_tag_is_open);

	*header = m_header;
}

bool c_single_tag_file::read_only() const
{
	match_assert(THIS_FILE, 67, m_tag_is_open);

	return file_read_only(&m_file);
}

unsigned long c_single_tag_file::checksum() const
{
	match_assert(THIS_FILE, 74, m_tag_is_open);

	return m_header.checksum;
}

long c_single_tag_file::size() const
{
	unsigned long size;

	match_assert(THIS_FILE, 81, m_tag_is_open);

	file_get_size(&m_file, &size);

	return size - sizeof(tag_header);
}

bool c_single_tag_file::is_open() const
{
	return m_tag_is_open;
}

bool c_single_tag_file::needs_byteswapping() const
{
	match_assert(THIS_FILE, 92, m_tag_is_open);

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
	return has_broken_field_set_definitions() || m_header.signature == TAG_HEADER_SIGNATURE_OLD_STRING_IDS;
}

bool c_single_tag_file::has_useless_padding() const
{
	return has_broken_field_set_definitions() || has_old_string_ids() || m_header.signature == TAG_HEADER_SIGNATURE_USELESS_PADDING;
}

bool c_single_tag_file::open(unsigned long group_tag, char const *name, bool write_permission, bool fail_silently, long *result_code)
{
	g_single_tag_file_stop_watch.start();

	tag_group *group = tag_group_get(group_tag);
	unsigned long dwErrorCode = _file_open_ok;
	unsigned long flags;

	match_assert(THIS_FILE, 122, group);

	close();
	m_read_failed = false;

	if (name[0] == DIRECTORY_SEPARATOR)
	{
		tag_file_report_error(fail_silently, result_code, _tag_file_open_bad_path);
		error(_error_silent, c_string_resource(0x1029).c_str(), c_string_converter(group->name).get_wide(), c_string_converter(name).get_wide()); // "the %s tag '%s' starts with a directory character."

		return false;
	}

	if (!tag_file_get_file_reference(&m_file, group_tag, name))
	{
		if (tag_file_report_error(fail_silently, result_code, _tag_file_open_not_found))
		{
			error(_error_silent, c_string_resource(0x102a).c_str(), c_string_converter(group->name).get_wide(), c_string_converter(name).get_wide()); // "the %s tag '%s' was not found in the index file."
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
		long tag_error_code;
		char namebuf[k_maximum_filename_length];

		if (dwErrorCode == _file_open_no_exist)
		{
			tag_error_code = _tag_file_open_not_found;
		}
		else if (dwErrorCode == _file_open_bad_path || dwErrorCode == _file_open_bad_drive)
		{
			tag_error_code = _tag_file_open_bad_path;
		}
		else if (dwErrorCode == _file_open_access_denied)
		{
			tag_error_code = _tag_file_open_access_denied;
		}
		else if (dwErrorCode == _file_open_no_exist)
		{
			tag_error_code = _tag_file_open_not_found;
		}
		else
		{
			tag_error_code = _tag_file_open_not_found;
		}

		if (tag_file_report_error(fail_silently, result_code, tag_error_code))
		{
			error(_error_silent, c_string_resource(0x102b).c_str(), c_string_converter(group->name).get_wide(), // "couldn't open %s tag '%s'%s."
				c_string_converter(file_reference_get_name(&m_file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide(),
				write_permission ? c_string_resource(0x102c).c_str() : L""); // " for writing"
		}

		return false;
	}

	{
		bool got_size;
		unsigned long file_size;

		m_tag_is_open = true;
		m_write_permission = write_permission;

		got_size = file_get_size(&m_file, &file_size);
		if (got_size && m_buffer)
		{
			bool success;

			m_buffer_size = MIN(file_size, k_max_buffer_size);

			success = file_read_from_position(&m_file, 0, m_buffer_size, true, m_buffer);
			if (!success)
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
	bool created = false;
	bool success = false;

	close();
	tag_file_get_file_reference(&m_file, group_tag, name);
	file_create_parent_directories_if_not_present(&m_file);

	if (!file_read_only(&m_file))
	{
		if (file_create(&m_file))
		{
			created = true;
		}
		else
		{
			char namebuf[k_maximum_filename_length];

			error(_error_silent, c_string_resource(0x102d).c_str(), c_string_converter(file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide()); // "couldn't create tag file '%s'"
		}
	}
	else
	{
		char namebuf[k_maximum_filename_length];

		error(_error_silent, c_string_resource(0x102e).c_str(), c_string_converter(file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide()); // "couldn't overwrite read-only tag file '%s'"
	}

	if (created)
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
		enable_byte_swapping_internal(false);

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

	match_assert(THIS_FILE, 342, group);
	match_assert(THIS_FILE, 343, m_tag_is_open);

	if (read_from_buffer_or_file(0, sizeof(m_header), fail_silently, &m_header))
	{
		tag_group *file_group;

		if (m_header.signature == TAG_HEADER_SIGNATURE_BYTE_SWAPPED)
		{
			enable_byte_swapping_internal(true);
		}
		else if (m_header.signature == TAG_HEADER_SIGNATURE ||
			m_header.signature == TAG_HEADER_SIGNATURE_USELESS_PADDING ||
			m_header.signature == TAG_HEADER_SIGNATURE_OLD_STRING_IDS ||
			m_header.signature == TAG_HEADER_SIGNATURE_BROKEN_FIELD_SETS)
		{
			enable_byte_swapping_internal(false);
		}
		else
		{
			enable_byte_swapping_internal(true);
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
						char namebuf[k_maximum_filename_length];

						error(_error_silent, c_string_resource(0x102f).c_str(), c_string_converter(file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide()); // "the tag '%s' was a new version"
					}
				}
				else if (tag_file_report_error(fail_silently, result_code, _tag_file_open_bad_version))
				{
					error(_error_silent, c_string_resource(0x1030).c_str(), c_string_converter(group->name).get_wide(), c_string_converter(m_name).get_wide()); // "the %s tag '%s' was an old version"
				}
			}
			else
			{
				tag_file_report_error(fail_silently, result_code, _tag_file_open_corrupt);
				error(_error_silent, c_string_resource(0x1031).c_str(), c_string_converter(m_name).get_wide(), c_string_converter(file_group->name).get_wide(), c_string_converter(group->name).get_wide()); // "the tag '%s' was the wrong group type ('%s' instead of '%s')"
			}
		}
		else
		{
			char namebuf[k_maximum_filename_length];

			tag_file_report_error(fail_silently, result_code, _tag_file_open_corrupt);
			error(_error_silent, c_string_resource(0x1032).c_str(), c_string_converter(group->name).get_wide(), c_string_converter(m_name).get_wide(), c_string_converter(file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide()); // "the %s tag '%s' (%s) had an invalid tag_file_header"
		}
	}
	else
	{
		char namebuf[k_maximum_filename_length];

		tag_file_report_error(fail_silently, result_code, _tag_file_open_corrupt);
		error(_error_silent, c_string_resource(0x1033).c_str(), c_string_converter(group->name).get_wide(), c_string_converter(m_name).get_wide(), c_string_converter(file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide()); // "couldn't read tag_file_header from the %s tag '%s' (%s)"
	}

	return success;
}

bool c_single_tag_file::write_header_internal(tag_header *header)
{
	bool success;

	match_assert(THIS_FILE, 460, m_tag_is_open);
	match_assert(THIS_FILE, 463, !needs_byteswapping());

	success = file_write_to_position(&m_file, 0, sizeof(*header), header);
	csmemmove(&m_header, header, sizeof(m_header));

	return success;
}

bool c_single_tag_file::read(long position, long size, bool fail_silently, void *buffer)
{
	bool success = false;

	g_single_tag_file_stop_watch.start();
	match_assert(THIS_FILE, 488, m_tag_is_open);

	success = read_from_buffer_or_file(position + sizeof(tag_header), size, fail_silently, buffer);

	if (!success && !fail_silently)
	{
		char namebuf[k_maximum_filename_length];

		error(_error_silent, c_string_resource(0x1034).c_str(), size, position, c_string_converter(file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide()); // "couldn't read #%d bytes from offset #%d in local tag '%s'"
		m_read_failed = true;
	}

	g_single_tag_file_stop_watch.hold();

	return success;
}

bool c_single_tag_file::write(long position, long size, void *buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 544, m_tag_is_open);
	match_assert(THIS_FILE, 545, m_write_permission);

	if (file_write_to_position(&m_file, position + sizeof(tag_header), size, buffer))
	{
		crc_checksum_buffer(&m_header.checksum, buffer, size);
		success = true;
	}
	else
	{
		char namebuf[k_maximum_filename_length];

		error(_error_silent, c_string_resource(0x1035).c_str(), position, size, c_string_converter(file_reference_get_name(&m_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), namebuf)).get_wide()); // "couldn't write #%d bytes to offset #%d in local tag '%s'"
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
		void const *address = offset_pointer(m_buffer, position);

		csmemcpy(buffer, address, size);
	}
	else
	{
		success = file_read_from_position(&m_file, position, size, fail_silently, buffer);
	}

	return success;
}
