/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/data_compress.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "tool/dump_binary_to_text.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\dump_binary_to_text.cpp"

/* ---------- prototypes */

void write_binary_as_text(byte const *data, unsigned long size, char const *path);
void write_compressed_binary_as_text(void *data, unsigned long size, char const *header, char const *name, char const *path);

/* ---------- code */

void write_binary_as_text(byte const *data, unsigned long size, char const *path)
{
	FILE *output = NULL;

	if (fopen_s(&output, path, "w") == 0)
	{
		byte const *source = data;

		fprintf(output, "{");
		for (unsigned long index = 0; index < size; index++)
		{
			if (index % 8 == 0)
			{
				fprintf(output, "\n\t/*%08x*/", index);
			}
			fprintf(output, "0x%x, ", *source++);
		}
		fprintf(output, "\n};\n");
		if (output)
		{
			fclose(output);
		}
	}
}

void write_compressed_binary_as_text(void *data, unsigned long size, char const *header, char const *name, char const *path)
{
	byte *compressed_data = (byte *)match_malloc(THIS_FILE, 45, size);

	if (compressed_data)
	{
		unsigned long compressed_size = size;

		if (data_compress(data, size, compressed_data, &compressed_size, size))
		{
			FILE *output = NULL;

			if (fopen_s(&output, path, "w") == 0)
			{
				byte *source = compressed_data;

				if (header)
				{
					fprintf(output, "%s\n", header);
				}
				fprintf(output, "const dword %s_uncompressed_size= %d;\n", name, size);
				fprintf(output, "const byte %s_compressed_data[]= {", name);
				for (unsigned long index = 0; index < compressed_size; index++)
				{
					if (index % 8 == 0)
					{
						fprintf(output, "\n\t/*%08x*/", index);
					}
					fprintf(output, "0x%x, ", *source++);
				}
				fprintf(output, "\n};\n");
				if (output)
				{
					fclose(output);
				}
			}
		}
		match_free(THIS_FILE, 83, compressed_data);
	}
}

void dump_binary(char **arguments)
{
	s_file_reference binary_file;
	unsigned long size;
	void *data;

	file_reference_create_from_path(&binary_file, arguments[0], false);
	data = file_read_into_memory(&binary_file, &size);
	if (data)
	{
		write_binary_as_text((byte const *)data, size, arguments[1]);
		match_free(THIS_FILE, 102, data);
	}
}

/* the import class is still there, but it does nothing in 2007 */
void dump_tiff_to_header(wchar_t **arguments)
{
}
