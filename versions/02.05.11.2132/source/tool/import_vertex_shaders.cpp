/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/import_vertex_shaders.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "tag_files/files.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "import_vertex_shaders.cpp"

#define VERTEX_SHADER_PREFERENCES_FILE_NAME "vsh-prefs.txt"
#define VERTEX_SHADER_SOURCE_EXTENSION ".vsh"
#define VERTEX_SHADER_COMBINED_SOURCE_EXTENSION ".vsc"
#define VERTEX_SHADER_BINARY_EXTENSION ".xvu"

enum
{
	k_maximum_vertex_shaders = 512,
	k_vertex_shader_name_length = 256,
	k_vertex_shader_path_length = 512,
	k_vertex_shader_command_length = 2048,
	k_vertex_shader_bytes_per_line = 16
};

/* ---------- macros */

#define PLATFORM_NAME(xbox) ((xbox) ? "xbox" : "dx8")
#define PLATFORM_SOURCE_DIRECTORY(xbox) ((xbox) ? "source\\rasterizer\\xbox" : "source\\rasterizer\\dx8")
#define PLATFORM_TEMPORARY_DIRECTORY(xbox) ((xbox) ? "temp\\vertex_shaders_xbox" : "temp\\vertex_shaders_dx8")
#define PLATFORM_ASSEMBLER_OPTIONS(xbox) ((xbox) ? "-l" : "-t")

/* ---------- prototypes */

static void vertex_shaders_h(bool xbox);
static void vertex_shaders_cpp(bool xbox);

/* ---------- globals */

static bool vertex_shader_optimizations = true;
static unsigned long vertex_shader_sizes[k_maximum_vertex_shaders];
static char vertex_shader_names[k_maximum_vertex_shaders][k_vertex_shader_name_length];
static long vertex_shader_count;

/* ---------- public code */

void import_vertex_shaders(char **arguments)
{
	bool xbox = !strcmp(arguments[0], "xbox");
	bool success = true;
	char temp_directory_path[k_vertex_shader_path_length];
	char source_directory_path[k_vertex_shader_path_length];
	char clear_command[k_vertex_shader_command_length];
	char name[k_vertex_shader_name_length];
	FILE *vsh_prefs;
	long shader_index;

	_snprintf(temp_directory_path, sizeof(temp_directory_path), "%s", PLATFORM_TEMPORARY_DIRECTORY(xbox));
	_snprintf(source_directory_path, sizeof(source_directory_path), "%s\\vertex_shaders_%s", PLATFORM_SOURCE_DIRECTORY(xbox), PLATFORM_NAME(xbox));

	match_vassert(THIS_FILE, 56, !strcmp(arguments[0], "xbox") || !strcmp(arguments[0], "pc"), "### FATAL_ERROR must specify 'xbox' or 'pc'");

	vsh_prefs = fopen(VERTEX_SHADER_PREFERENCES_FILE_NAME, "r");
	if (vsh_prefs)
	{
		char tempbuf[1024];

		printf("loading vsh-prefs...\n");
		fgets(tempbuf, sizeof(tempbuf) - 1, vsh_prefs);
		if (strstr(tempbuf, "optimizations off"))
		{
			vertex_shader_optimizations = false;
			printf("-> disabling optimizations\n");
		}
		fclose(vsh_prefs);
	}

	_snprintf(name, sizeof(name), "erase /Q %s\\*.*", temp_directory_path);
	match_vassert(THIS_FILE, 89, !system(name), "### FATAL_ERROR failed to clean shader directory - talk to cuban");

	// copy the source files to the temporary directory, and expand the combined ones there
	{
		find_file_data find_data;
		file_reference directory;
		file_reference file;

		file_reference_create_from_path(&directory, source_directory_path, true);
		find_files_start(&find_data, FLAG(_find_files_recursive_bit), &directory);
		while (find_files_next(&find_data, &file, NULL))
		{
			file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
			if (name[0] != '_')
			{
				char *extension = strstr(name, VERTEX_SHADER_SOURCE_EXTENSION);

				if (extension && !extension[strlen(VERTEX_SHADER_SOURCE_EXTENSION)])
				{
					unsigned long size = 0;
					void *source = file_read_into_memory(&file, &size);
					unsigned long error_code = 0;
					file_reference destination_file;
					char path[k_vertex_shader_path_length];

					_snprintf(path, sizeof(path), "%s\\%s", temp_directory_path, name);
					success = success &&
						file_reference_create_from_path(&destination_file, path, false) &&
						file_create(&destination_file) &&
						file_open(&destination_file, FLAG(_permission_write_bit), &error_code) &&
						file_write(&destination_file, size, source) &&
						file_close(&destination_file);
					match_vassert(THIS_FILE, 132, success, "### FATAL_ERROR failed to copy vertex shader source - talk to cuban");
					match_free(THIS_FILE, 133, source);
				}

				extension = strstr(name, VERTEX_SHADER_COMBINED_SOURCE_EXTENSION);
				if (extension && !extension[strlen(VERTEX_SHADER_SOURCE_EXTENSION)])
				{
					_snprintf(clear_command, sizeof(clear_command), "python %s\\_vertex_shader_expand.py %s/%s %s", source_directory_path, source_directory_path, name, temp_directory_path);
					match_vassert(THIS_FILE, 157, !system(clear_command), "### FATAL_ERROR couldn't launch python, or python failed - talk to cuban");
				}
			}
		}
		find_files_end(&find_data);
	}

	// collect the names of the shaders
	{
		find_file_data find_data;
		file_reference directory;
		file_reference file;

		file_reference_create_from_path(&directory, temp_directory_path, true);
		find_files_start(&find_data, FLAG(_find_files_recursive_bit), &directory);
		while (find_files_next(&find_data, &file, NULL))
		{
			file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
			if (name[0] != '_')
			{
				char *extension = strstr(name, VERTEX_SHADER_SOURCE_EXTENSION);

				if (extension && !extension[strlen(VERTEX_SHADER_SOURCE_EXTENSION)])
				{
					*extension = '\0';
					match_vassert(THIS_FILE, 190, vertex_shader_count < k_maximum_vertex_shaders, "### FATAL_ERROR too many vertex shaders - talk to cuban");
					strncpy(vertex_shader_names[vertex_shader_count++], name, k_vertex_shader_name_length - 1);
				}
			}
		}
		find_files_end(&find_data);
	}

	for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
	{
		_snprintf(clear_command, sizeof(clear_command), "xsasm %s-nologo %s %s\\%s%s", vertex_shader_optimizations ? "" : "-Od ", PLATFORM_ASSEMBLER_OPTIONS(xbox), PLATFORM_TEMPORARY_DIRECTORY(xbox), vertex_shader_names[shader_index], VERTEX_SHADER_SOURCE_EXTENSION);
		if (system(clear_command))
		{
			error(_error_silent, "### ERROR failed to assemble vertex shader \"%s\"", vertex_shader_names[shader_index]);
			success = false;
		}
	}

	if (success)
	{
		vertex_shaders_h(xbox);
		vertex_shaders_cpp(xbox);
		printf("vertex shader import done!\n");
	}
	else
	{
		error(_error_silent, "### ERROR vertex shader import FAILED!");
	}
}

