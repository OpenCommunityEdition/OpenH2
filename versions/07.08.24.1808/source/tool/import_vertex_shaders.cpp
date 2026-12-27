/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/import_vertex_shaders.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_vertex_shaders.cpp"

#define VERTEX_SHADER_PREFERENCES_FILE_NAME "vsh-prefs.txt"
#define VERTEX_SHADER_SOURCE_EXTENSION ".vsh"
#define VERTEX_SHADER_COMBINED_SOURCE_EXTENSION ".vsc"
#define VERTEX_SHADER_SOURCE_DIRECTORY "source\\rasterizer\\dx9"
#define VERTEX_SHADER_TEMPORARY_DIRECTORY "temp\\vertex_shaders_dx9"
#define VERTEX_SHADER_TAG_DIRECTORY "rasterizer\\vertex_shaders_dx9"

enum
{
	k_maximum_vertex_shaders = 1024,
	k_maximum_vertex_shader_errors = 100,
	k_vertex_shader_name_length = 256,
	k_vertex_shader_path_length = 512,
	k_vertex_shader_command_length = 2048,
	k_vertex_shader_error_length = 512,
	k_vertex_shader_longs_per_line = 4,
	k_hardcoded_vertex_shader_prefix_length = 3 // HC_
};

/* ---------- prototypes */

static unsigned long read_output_swizzles(FILE *file);
static bool set_output_swizzles(char const *name, c_vertex_shader_definition *definition, unsigned long output_swizzles);
static bool output_swizzle_is_valid(unsigned long swizzle);
static void import_vertex_shaders_for_platform(long platform, char const *name);
static bool import_vertex_shader_tag(char const *temporary_directory, char const *name, char const *tag_name, long platform);
static char const *get_platform_name(long platform);
static void vertex_shaders_h(s_file_reference *file);
static void vertex_shaders_cpp(s_file_reference *file);

/* ---------- globals */

static bool vertex_shader_optimizations = true;
static long swizzle_components[] = { 0, 1, 2, 3 };
static char const *output_register_names[] = { "oT0", "oT1", "oT2", "oT3", "oD0", "oD1" };
static long output_register_first_components[] = { 8, 12, 16, 20, 0, 4 };

static unsigned long vertex_shader_sizes[k_maximum_vertex_shaders];
static char vertex_shader_names[k_maximum_vertex_shaders][k_vertex_shader_name_length];
static long vertex_shader_count;
static char vertex_shader_errors[k_maximum_vertex_shader_errors][k_vertex_shader_error_length];

/* ---------- public code */

/* only the shaders with arguments[0] in their name */
void import_vertex_shaders(char **arguments)
{
	long platform = _vertex_shader_platform_pc;

	import_vertex_shaders_for_platform(platform, arguments[0]);
}

void import_all_vertex_shaders(char **arguments)
{
	long platform = _vertex_shader_platform_pc;

	import_vertex_shaders_for_platform(platform, NULL);
}

/* ---------- private code */

/* reads lines such as "oT0.rgb": the components of the output registers that a shader writes */
static unsigned long read_output_swizzles(FILE *file)
{
	long num_swizzle_lines;
	unsigned long output_swizzles = 0;
	long line_index;

	fscanf(file, "%d\n", &num_swizzle_lines);

	for (line_index = 0; line_index < num_swizzle_lines; line_index++)
	{
		char line[80];
		long register_index;
		long first_component;
		char const *character;

		fgets(line, sizeof(line), file);
		register_index = line[2] - '0';
		first_component = 0;

		if (line[1] == 'T')
		{
			switch (register_index)
			{
			case 0:
				first_component = 8;
				break;

			case 1:
				first_component = 12;
				break;

			case 2:
				first_component = 16;
				break;

			case 3:
				first_component = 20;
				break;

			default:
				match_assert(THIS_FILE, 84, false);
				break;
			}
		}
		else if (line[1] == 'D')
		{
			switch (register_index)
			{
			case 0:
				first_component = 0;
				break;

			case 1:
				first_component = 4;
				break;
			}
		}
		else
		{
			match_assert(THIS_FILE, 98, false);
		}

		for (character = &line[4]; *character; character++)
		{
			long component = NONE;

			switch (*character)
			{
			case 'r':
				component = 0;
				break;

			case 'g':
				component = 1;
				break;

			case 'b':
				component = 2;
				break;

			case 'a':
				component = 3;
				break;
			}

			if (component != NONE)
			{
				output_swizzles |= FLAG(first_component + component);
			}
		}
	}

	return output_swizzles;
}

