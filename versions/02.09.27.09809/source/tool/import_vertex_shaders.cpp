/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/import_vertex_shaders.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/files.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE ".\\import_vertex_shaders.cpp"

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
#define PLATFORM_TAG_DIRECTORY(xbox) ((xbox) ? "rasterizer\\vertex_shaders_xbox" : "rasterizer\\vertex_shaders_dx8")
#define PLATFORM_ASSEMBLER_OPTIONS(xbox) ((xbox) ? "-l" : "-t")

/* ---------- prototypes */

static void import_vertex_shader_tag(char const *temporary_directory, char const *name, char const *tag_name, word platform);
static void vertex_shaders_h(bool xbox);
static void vertex_shaders_cpp(bool xbox);
static void import_vertex_shader_tags(char const *source_directory_path, char const *temp_directory_path, char const *tag_directory_path);
static void import_vertex_shader_source(char const *source_directory, char const *temporary_directory, bool optimizations);

/* ---------- globals */

static bool vertex_shader_optimizations = true;
static unsigned long vertex_shader_sizes[k_maximum_vertex_shaders];
static char vertex_shader_names[k_maximum_vertex_shaders][k_vertex_shader_name_length];
static long vertex_shader_count;

/* ---------- public code */

void import_vertex_shaders(char **arguments)
{
	bool xbox = !strcmp(arguments[0], "xbox");
	char temp_directory_path[k_vertex_shader_path_length];
	char tag_directory_path[k_vertex_shader_path_length];
	char source_directory_path[k_vertex_shader_path_length];
	char clear_command[k_vertex_shader_name_length];
	FILE *vsh_prefs;

	csnzprintf(temp_directory_path, sizeof(temp_directory_path), "%s", PLATFORM_TEMPORARY_DIRECTORY(xbox));
	csnzprintf(tag_directory_path, sizeof(tag_directory_path), "%s", PLATFORM_TAG_DIRECTORY(xbox));
	csnzprintf(source_directory_path, sizeof(source_directory_path), "%s\\vertex_shaders_%s", PLATFORM_SOURCE_DIRECTORY(xbox), PLATFORM_NAME(xbox));

	match_vassert(THIS_FILE, 68, !strcmp(arguments[0], "xbox") || !strcmp(arguments[0], "pc"), "### FATAL_ERROR must specify 'xbox' or 'pc'");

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

	csnzprintf(clear_command, sizeof(clear_command), "erase /Q %s\\*.*", temp_directory_path);
	match_vassert(THIS_FILE, 101, !system(clear_command), "### FATAL_ERROR failed to clean shader directory - talk to cuban");

	if (xbox)
	{
		import_vertex_shader_tags(source_directory_path, temp_directory_path, tag_directory_path);
	}
	else
	{
		import_vertex_shader_source(source_directory_path, temp_directory_path, vertex_shader_optimizations);
	}
}

/* ---------- private code */