/* ---------- private code */

static void vertex_shaders_h(bool xbox)
{
	char path[k_vertex_shader_path_length];
	file_reference file;
	unsigned long error_code;

	_snprintf(path, sizeof(path), "%s\\rasterizer_%s_vertex_shaders.h", PLATFORM_SOURCE_DIRECTORY(xbox), PLATFORM_NAME(xbox));
	if (file_reference_create_from_path(&file, path, false) && file_open(&file, FLAG(_permission_write_bit), &error_code))
	{
		long shader_index;

		if (xbox)
		{
			file_printf(&file, "/*\n");
			file_printf(&file, "RASTERIZER_XBOX_VERTEX_SHADERS.H\n");
			file_printf(&file, "December 6, 2000 12:15:09 PM\n");
			file_printf(&file, "\ttemplate created.\n");
			file_printf(&file, "*/\n");
			file_printf(&file, "\n");
			file_printf(&file, "#include \"cseries\\platform.h\"\n");
			file_printf(&file, "#ifdef XBOX\n");
			file_printf(&file, "\n");
			file_printf(&file, "#ifndef __RASTERIZER_XBOX_VERTEX_SHADERS_H__\n");
			file_printf(&file, "#define __RASTERIZER_XBOX_VERTEX_SHADERS_H__\n");
		}
		else
		{
			file_printf(&file, "/*\n");
			file_printf(&file, "RASTERIZER_DX8_VERTEX_SHADERS.H\n");
			file_printf(&file, "December 6, 2000 12:15:09 PM\n");
			file_printf(&file, "\ttemplate created.\n");
			file_printf(&file, "*/\n");
			file_printf(&file, "\n");
			file_printf(&file, "#include \"cseries\\platform.h\"\n");
			file_printf(&file, "#ifndef xbox\n");
			file_printf(&file, "\n");
			file_printf(&file, "#ifndef __RASTERIZER_DX8_VERTEX_SHADERS_H__\n");
			file_printf(&file, "#define __RASTERIZER_DX8_VERTEX_SHADERS_H__\n");
		}
		file_printf(&file, "#pragma once\n");
		file_printf(&file, "\n");
		file_printf(&file, "enum // vertex shaders\n");
		file_printf(&file, "{\n");
		for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
		{
			file_printf(&file, "\t/*%03d*/_vertex_shader_%s,\n", shader_index, vertex_shader_names[shader_index]);
		}
		file_printf(&file, "\tNUMBER_OF_VERTEX_SHADERS\n");
		file_printf(&file, "};\n");
		file_printf(&file, "\n");
		file_printf(&file, "struct vertex_shader_desc\n");
		file_printf(&file, "{\n");
		file_printf(&file, "\tconst unsigned long *declaration;\n");
		file_printf(&file, "\tconst unsigned long *code;\n");
		file_printf(&file, "\tunsigned long handle;\n");
		file_printf(&file, "\tunsigned long size;\n");
		file_printf(&file, "\tunsigned long vertex_declaration_index;\n");
		file_printf(&file, "};\n");
		file_printf(&file, "\n");
		file_printf(&file, "extern struct vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];\n");
		file_printf(&file, "\n");
		if (xbox)
		{
			file_printf(&file, "#endif // __RASTERIZER_XBOX_VERTEX_SHADERS_H__\n");
			file_printf(&file, "\n");
			file_printf(&file, "#endif // xbox\n");
		}
		else
		{
			file_printf(&file, "#endif // __RASTERIZER_DX8_VERTEX_SHADERS_H__\n");
			file_printf(&file, "\n");
			file_printf(&file, "#endif // xbox\n");
		}

		file_close(&file);
	}
	else
	{
		error(_error_silent, "### ERROR failed to create vertex shader header file\n(maybe you haven't checked out the file?)");
	}
}