static bool set_output_swizzles(char const *name, c_vertex_shader_definition *definition, unsigned long output_swizzles)
{
	bool success = true;
	unsigned long register_index;

	definition->clear_output_swizzles();

	for (register_index = 0; register_index < NUMBEROF(output_register_names); register_index++)
	{
		long first_component = output_register_first_components[register_index];
		unsigned long component_index;

		if (!output_swizzle_is_valid((output_swizzles >> first_component) & 0xF))
		{
			error(_error_silent, c_string_resource(3111).c_str(), c_string_converter(name).get_wide(), c_string_converter(output_register_names[register_index]).get_wide());
			success = false;
		}

		for (component_index = 0; component_index < NUMBEROF(swizzle_components); component_index++)
		{
			long component = swizzle_components[component_index];
			unsigned long flag = FLAG(first_component + component);

			if (output_swizzles & flag)
			{
				definition->add_output_swizzle(first_component, component);
			}
		}
	}

	return success;
}

/* nothing, r, rg, rgb or rgba */
static bool output_swizzle_is_valid(unsigned long swizzle)
{
	return swizzle == 0 || swizzle == 1 || swizzle == 3 || swizzle == 7 || swizzle == 15;
}

/* reads what _vertex_shader_import.py wrote: the classifications, their output swizzles and their compiled shaders */
static bool import_vertex_shader_tag(char const *temporary_directory, char const *name, char const *tag_name, long platform)
{
	bool success = true;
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
	unsigned long compiled_shader[c_vertex_shader_classification::k_maximum_vertex_shader_size / sizeof(unsigned long)];
	FILE *output_file;

	csnzprintf(output_file_name, sizeof(output_file_name), "%s\\%s.output", temporary_directory, name);
	output_file = NULL;
	fopen_s(&output_file, output_file_name, "r");

	if (output_file)
	{
		long tag_index = tag_new(VERTEX_SHADER_DEFINITION_TAG, tag_name);

		if (tag_index != NONE)
		{
			long number_of_classifications = 0;
			unsigned long output_swizzles = 0;
			c_vertex_shader_definition *definition = c_vertex_shader_definition::get_for_editing(tag_index);
			long classification_index;

			definition->set_platform((word)platform);
			fscanf(output_file, "%d\n", &number_of_classifications);

			for (classification_index = 0; classification_index < number_of_classifications; classification_index++)
			{
				char classification_name[k_vertex_shader_name_length];
				unsigned long shader_class;
				long number_of_shader_dwords;
				c_vertex_shader_classification *classification;
				unsigned long classification_output_swizzles;
				long shader_offset;
				char path[k_vertex_shader_path_length];
				FILE *fcode;

				fscanf(output_file, "%s\n", classification_name, sizeof(classification_name));

				for (shader_class = 0; shader_class < NUMBEROF(k_classification_names); shader_class++)
				{
					classification_name[sizeof(classification_name) - 1] = '\0';

					if (!strcmp(k_classification_names[shader_class], classification_name))
					{
						if (shader_class >= definition->get_classification_count())
						{
							definition->set_classification_count(shader_class + 1);
						}

						break;
					}
				}

				match_assert(THIS_FILE, 274, shader_class<NUMBEROF(k_classification_names));

				classification = definition->get_classification(shader_class);
				classification_output_swizzles = read_output_swizzles(output_file);

				if (classification_index == 0)
				{
					output_swizzles = classification_output_swizzles;
				}
				else if (output_swizzles != classification_output_swizzles)
				{
					error(_error_silent, c_string_resource(3112).c_str());
				}

				fscanf(output_file, "%d\n", &number_of_shader_dwords);

				for (shader_offset = 0; shader_offset < number_of_shader_dwords; shader_offset++)
				{
					fscanf(output_file, "%ud\n", &compiled_shader[shader_offset]);
				}

				csnzprintf(path, sizeof(path), "temp\\vertex_shaders_%s\\%s__%s.vsh", get_platform_name(platform), name, k_classification_names[shader_class]);
				fcode = NULL;
				fopen_s(&fcode, path, "rb");
				match_assert(THIS_FILE, 305, fcode);

				if (fseek(fcode, 0, SEEK_END) == 0)
				{
					long code_size = ftell(fcode);
					char *code;

					rewind(fcode);
					code = (char *)match_malloc(THIS_FILE, 311, code_size);
					fread(code, code_size, 1, fcode);
					code[code_size - 1] = '\0';
					fclose(fcode);

					classification->set_shader(compiled_shader, number_of_shader_dwords * sizeof(unsigned long), code, code_size - 1);
					match_free(THIS_FILE, 321, code);
				}
				else
				{
					fclose(fcode);
					fclose(output_file);
					error(_error_silent, c_string_resource(5186).c_str());

					return false;
				}
			}

			success = set_output_swizzles(name, definition, output_swizzles);
			tag_save(tag_index);
		}
		else
		{
			error(_error_silent, c_string_resource(3113).c_str());
			success = false;
		}

		fclose(output_file);
	}
	else
	{
		error(_error_silent, c_string_resource(3114).c_str());
		success = false;
	}

	return success;
}

