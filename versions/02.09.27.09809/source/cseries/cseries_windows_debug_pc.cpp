/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug_pc.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "cseries/upload_debug.h"
#include "cseries/xbox_minidump.h"
#include "memory/static_arrays.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"
#include <dbghelp.h>
#include <stdlib.h>

/* ---------- constants */

enum
{
	k_maximum_crash_related_files = 64,
	k_minidump_copy_buffer_size = 0x8000,
	k_minidump_memory_descriptor_count = 5120
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\cseries\\cseries_windows_debug_pc.cpp"

#define MINIDUMP_FILE_PATH ".\\minidump.dmp"

/* ---------- types */

typedef BOOL (WINAPI *minidump_write_dump_proc)(HANDLE process, DWORD process_id, HANDLE file, MINIDUMP_TYPE dump_type,
	MINIDUMP_EXCEPTION_INFORMATION *exception_information, void *user_stream_information, void *callback_information);

/* ---------- prototypes */

bool open_minidump(char const *file_name, s_file_reference *out_file);
bool create_temporary_minidump(s_file_reference *out_file);
static void write_memory_blocks_to_minidump(s_file_reference *file, c_minidump_stream *stream, long memory_block_count, unsigned long descriptors_position);

/* ---------- globals */

char const *k_temporary_minidump_file_path = ".\\minidump_temp.dmp";

static c_static_stack<c_static_string<256>, k_maximum_crash_related_files> g_crash_related_files;

/* ---------- public code */

bool create_windows_minidump(_EXCEPTION_POINTERS *exception_pointers, bool interactive)
{
	bool success = false;
	char const *result_message = NULL;
	s_file_reference minidump_file;
	s_file_reference stream_file;
	minidump_write_dump_proc minidump_write_dump;

	if (file_reference_create_from_path(&minidump_file, MINIDUMP_FILE_PATH, false) && file_exists(&minidump_file))
	{
		file_delete(&minidump_file);
	}

	if (file_reference_create_from_path(&stream_file, k_crash_minidump_memory_stream_file_path, false) && file_exists(&stream_file))
	{
		file_delete(&stream_file);
	}

	minidump_write_dump = (minidump_write_dump_proc)get_library_procedure("dbghelp.dll", "MiniDumpWriteDump");
	if (minidump_write_dump)
	{
		char file_name[MAX_PATH];
		char message[MAX_PATH];

		csstrnzcpy(file_name, MINIDUMP_FILE_PATH, sizeof(file_name));

		if (!interactive
			|| MessageBox(NULL, "Something bad happened in your program, would you like to save a diagnostic file?", "Uh oh...", MB_YESNO) == IDYES)
		{
			HANDLE file = CreateFile(file_name, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

			if (file != INVALID_HANDLE_VALUE)
			{
				MINIDUMP_EXCEPTION_INFORMATION exception_information;
				MINIDUMP_TYPE dump_type;
				bool include_runtime_state = true;
				bool include_game_state = true;
				bool include_debug_memory = true;

				if (strncmp(shell_get_target(), "guerilla", 8) == 0)
				{
					dump_type = MiniDumpWithFullMemory;
					include_debug_memory = false;
					include_runtime_state = false;
					include_game_state = false;
				}
				else
				{
					dump_type = MiniDumpWithDataSegs;
				}

				exception_information.ThreadId = GetCurrentThreadId();
				exception_information.ExceptionPointers = exception_pointers;
				exception_information.ClientPointers = FALSE;

				if (minidump_write_dump(GetCurrentProcess(), GetCurrentProcessId(), file, dump_type, exception_pointers ? &exception_information : NULL, NULL, NULL))
				{
					csnzprintf(message, sizeof(message), "Saved dump file to '%s'", file_name);
					success = true;
				}
				else
				{
					csnzprintf(message, sizeof(message), "Failed to save dump file to '%s' (error %d)", file_name, GetLastError());
				}

				result_message = message;
				CloseHandle(file);

				if (success && (include_debug_memory || include_runtime_state || include_game_state))
				{
					long memory_block_count = 0;

					if (include_debug_memory)
					{
						memory_block_count = debug_memory_get_minidump_block_count();
					}
					if (include_runtime_state)
					{
						memory_block_count++;
					}
					if (include_game_state)
					{
						memory_block_count++;
					}

					c_minidump_stream stream(k_crash_minidump_memory_stream_file_path, memory_block_count);

					if (include_debug_memory)
					{
						debug_memory_write_to_minidump_stream(&stream);
					}
					if (include_runtime_state)
					{
						long buffer_size = 0;
						void const *buffer = runtime_state_get_buffer_address(&buffer_size);

						stream.write_memory_block_to_stream(buffer, buffer_size);
					}
					if (include_game_state)
					{
						long buffer_size = 0;
						void const *buffer = game_state_get_buffer_address(&buffer_size);

						stream.write_memory_block_to_stream(buffer, buffer_size);
					}
				}
			}
			else
			{
				csnzprintf(message, sizeof(message), "Failed to create dump file '%s' (error %d)", file_name, GetLastError());
				result_message = message;
			}
		}
	}
	else
	{
		result_message = "can't dump";
	}

	if (interactive && result_message)
	{
		MessageBox(NULL, result_message, "Well...", MB_OK);
	}

	return success;
}

void upload_crash_related_files_complete(void)
{
}

bool open_minidump(char const *file_name, s_file_reference *out_file)
{
	bool success = false;

	if (file_name && out_file)
	{
		char message[MAX_PATH] = "";

		if (!file_reference_create_from_path(out_file, file_name, false))
		{
			csnzprintf(message, sizeof(message), "Failed to create minidump file reference (%s)", file_name);
		}
		else if (!file_exists(out_file))
		{
			csnzprintf(message, sizeof(message), "%s does not exist, cannot inject memory streams", file_name);
		}
		else
		{
			unsigned long file_open_error = 0;

			success = file_open(out_file, FLAG(_permission_read_bit), &file_open_error);
			if (!success)
			{
				csnzprintf(message, sizeof(message), "Failed to open %s, cannot inject memory streams", file_name);
			}
		}
	}

	return success;
}

bool create_temporary_minidump(s_file_reference *out_file)
{
	bool success = false;

	if (file_reference_create_from_path(out_file, k_temporary_minidump_file_path, false))
	{
		unsigned long file_open_error = 0;

		if (file_exists(out_file))
		{
			file_delete(out_file);
		}

		if (file_create(out_file) && file_open(out_file, FLAG(_permission_write_bit), &file_open_error))
		{
			success = true;
		}
	}

	return success;
}

/* The descriptors are written in groups, each time after the blocks that they describe. */
static void write_memory_blocks_to_minidump(s_file_reference *file, c_minidump_stream *stream, long memory_block_count, unsigned long descriptors_position)
{
	MINIDUMP_MEMORY_DESCRIPTOR descriptors[k_minidump_memory_descriptor_count] = { 0 };
	long descriptor_count = 0;
	long remaining_count = memory_block_count;
	long group_count = MIN(remaining_count, k_minidump_memory_descriptor_count);

	for (long memory_block_index = 0; memory_block_index < memory_block_count; memory_block_index++)
	{
		long memory_block_size = 0;
		__int64 address = 0;
		void *memory_block;

		if (descriptor_count >= group_count)
		{
			unsigned long position;

			descriptor_count = 0;
			position = file_get_position(file);
			file_set_position(file, descriptors_position, true);
			file_write(file, group_count * sizeof(MINIDUMP_MEMORY_DESCRIPTOR), descriptors);
			descriptors_position = file_get_position(file);
			file_set_position(file, position, true);
			remaining_count -= group_count;
			group_count = MIN(k_minidump_memory_descriptor_count, remaining_count);
		}

		memory_block = stream->read_memory_from_stream(&memory_block_size, &address);
		descriptors[descriptor_count].StartOfMemoryRange = address;
		descriptors[descriptor_count].Memory.Rva = file_get_position(file);
		descriptors[descriptor_count].Memory.DataSize = memory_block_size;
		file_write(file, memory_block_size, memory_block);
		descriptor_count++;
	}

	if (descriptor_count)
	{
		unsigned long position = file_get_position(file);

		file_set_position(file, descriptors_position, true);
		file_write(file, group_count * sizeof(MINIDUMP_MEMORY_DESCRIPTOR), descriptors);
		descriptors_position = file_get_position(file);
		file_set_position(file, position, true);
	}
}

/* Moves the memory list of the minidump to its end, where the blocks of the stream follow it. */
void minidump_inject_memory_stream(char const *minidump_file_name, char const *memory_stream_file_name)
{
	s_file_reference minidump_file;
	s_file_reference temporary_file;
	bool opened = open_minidump(minidump_file_name, &minidump_file);
	char message[MAX_PATH] = "";

	if (!opened)
	{
		csnzprintf(message, sizeof(message), "Failed to open minidump, cannot inject memory");
	}
	else
	{
		MINIDUMP_HEADER header = { 0 };
		unsigned long file_size = 0;

		if (!file_get_size(&minidump_file, &file_size))
		{
			csnzprintf(message, sizeof(message), "Failed to get minidump file size");
			goto done;
		}

		if (!create_temporary_minidump(&temporary_file))
		{
			csnzprintf(message, sizeof(message), "Failed to create temporary minidump");
			goto done;
		}

		file_read(&minidump_file, sizeof(header), false, &header);

		if (header.NumberOfStreams > 0)
		{
			long unused_stream_index = NONE;
			long memory_list_stream_index = NONE;
			MINIDUMP_DIRECTORY *directory = (MINIDUMP_DIRECTORY *)match_malloc(THIS_FILE, 376, header.NumberOfStreams * sizeof(MINIDUMP_DIRECTORY));

			if (directory)
			{
				unsigned long remaining_size;

				file_read(&minidump_file, header.NumberOfStreams * sizeof(MINIDUMP_DIRECTORY), false, directory);
				remaining_size = file_size - header.NumberOfStreams * sizeof(MINIDUMP_DIRECTORY) - sizeof(header);

				for (unsigned long stream_index = 0; stream_index < header.NumberOfStreams; stream_index++)
				{
					if (directory[stream_index].StreamType == UnusedStream)
					{
						unused_stream_index = stream_index;
					}
					else if (directory[stream_index].StreamType == MemoryListStream)
					{
						memory_list_stream_index = stream_index;
					}
				}

				if (unused_stream_index != NONE && memory_list_stream_index != NONE)
				{
					char buffer[k_minidump_copy_buffer_size] = "";
					MINIDUMP_DIRECTORY *unused_stream = &directory[unused_stream_index];
					MINIDUMP_DIRECTORY *memory_list_stream = &directory[memory_list_stream_index];
					c_minidump_stream stream(memory_stream_file_name);
					long memory_block_count = stream.get_memory_block_count();
					MINIDUMP_MEMORY_DESCRIPTOR empty_descriptor = { 0 };

					if (memory_block_count > 0)
					{
						/* an original bug: this memory is never freed */
						unsigned long *memory_list = (unsigned long *)calloc(memory_list_stream->Location.DataSize, 1);
						unsigned long position = file_get_position(&minidump_file);
						unsigned long descriptors_position;

						file_set_position(&minidump_file, memory_list_stream->Location.Rva, false);
						file_read(&minidump_file, memory_list_stream->Location.DataSize, false, memory_list);
						memory_list_stream->StreamType = UnusedStream;
						*memory_list += memory_block_count;
						unused_stream->StreamType = MemoryListStream;
						unused_stream->Location.DataSize = memory_list_stream->Location.DataSize + memory_block_count * sizeof(MINIDUMP_MEMORY_DESCRIPTOR);
						unused_stream->Location.Rva = file_size;

						file_write(&temporary_file, sizeof(header), &header);
						file_write(&temporary_file, header.NumberOfStreams * sizeof(MINIDUMP_DIRECTORY), directory);
						file_set_position(&minidump_file, position, false);

						while (remaining_size > 0)
						{
							unsigned long copy_size = MIN(k_minidump_copy_buffer_size, remaining_size);

							if (!file_read(&minidump_file, copy_size, true, buffer) || !file_write(&temporary_file, copy_size, buffer))
							{
								goto done;
							}

							remaining_size -= copy_size;
						}

						file_write(&temporary_file, memory_list_stream->Location.DataSize, memory_list);
						descriptors_position = file_get_position(&temporary_file);

						for (long memory_block_index = 0; memory_block_index < memory_block_count; memory_block_index++)
						{
							file_write(&temporary_file, sizeof(empty_descriptor), &empty_descriptor);
						}

						write_memory_blocks_to_minidump(&temporary_file, &stream, memory_block_count, descriptors_position);
					}
				}
				else
				{
					csnzprintf(message, sizeof(message), "Failed to find unused stream");
				}

				match_free(THIS_FILE, 488, directory);
			}
		}

done:
		file_close(&minidump_file);
		file_close(&temporary_file);
		file_delete(&minidump_file);
		file_rename(&temporary_file, minidump_file_name);
	}
}

/* the command "minidump inject memory streams" of tool */
void minidump_inject_memory_streams(char **arguments)
{
	minidump_inject_memory_stream(arguments[0], arguments[1]);
}

void crash_related_file_push(char const *file_name)
{
	if (!g_crash_related_files.full())
	{
		match_assert(THIS_FILE, 217, file_name);

		g_crash_related_files.get(g_crash_related_files.push())->set(file_name);
	}
}

void crash_related_file_pop(void)
{
	if (!g_crash_related_files.empty())
	{
		g_crash_related_files.pop();
	}
}

long upload_crash_related_files_start(long maximum_file_count, s_file_reference *out_file_list)
{
	long file_count = 0;
	c_static_string<256> file_path;
	char current_directory[256] = "";

	match_assert(THIS_FILE, 246, maximum_file_count > 0);
	match_assert(THIS_FILE, 247, out_file_list);

	GetCurrentDirectory(sizeof(current_directory), current_directory);

	while (!g_crash_related_files.empty() && file_count < maximum_file_count)
	{
		file_path.print("%s\\%s", current_directory, g_crash_related_files.get_top()->get_string());
		file_reference_create_from_path(&out_file_list[file_count], file_path.get_string(), false);
		g_crash_related_files.pop();
		file_count++;
	}

	return file_count;
}