/* reads what _vertex_shader_import.py wrote: the classifications, their vertex attributes and their compiled shaders */
static void import_vertex_shader_tag(char const *temporary_directory, char const *name, char const *tag_name, word platform)
{
	char const *k_classification_names[] =
	{
		"world",
		"rigid",
		"rigid_boned",
		"skinned_1_bone",
		"skinned_2_bone",
		"skinned_3_bone",
		"skinned_4_bone",
		"screen",
		"parallel",
		"perpendicular",
		"vertical",
		"horizontal"
	};
	char output_file_name[k_vertex_shader_name_length];
	FILE *output_file;

	csnzprintf(output_file_name, sizeof(output_file_name), "%s\\%s.output", temporary_directory, name);
	output_file = fopen(output_file_name, "r");
	if (output_file)
	{
		long tag_index = tag_new(VERTEX_SHADER_DEFINITION_TAG, tag_name);

		if (tag_index != NONE)
		{
			long number_of_classifications = 0;
			c_vertex_shader_definition *definition = (c_vertex_shader_definition *)tag_get(VERTEX_SHADER_DEFINITION_TAG, tag_index);
			long classification_index;

			definition->set_platform(platform);
			fscanf(output_file, "%d\n", &number_of_classifications);

			for (classification_index = 0; classification_index < number_of_classifications; classification_index++)
			{
				char classification_name[k_vertex_shader_name_length];
				char path[k_vertex_shader_path_length];
				unsigned long compiled_shader[c_vertex_shader_classification::k_maximum_vertex_shader_size / sizeof(unsigned long)];
				c_vertex_shader_classification *classification;
				unsigned long shader_class;
				long attribute_count;
				long attribute_index;
				long number_of_shader_dwords;
				long shader_offset;
				FILE *fcode;
				long code_size;
				char *code;

				fscanf(output_file, "%s\n", classification_name);
				for (shader_class = 0; shader_class < NUMBEROF(k_classification_names); shader_class++)
				{
					if (!strcmp(k_classification_names[shader_class], classification_name))
					{
						if (shader_class >= definition->get_classification_count())
						{
							definition->set_classification_count(shader_class + 1);
						}

						break;
					}
				}
				match_assert(THIS_FILE, 183, shader_class<NUMBEROF(k_classification_names));

				classification = definition->get_classification(shader_class);
				classification->delete_vertex_attributes();

				fscanf(output_file, "%d\n", &attribute_count);
				for (attribute_index = 0; attribute_index < attribute_count; attribute_index++)
				{
					long attribute;
					long reg;

					fscanf(output_file, "%d %d\n", &attribute, &reg);
					match_assert(THIS_FILE, 195, reg==attribute_index);
					classification->add_vertex_attribute((word)attribute);
				}

				fscanf(output_file, "%d\n", &number_of_shader_dwords);
				for (shader_offset = 0; shader_offset < number_of_shader_dwords; shader_offset++)
				{
					fscanf(output_file, "%ud\n", &compiled_shader[shader_offset]);
				}

				csnzprintf(path, sizeof(path), "temp\\vertex_shaders_xbox\\%s__%s.vsh", name, k_classification_names[shader_class]);
				fcode = fopen(path, "rb");
				match_assert(THIS_FILE, 214, fcode);
				fseek(fcode, 0, SEEK_END);
				code_size = ftell(fcode);
				rewind(fcode);
				code = (char *)debug_malloc(code_size, 0, THIS_FILE, 218, NULL, NULL, NULL);
				fread(code, code_size, 1, fcode);
				code[code_size - 1] = '\0';
				fclose(fcode);

				classification->set_shader(compiled_shader, number_of_shader_dwords * sizeof(unsigned long), code, code_size - 1);
				match_free(THIS_FILE, 228, code);
			}

			tag_save(tag_index);
		}

		fclose(output_file);
	}
}

static void vertex_shaders_h(bool xbox)
{
	char path[k_vertex_shader_path_length];
	s_file_reference file;
	unsigned long error_code;

	csnzprintf(path, sizeof(path), "%s\\rasterizer_%s_vertex_shaders.h", PLATFORM_SOURCE_DIRECTORY(xbox), PLATFORM_NAME(xbox));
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
	s_file_reference file;
	unsigned long error_code;
	long total_size = 0;

	csnzprintf(path, sizeof(path), "%s\\rasterizer_%s_vertex_shaders.cpp", PLATFORM_SOURCE_DIRECTORY(xbox), PLATFORM_NAME(xbox));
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
			s_file_reference code_file;
			unsigned long size;
			byte *code;
			unsigned long offset;

			csnzprintf(name, sizeof(name), "%s\\%s%s", PLATFORM_TEMPORARY_DIRECTORY(xbox), vertex_shader_names[shader_index], VERTEX_SHADER_BINARY_EXTENSION);
			file_reference_create_from_path(&code_file, name, false);
			code = (byte *)file_read_into_memory(&code_file, &size);
			match_vassert(THIS_FILE, 401, code, "### FATAL_ERROR out of memory");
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

			match_free(THIS_FILE, 424, code);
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

static void import_vertex_shader_tags(char const *source_directory_path, char const *temp_directory_path, char const *tag_directory_path)
{
	s_find_file_data vertex_shader_find_file_data;
	s_file_reference directory;
	s_file_reference file;

	file_reference_create_from_path(&directory, source_directory_path, true);
	find_files_start(&vertex_shader_find_file_data, FLAG(_find_files_recursive_bit), &directory);
	while (find_files_next(&vertex_shader_find_file_data, &file, NULL))
	{
		char full_name_buffer[k_vertex_shader_name_length];
		char tag_name_buffer[k_vertex_shader_name_length];

		file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), full_name_buffer);
		file_reference_get_name(&file, FLAG(_name_filename_bit), tag_name_buffer);
		if (full_name_buffer[0] != '_')
		{
			char *extension = strstr(full_name_buffer, VERTEX_SHADER_COMBINED_SOURCE_EXTENSION);

			if (extension && !extension[strlen(VERTEX_SHADER_SOURCE_EXTENSION)])
			{
				char tag_file_name[k_vertex_shader_name_length];

				csnzprintf(tag_file_name, sizeof(tag_file_name), "%s\\%s", tag_directory_path, tag_name_buffer);
				if (!tag_file_read_only(VERTEX_SHADER_DEFINITION_TAG, tag_file_name))
				{
					char system_command[k_vertex_shader_command_length];

					csnzprintf(system_command, sizeof(system_command), "python %s\\_vertex_shader_import.py %s/%s %s", source_directory_path, source_directory_path, full_name_buffer, temp_directory_path);
					if (system(system_command))
					{
						match_vassert(THIS_FILE, 522, false, "### FATAL_ERROR couldn't launch python, or python failed - talk to cuban");
					}
					else
					{
						import_vertex_shader_tag(temp_directory_path, tag_name_buffer, tag_file_name, _vertex_shader_platform_xbox);
					}
				}
			}
		}
	}
	find_files_end(&vertex_shader_find_file_data);
}