/* shaders whose name begins with HC are hard-coded: they go into the source of the rasterizer and not into tags */
static void import_vertex_shaders_for_platform(long platform, char const *name)
{
	long const maximum_error_count = k_maximum_vertex_shader_errors;
	long error_count = 0;
	bool success = true;
	char temp_directory_path[k_vertex_shader_path_length];
	char tag_directory_path[k_vertex_shader_path_length];
	char source_directory_path[k_vertex_shader_path_length];
	FILE *vsh_prefs;
	char tempbuf[1024];
	char clear_command[k_vertex_shader_name_length];
	s_find_file_data vertex_shader_find_file_data;
	s_file_reference directory;
	s_file_reference file;

	csnzprintf(temp_directory_path, sizeof(temp_directory_path), "%s", VERTEX_SHADER_TEMPORARY_DIRECTORY);
	csnzprintf(tag_directory_path, sizeof(tag_directory_path), "%s", VERTEX_SHADER_TAG_DIRECTORY);
	csnzprintf(source_directory_path, sizeof(source_directory_path), "%s\\vertex_shaders_dx9", VERTEX_SHADER_SOURCE_DIRECTORY);

	vsh_prefs = NULL;
	fopen_s(&vsh_prefs, VERTEX_SHADER_PREFERENCES_FILE_NAME, "r");

	if (vsh_prefs)
	{
		wprintf(c_string_resource(3115).c_str());
		fgets(tempbuf, sizeof(tempbuf) - 1, vsh_prefs);

		if (strstr(tempbuf, "optimizations off"))
		{
			vertex_shader_optimizations = false;
			wprintf(c_string_resource(3116).c_str());
		}

		fclose(vsh_prefs);
	}

	csnzprintf(clear_command, sizeof(clear_command), "erase /Q %s\\*.*", temp_directory_path);

	if (system(clear_command))
	{
		match_vassert(THIS_FILE, 408, false, "### FATAL_ERROR failed to clean shader directory - talk to cuban");
	}

	file_reference_create_from_path(&directory, source_directory_path, true);
	find_files_start(&vertex_shader_find_file_data, 0, &directory);

	while (find_files_next(&vertex_shader_find_file_data, &file, NULL))
	{
		char full_name_buffer[k_vertex_shader_name_length];
		char tag_name_buffer[k_vertex_shader_name_length];

		file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), full_name_buffer);
		file_reference_get_name(&file, FLAG(_name_filename_bit), tag_name_buffer);

		if (full_name_buffer[0] != '_' && (!name || strstr(full_name_buffer, name)))
		{
			char *extension;
			bool hardcoded = full_name_buffer[0] == 'H' && full_name_buffer[1] == 'C';

			extension = strstr(full_name_buffer, VERTEX_SHADER_COMBINED_SOURCE_EXTENSION);

			if (extension && !extension[strlen(VERTEX_SHADER_SOURCE_EXTENSION)])
			{
				char tag_file_name[k_vertex_shader_name_length];

				csnzprintf(tag_file_name, sizeof(tag_file_name), "%s\\%s", tag_directory_path, tag_name_buffer);

				if (hardcoded || !tag_file_read_only(VERTEX_SHADER_DEFINITION_TAG, tag_file_name))
				{
					char system_command[k_vertex_shader_command_length];

					csnzprintf(system_command, sizeof(system_command), "python %s\\_vertex_shader_import.py %s %s/%s %s", source_directory_path, get_platform_name(platform), source_directory_path, full_name_buffer, temp_directory_path);

					if (system(system_command))
					{
						error(_error_silent, c_string_resource(3117).c_str());
						csnzprintf(vertex_shader_errors[error_count++], k_vertex_shader_error_length, "assembly failed: %s", full_name_buffer);

						if (error_count == maximum_error_count)
						{
							error(_error_silent, c_string_resource(3118).c_str());
							break;
						}
					}
					else if (hardcoded)
					{
						char *name_extension;

						match_vassert(THIS_FILE, 478, vertex_shader_count < k_maximum_vertex_shaders, "### FATAL_ERROR too many hardcoded vertex shaders - talk to jimge");
						strncpy_s(vertex_shader_names[vertex_shader_count], full_name_buffer, k_vertex_shader_name_length);
						name_extension = strrchr(vertex_shader_names[vertex_shader_count], '.');

						if (name_extension)
						{
							*name_extension = '\0';
						}

						vertex_shader_count++;
					}
					else if (!import_vertex_shader_tag(temp_directory_path, tag_name_buffer, tag_file_name, platform))
					{
						csnzprintf(vertex_shader_errors[error_count++], k_vertex_shader_error_length, "assembly failed: %s", full_name_buffer);

						if (error_count == maximum_error_count)
						{
							error(_error_silent, c_string_resource(3118).c_str());
							break;
						}
					}
				}
			}
		}
	}

	find_files_end(&vertex_shader_find_file_data);

	if (vertex_shader_count)
	{
		char path[k_vertex_shader_path_length];
		s_file_reference h_file;
		s_file_reference cpp_file;

		csnzprintf(path, sizeof(path), "%s\\rasterizer_dx9_vertex_shaders.h", VERTEX_SHADER_SOURCE_DIRECTORY);
		file_reference_create_from_path(&h_file, path, false);
		csnzprintf(path, sizeof(path), "%s\\rasterizer_dx9_vertex_shaders.cpp", VERTEX_SHADER_SOURCE_DIRECTORY);
		file_reference_create_from_path(&cpp_file, path, false);

		if (file_read_only(&h_file) || file_read_only(&cpp_file))
		{
			error(_error_silent, c_string_resource(3119).c_str());
			error_count++;
		}
		else
		{
			vertex_shaders_h(&h_file);
			vertex_shaders_cpp(&cpp_file);
		}
	}

	for (long error_index = 0; error_index < error_count; error_index++)
	{
		error(_error_silent, c_string_resource(2990).c_str(), c_string_converter(vertex_shader_errors[error_index]).get_wide());
	}

	error(_error_silent, c_string_resource(3120).c_str(), error_count);
}

