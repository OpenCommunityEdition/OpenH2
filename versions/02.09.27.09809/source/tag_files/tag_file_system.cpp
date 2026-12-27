/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_file_system.h"
#include "tag_files/tag_files_sync_host_target.h"
#include "toolbox/simple_persist_streams.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_file_system.cpp"

/* ---------- code */

bool tag_file_system_read_index(
	c_persist_stream *persist_stream,
	s_tag_file_system_header *header,
	void **out_tag_file_index)
{
	bool success;

	match_assert(THIS_FILE, 20, persist_stream);
	match_assert(THIS_FILE, 21, header);
	match_assert(THIS_FILE, 22, out_tag_file_index);

	success = false;
	if (persist_stream->read(header, sizeof(*header)) &&
		header->signature == TAG_FILE_SYSTEM_SIGNATURE &&
		header->version == TAG_FILE_SYSTEM_VERSION)
	{
		c_relative_persist_stream index_stream(persist_stream, header->index_offset, header->index_size);

		*out_tag_file_index = tag_file_index_load_from_stream(&index_stream);
		if (*out_tag_file_index)
		{
			success = true;
		}
	}

	return success;
}

#ifdef TAG_BUILD

bool tag_file_system_matches_target(
	void const *tag_file_index,
	c_sync_target *target,
	char const *file_name)
{
	s_tag_file_system_header header;
	unsigned long size_read;
	bool result = false;

	if (target->read_file(file_name, 0, &header, sizeof(header), &size_read))
	{
		result = tag_file_index_matches_target(tag_file_index, target, header.index_offset, file_name);
	}

	return result;
}

#endif