static void import_vertex_shader_source(char const *source_directory, char const *temporary_directory, bool optimizations)
{
	bool success = true;
	char command[k_vertex_shader_command_length];
	char name[k_vertex_shader_name_length];
	long shader_index;

	// copy the source files to the temporary directory, and expand the combined ones there
	{
		s_find_file_data find_data;
		s_file_reference directory;
		s_file_reference file;

		file_reference_create_from_path(&directory, source_directory, true);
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
					s_file_reference destination_file;
					char path[k_vertex_shader_path_length];

					csnzprintf(path, sizeof(path), "%s\\%s", temporary_directory, name);
					success = success &&
						file_reference_create_from_path(&destination_file, path, false) &&
						file_create(&destination_file) &&
						file_open(&destination_file, FLAG(_permission_write_bit), &error_code) &&
						file_write(&destination_file, size, source) &&
						file_close(&destination_file);
					match_vassert(THIS_FILE, 587, success, "### FATAL_ERROR failed to copy vertex shader source - talk to cuban");
					match_free(THIS_FILE, 588, source);
				}

				extension = strstr(name, VERTEX_SHADER_COMBINED_SOURCE_EXTENSION);
				if (extension && !extension[strlen(VERTEX_SHADER_SOURCE_EXTENSION)])
				{
					csnzprintf(command, sizeof(command), "python %s\\_vertex_shader_expand.py %s/%s %s", source_directory, source_directory, name, temporary_directory);
					match_vassert(THIS_FILE, 612, !system(command), "### FATAL_ERROR couldn't launch python, or python failed - talk to cuban");
				}
			}
		}
		find_files_end(&find_data);
	}

	// collect the names of the shaders
	{
		s_find_file_data find_data;
		s_file_reference directory;
		s_file_reference file;

		file_reference_create_from_path(&directory, temporary_directory, true);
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
					match_vassert(THIS_FILE, 645, vertex_shader_count < k_maximum_vertex_shaders, "### FATAL_ERROR too many vertex shaders - talk to cuban");
					strncpy(vertex_shader_names[vertex_shader_count++], name, k_vertex_shader_name_length);
				}
			}
		}
		find_files_end(&find_data);
	}

	for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
	{
		csnzprintf(command, sizeof(command), "xsasm %s-nologo %s %s\\%s%s", optimizations ? "" : "-Od ", PLATFORM_ASSEMBLER_OPTIONS(false), PLATFORM_TEMPORARY_DIRECTORY(false), vertex_shader_names[shader_index], VERTEX_SHADER_SOURCE_EXTENSION);
		if (system(command))
		{
			error(_error_silent, "### ERROR failed to assemble vertex shader \"%s\"", vertex_shader_names[shader_index]);
			success = false;
		}
	}

	if (success)
	{
		vertex_shaders_h(false);
		vertex_shaders_cpp(false);
		printf("vertex shader import done!\n");
	}
	else
	{
		error(_error_silent, "### ERROR vertex shader import FAILED!");
	}
}