static char const *get_platform_name(long platform)
{
	switch (platform)
	{
	case _vertex_shader_platform_xbox:
		return "xbox";

	case _vertex_shader_platform_pc:
		return "dx9";

	default:
		match_assert(THIS_FILE, 567, false);
		return "";
	}
}

static void vertex_shaders_h(s_file_reference *file)
{
	unsigned long error_code;

	if (file_create(file) && file_open(file, FLAG(_permission_write_bit), &error_code))
	{
		long shader_index;

		file_printf(file, "/*\n");
		file_printf(file, "RASTERIZER_DX9_VERTEX_SHADERS.H\n");
		file_printf(file, "March 21, 2006 4:51:00 PM\n");
		file_printf(file, "\ttemplate created.\n");
		file_printf(file, "*/\n");
		file_printf(file, "\n");
		file_printf(file, "#include \"cseries\\platform.h\"\n");
		file_printf(file, "\n");
		file_printf(file, "#ifndef __RASTERIZER_DX9_VERTEX_SHADERS_H__\n");
		file_printf(file, "#define __RASTERIZER_DX9_VERTEX_SHADERS_H__\n");
		file_printf(file, "#pragma once\n");
		file_printf(file, "\n");
		file_printf(file, "enum // vertex shaders\n");
		file_printf(file, "{\n");

		for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
		{
			file_printf(file, "\t/*%03d*/_vertex_shader_%s,\n", shader_index, vertex_shader_names[shader_index] + k_hardcoded_vertex_shader_prefix_length);
		}

		file_printf(file, "\tNUMBER_OF_VERTEX_SHADERS\n");
		file_printf(file, "};\n");
		file_printf(file, "\n");
		file_printf(file, "struct vertex_shader_desc\n");
		file_printf(file, "{\n");
		file_printf(file, "\tstruct IDirect3DVertexShader9 *shader;\n");
		file_printf(file, "\tconst unsigned long *code;\n");
		file_printf(file, "};\n");
		file_printf(file, "\n");
		file_printf(file, "extern struct vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];\n");
		file_printf(file, "\n");
		file_printf(file, "#endif // __RASTERIZER_DX9_VERTEX_SHADERS_H__\n");

		file_close(file);
	}
	else
	{
		error(_error_silent, c_string_resource(3121).c_str());
	}
}