static void vertex_shaders_cpp(bool xbox)
{
	char path[k_vertex_shader_path_length];
	file_reference file;
	unsigned long error_code;
	long total_size = 0;

	_snprintf(path, sizeof(path), "%s\\rasterizer_%s_vertex_shaders.cpp", PLATFORM_SOURCE_DIRECTORY(xbox), PLATFORM_NAME(xbox));
	if (file_reference_create_from_path(&file, path, false) && file_open(&file, FLAG(_permission_write_bit), &error_code))
	{
		long shader_index;

		if (xbox)
		{
			file_printf(&file, "/*\n");
			file_printf(&file, "RASTERIZER_XBOX_VERTEX_SHADERS.CPP\n");
			file_printf(&file, "*/\n");
			file_printf(&file, "\n");
			file_printf(&file, "#include \"cseries\\platform.h\"\n");
			file_printf(&file, "#ifdef XBOX\n");
			file_printf(&file, "#include \"rasterizer\\xbox\\rasterizer_xbox.h\"\n");
			file_printf(&file, "\n");
		}
		else
		{
			file_printf(&file, "/*\n");
			file_printf(&file, "RASTERIZER_DX8_VERTEX_SHADERS.CPP\n");
			file_printf(&file, "*/\n");
			file_printf(&file, "\n");
			file_printf(&file, "#include \"cseries\\platform.h\"\n");
			file_printf(&file, "#ifndef xbox\n");
			file_printf(&file, "#include \"rasterizer\\dx8\\rasterizer_dx8.h\"\n");
			file_printf(&file, "\n");
		}

		for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
		{
			char name[k_vertex_shader_name_length];
			file_reference code_file;
			unsigned long size;
			byte *code;
			unsigned long offset;

			_snprintf(name, sizeof(name), "%s\\%s%s", PLATFORM_TEMPORARY_DIRECTORY(xbox), vertex_shader_names[shader_index], VERTEX_SHADER_BINARY_EXTENSION);
			file_reference_create_from_path(&code_file, name, false);
			code = (byte *)file_read_into_memory(&code_file, &size);
			match_vassert(THIS_FILE, 408, code, "### FATAL_ERROR out of memory");
			vertex_shader_sizes[shader_index] = size;

			file_printf(&file, "static const unsigned long vertex_shader_code_%s[]=\n", vertex_shader_names[shader_index]);
			file_printf(&file, "{\n");
			for (offset = 0; offset < size; offset += k_vertex_shader_bytes_per_line)
			{
				long line_offset;

				file_printf(&file, "\t");
				for (line_offset = 0; line_offset < k_vertex_shader_bytes_per_line && offset + line_offset < size; line_offset += sizeof(unsigned long))
				{
					file_printf(&file, "0x%08lx, ", *(unsigned long *)&code[offset + line_offset]);
				}
				file_printf(&file, "\n");
			}
			file_printf(&file, "};\n");
			file_printf(&file, "\n");

			match_free(THIS_FILE, 431, code);
			printf("%s (%d bytes)\n", vertex_shader_names[shader_index], size);
			total_size += size;
		}

		file_printf(&file, "struct vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS]=\n");
		file_printf(&file, "{\n");
		for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
		{
			file_printf(&file, "\t{ NULL, vertex_shader_code_%s, NONE, %d, NONE },\n", vertex_shader_names[shader_index], vertex_shader_sizes[shader_index]);
		}
		file_printf(&file, "};\n");
		file_printf(&file, "\n");
		printf("total: %d vertex shaders (%d bytes)\n", vertex_shader_count, total_size);

		if (xbox)
		{
			file_printf(&file, "#endif // xbox\n");
		}
		else
		{
			file_printf(&file, "#endif // xbox\n");
		}

		file_close(&file);
	}
	else
	{
		error(_error_silent, "### ERROR failed to create vertex shader source file\n(maybe you haven't checked out the file?)");
	}
}