static void vertex_shaders_cpp(s_file_reference *file)
{
	unsigned long error_code;
	long total_size = 0;

	if (file_create(file) && file_open(file, FLAG(_permission_write_bit), &error_code))
	{
		long shader_index;

		file_printf(file, "/*\n");
		file_printf(file, "RASTERIZER_DX9_VERTEX_SHADERS.CPP\n");
		file_printf(file, "*/\n");
		file_printf(file, "\n");
		file_printf(file, "#include \"cseries\\platform.h\"\n");
		file_printf(file, "#include \"rasterizer\\dx9\\rasterizer_dx9.h\"\n");
		file_printf(file, "#include \"rasterizer\\dx9\\rasterizer_dx9_vertex_shaders.h\"\n");
		file_printf(file, "\n");

		for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
		{
			char const *name = vertex_shader_names[shader_index];
			char full_name_buffer[k_vertex_shader_name_length];
			FILE *output_file;

			csnzprintf(full_name_buffer, sizeof(full_name_buffer), "%s\\%s.output", VERTEX_SHADER_TEMPORARY_DIRECTORY, name);
			output_file = NULL;
			fopen_s(&output_file, full_name_buffer, "r");

			if (!output_file)
			{
				match_vassert(THIS_FILE, 665, false, "### FATAL_ERROR - can't open intermediate output file");
			}
			else
			{
				long number_of_classifications;
				char classification_name[k_vertex_shader_name_length];
				unsigned long number_of_instructions;
				unsigned long compiled_shader[c_vertex_shader_classification::k_maximum_vertex_shader_size / sizeof(unsigned long)];
				long index;
				unsigned long offset;
				long n;
				long size;

				fscanf(output_file, "%ld", &number_of_classifications);

				if (number_of_classifications != 1)
				{
					error(_error_silent, c_string_resource(3123).c_str());
				}

				fscanf(output_file, "%s\n", classification_name, sizeof(classification_name));
				fscanf(output_file, "%ld", &number_of_instructions);

				if (number_of_instructions > NUMBEROF(compiled_shader))
				{
					match_vassert(THIS_FILE, 687, false, "### FATAL_ERROR shader is too long!");
				}

				for (index = 0; index < number_of_instructions; index++)
				{
					n = fscanf(output_file, "%ld", &compiled_shader[index]);
					match_assert(THIS_FILE, 695, n == 1);
				}

				fclose(output_file);

				file_printf(file, "static const unsigned long vertex_shader_code_%s[]=\n", name + k_hardcoded_vertex_shader_prefix_length);
				file_printf(file, "{\n");

				for (offset = 0; offset < number_of_instructions; offset += k_vertex_shader_longs_per_line)
				{
					file_printf(file, "\t");

					for (index = 0; index < k_vertex_shader_longs_per_line && index + offset < number_of_instructions; index++)
					{
						file_printf(file, "0x%08lx, ", compiled_shader[index + offset]);
					}

					file_printf(file, "\n");
				}

				file_printf(file, "};\n");
				file_printf(file, "\n");

				size = number_of_instructions * sizeof(unsigned long);
				vertex_shader_sizes[shader_index] = size;
				wprintf(c_string_resource(3124).c_str(), name, size);
				total_size += size;
			}
		}

		file_printf(file, "struct vertex_shader_desc vertex_shader_table[NUMBER_OF_VERTEX_SHADERS]=\n");
		file_printf(file, "{\n");

		for (shader_index = 0; shader_index < vertex_shader_count; shader_index++)
		{
			file_printf(file, "\t{ NULL, vertex_shader_code_%s },\n", vertex_shader_names[shader_index] + k_hardcoded_vertex_shader_prefix_length, vertex_shader_sizes[shader_index]);
		}

		file_printf(file, "};\n");
		file_printf(file, "\n");
		wprintf(c_string_resource(3125).c_str(), vertex_shader_count, total_size);

		file_close(file);
	}
	else
	{
		error(_error_silent, c_string_resource(3126).c_str());
	}
}
