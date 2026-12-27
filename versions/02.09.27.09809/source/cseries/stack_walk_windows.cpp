/* ---------- headers */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "cseries/system_headers.h"
#ifdef _XBOX
#include <xbdm.h>
#else
#include <dbghelp.h>
#endif

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/stack_walk_windows.h"

/* ---------- constants */

enum
{
	MAXIMUM_SYMBOL_NAME_LENGTH = 256,
	MAXIMUM_NUMBER_OF_STACK_FRAMES = 64,
	MAXIMUM_LINE_LENGTH = 16384,
	SYMBOL_ALLOCATION_BLOCK_SIZE = 4096,
	SYMBOL_STRING_BLOCK_SIZE = 16384,

	/* An address this far behind the last symbol still belongs to it. */
	k_maximum_symbol_size = 0xFFFF,

	k_section_name_length = 16,

	/* UNDNAME_NAME_ONLY of dbghelp.h: no return type and no parameters. */
	k_undecorate_name_only = 0x1000
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\cseries\\stack_walk_windows.cpp"

#ifdef _XBOX
#define ERROR_LOGGING_LEVEL _error_log
#else
#define ERROR_LOGGING_LEVEL _error_delayed
#endif

/* The map file of the build. */
#ifdef GUERILLA_BUILD
#define SYMBOL_TABLE_FILENAME ".\\bin\\guerilladebug.map"
#elif defined(SAPIEN_BUILD)
#define SYMBOL_TABLE_FILENAME ".\\bin\\sapiendebug.map"
#elif defined(TOOL_BUILD)
#define SYMBOL_TABLE_FILENAME ".\\bin\\tooldebug.map"
#elif !defined(_XBOX)
#define SYMBOL_TABLE_FILENAME ".\\bin\\blamdebug.map"
#elif defined(DEBUG)
#define SYMBOL_TABLE_FILENAME "d:\\halo2symbols.map"
#else
#define SYMBOL_TABLE_FILENAME "d:\\halo2profile.map"
#endif

/* ---------- types */

struct debug_symbol
{
	unsigned long address;
	unsigned long name_string_offset;
	unsigned long library_object_string_offset;
};

struct debug_symbol_table
{
	long number_of_symbols;
	debug_symbol *symbols;
	long string_storage_size;
	char *string_storage;
};

struct s_section_reference
{
	char name[k_section_name_length];
	unsigned long base_address;
};

/* The map file numbers the sections by itself: the indices say which section of the executable each of them is, or NONE. */
struct s_section_reference_table
{
	long section_count;
	s_section_reference *sections;
	long map_section_count;
	long *map_section_to_section_indices;
};

struct s_stack_walk_globals
{
	bool symbol_table_loaded;
	bool symbol_table_load_notfound;
	bool symbol_table_load_failure;
	char symbol_table_filename[256];
	debug_symbol_table symbol_table;
	bool disregard_symbol_names;
};

/* ---------- prototypes */

extern "C"
{
	char *__cdecl __unDName(char *output_string, char const *name, int maximum_string_length, void *(__cdecl *allocate)(size_t), void (__cdecl *deallocate)(void *), int disable_flags);
}

extern "C" inline char *UnDecSymbol(char *decorated_name, char *undecorated_name, int undecorated_length, int flags);

static void stack_walk_with_context_internal(FILE *stream, short levels_to_ignore, CONTEXT *context, long levels_to_walk, unsigned long *out_stack_walk_buffer, long *out_levels_walked);
static int __cdecl symbol_sort_proc(void const *elem1, void const *elem2);
static bool initialize_section_table(void);
static void dispose_section_table(void);
static void initialize_stack_walk_no_context(void);
static void initialize_stack_walk_with_context(CONTEXT *context);
static void walk_stack(unsigned long *routine_addresses, unsigned long number_of_levels, unsigned long ignore_levels, unsigned long *levels_dumped);
static bool is_valid_ebp(void);
static unsigned long walk_up(void);
static long find_symbol_by_name(debug_symbol_table const *symbol_table, char const *symbol_name);
static long find_symbol_offset(void *address);
static unsigned long offset_from_section(unsigned long map_section);

/* ---------- globals */

static unsigned long *current_ebp = NULL;
static unsigned long *old_ebp = NULL;
static s_stack_walk_globals stack_walk_globals = { 0 };
static s_section_reference_table section_reference_table = { 0 };
static bool stack_frame_valid = false;

/* ---------- public code */

void stack_walk_initialize(void)
{
	bool will_load_symbol_table;

	csmemset(&stack_walk_globals, 0, sizeof(stack_walk_globals));
	initialize_section_table();

	will_load_symbol_table = true;
	if (will_load_symbol_table)
	{
		load_symbol_table(SYMBOL_TABLE_FILENAME, &stack_walk_globals.symbol_table);
	}
}

void stack_walk_dispose(void)
{
	stack_walk_globals.disregard_symbol_names = false;
	free_symbol_table(&stack_walk_globals.symbol_table);
	dispose_section_table();
}

void stack_walk_disregard_symbol_names(bool disregard)
{
	stack_walk_globals.disregard_symbol_names = disregard;
}

void stack_walk(short levels_to_ignore)
{
	stack_walk_with_context(NULL, levels_to_ignore + 1, NULL);
}

void stack_walk_to_buffer(short levels_to_ignore, long levels_to_walk, unsigned long *out_stack_walk_buffer)
{
	stack_walk_with_context_internal(NULL, levels_to_ignore + 1, NULL, levels_to_walk, out_stack_walk_buffer, NULL);
}

void stack_walk_with_context(FILE *stream, short levels_to_ignore, CONTEXT *context)
{
	unsigned long addresses[MAXIMUM_NUMBER_OF_STACK_FRAMES] = { 0 };
	long levels_walked = 0;

	stack_walk_with_context_internal(stream, context ? levels_to_ignore : levels_to_ignore + 1, context, NUMBEROF(addresses), addresses, &levels_walked);
	stack_walk_print(stream, context, levels_walked, addresses);
}

static void stack_walk_with_context_internal(FILE *stream, short levels_to_ignore, CONTEXT *context, long levels_to_walk, unsigned long *out_stack_walk_buffer, long *out_levels_walked)
{
	unsigned long frame_number;
#ifndef _XBOX
	CONTEXT thread_context;

	if (!context)
	{
		csmemset(&thread_context, 0, sizeof(thread_context));
		thread_context.ContextFlags = CONTEXT_FULL;
		if (GetThreadContext(GetCurrentThread(), &thread_context))
		{
			context = &thread_context;
		}
	}
#endif

	if (stack_walk_globals.symbol_table_loaded)
	{
		if (stack_walk_globals.symbol_table_load_notfound)
		{
			error(ERROR_LOGGING_LEVEL, "beginning stack walk (code map '%s' not found)", stack_walk_globals.symbol_table_filename);
		}
		else if (stack_walk_globals.symbol_table_load_failure)
		{
			error(ERROR_LOGGING_LEVEL, "beginning stack walk (code map '%s' failed to load successfully)", stack_walk_globals.symbol_table_filename);
		}
		else
		{
			error(ERROR_LOGGING_LEVEL, "beginning stack walk using code map '%s' (%d symbols)", stack_walk_globals.symbol_table_filename, stack_walk_globals.symbol_table.number_of_symbols);
#if defined(DEBUG) && defined(_XBOX)
			error(ERROR_LOGGING_LEVEL, "### WARNING: STATIC FUNCTION NAMES WILL RESOLVE INCORRECTLY");
			error(ERROR_LOGGING_LEVEL, "             DUE TO INCREMENTAL LINKING");
#endif
		}
	}
	else
	{
		error(ERROR_LOGGING_LEVEL, "beginning stack walk (no code map available)");
	}

	if (!context)
	{
		initialize_stack_walk_no_context();
	}
	else
	{
		initialize_stack_walk_with_context(context);
	}

	walk_stack(out_stack_walk_buffer, levels_to_walk, levels_to_ignore, &frame_number);

	if (out_levels_walked)
	{
		*out_levels_walked = frame_number;
	}
}

void stack_walk_print(FILE *stream, CONTEXT *context, long levels_to_walk, unsigned long const *code_addresses)
{
	if (context)
	{
		error(ERROR_LOGGING_LEVEL, "EAX: 0x%08lX  EBX: 0x%08lX  ECX: 0x%08lX  EDX: 0x%08lX", context->Eax, context->Ebx, context->Ecx, context->Edx);
		error(ERROR_LOGGING_LEVEL, "EDI: 0x%08lX  ESI: 0x%08lX  EBP: 0x%08lX  ESP: 0x%08lX", context->Edi, context->Esi, context->Ebp, context->Esp);

		if (!IsBadReadPtr((void const *)context->Eip, sizeof(unsigned long)))
		{
			unsigned long instruction = *(unsigned long const *)context->Eip;
			unsigned long b0 = instruction & 0xFF;
			unsigned long b1 = (instruction >> 8) & 0xFF;
			unsigned long b2 = (instruction >> 16) & 0xFF;
			unsigned long b3 = (instruction >> 24) & 0xFF;

			error(ERROR_LOGGING_LEVEL, "EIP: 0x%08lX, %02lX %02lX %02lX %02lX %s", context->Eip, b0, b1, b2, b3, symbol_name_from_address(context->Eip, &stack_walk_globals.symbol_table, NULL));
		}
		else
		{
			error(ERROR_LOGGING_LEVEL, "EIP: 0x%08lX %s", context->Eip, symbol_name_from_address(context->Eip, &stack_walk_globals.symbol_table, NULL));
		}
	}

	for (long i = levels_to_walk - 1; i >= 0; i--)
	{
		unsigned long address = code_addresses[i];
		long fixup_offset;
		char const *symbol_name = symbol_name_from_address(address, &stack_walk_globals.symbol_table, &fixup_offset);

		if (!stream)
		{
			error(ERROR_LOGGING_LEVEL, "%08lX %s", code_addresses[i], symbol_name);
		}
		else
		{
			fprintf(stream, "%08lX %s\n", code_addresses[i], symbol_name);
		}
	}
}

bool load_symbol_table(char const *filename, debug_symbol_table *symbol_table)
{
	bool success = true;
	FILE *file_ptr = NULL;

	match_assert(THIS_FILE, 537, symbol_table);

	csmemset(symbol_table, 0, sizeof(*symbol_table));
	stack_walk_globals.symbol_table_loaded = true;
	csstrnzcpy(stack_walk_globals.symbol_table_filename, filename, sizeof(stack_walk_globals.symbol_table_filename));

	file_ptr = fopen(filename, "r");
	if (!file_ptr)
	{
		error(ERROR_LOGGING_LEVEL, "code map file '%s' not found", filename);
		stack_walk_globals.symbol_table_load_notfound = true;
		success = false;
	}
	else
	{
		char line[MAXIMUM_LINE_LENGTH] = "";

		stack_walk_globals.symbol_table_load_failure = true;

		if (fgets(line, MAXIMUM_LINE_LENGTH, file_ptr))
		{
		}
		else
		{
			success = false;
		}

		while (success)
		{
			if (fgets(line, MAXIMUM_LINE_LENGTH, file_ptr))
			{
				if (strstr(line, "Class"))
				{
					break;
				}

				/* nothing compares the time with that of the executable */
				strstr(line, "Timestamp");
			}
			else
			{
				success = false;
			}
		}

		while (success)
		{
			if (fgets(line, MAXIMUM_LINE_LENGTH, file_ptr))
			{
				if (strstr(line, "Lib:Object"))
				{
					break;
				}

#ifdef _XBOX
				char const *delimiters = " \t\n\r";
				char *end_str = NULL;
				unsigned long symbol_section;
				unsigned long section_offset;
				char *tok;
				char section_name[MAXIMUM_SYMBOL_NAME_LENGTH];
				char section_class[MAXIMUM_SYMBOL_NAME_LENGTH];

				symbol_section = strtoul(line, &end_str, 16);
				if (line == end_str)
				{
					/* not a line of the section table */
				}
				else if (symbol_section && offset_from_section(symbol_section) != NONE)
				{
					/* this section is known already */
				}
				else
				{
					if (symbol_section - 1 >= section_reference_table.map_section_count)
					{
						long new_map_section_count = symbol_section;
						long *new_memory = (long *)debug_realloc(section_reference_table.map_section_to_section_indices, new_map_section_count * sizeof(long), 0, THIS_FILE, 640, NULL, NULL, NULL);

						if (new_memory)
						{
							csmemset(&new_memory[section_reference_table.map_section_count], NONE, (new_map_section_count - section_reference_table.map_section_count) * sizeof(long));
							section_reference_table.map_section_to_section_indices = new_memory;
							section_reference_table.map_section_count = new_map_section_count;
						}
						else
						{
							if (section_reference_table.map_section_count <= 0)
							{
								error(ERROR_LOGGING_LEVEL, "ran out of space for map_section=>section map");
								success = false;
							}
							break;
						}
					}

					success = false;
					tok = strtok_debug(line, ":");
					if (tok && *tok == ' ')
					{
						tok = strtok_debug(NULL, delimiters);
						if (tok)
						{
							section_offset = strtoul(tok, &end_str, 16);
						}
						else
						{
							break;
						}

						tok = strtok_debug(NULL, delimiters);
						if (tok)
						{
						}
						else
						{
							break;
						}

						tok = strtok_debug(NULL, delimiters);
						if (tok)
						{
							csstrnzcpy(section_name, tok, sizeof(section_name));
						}
						else
						{
							break;
						}

						tok = strtok_debug(NULL, delimiters);
						if (tok)
						{
							csstrnzcpy(section_class, tok, sizeof(section_class));
						}
						else
						{
							break;
						}

						if (strstr(section_class, "CODE"))
						{
							long section_count = section_reference_table.section_count;
							long section_index;
							unsigned long true_map_section = symbol_section - 1;

							if (true_map_section < section_reference_table.map_section_count)
							{
								for (section_index = 0; section_index < section_count; section_index++)
								{
									s_section_reference *section_reference = &section_reference_table.sections[section_index];

									if (strcmp(section_name, section_reference->name) == 0)
									{
										section_reference_table.map_section_to_section_indices[true_map_section] = section_index;
										success = true;
										break;
									}
								}
							}
						}
					}
				}

				/* also when no section of the executable had the name */
				success = true;
#endif
			}
			else
			{
				success = false;
			}
		}

		if (!success)
		{
			error(ERROR_LOGGING_LEVEL, "map file appears corrupt");
		}

		if (success)
		{
			unsigned long string_storage_size = 0;
			unsigned long string_storage_used = 0;
			unsigned long symbol_storage_size = 0;
			bool map_file_corrupt = true;
			bool out_of_memory = false;
			char last_object_file_name[MAXIMUM_SYMBOL_NAME_LENGTH];
			unsigned long last_object_file_string_offset;

			csstrnzcpy(last_object_file_name, "nothing", sizeof(last_object_file_name));
			last_object_file_string_offset = NONE;

			while (true)
			{
				if (fgets(line, MAXIMUM_LINE_LENGTH, file_ptr))
				{
					char const *delimiters = " \t\n\r";
					char *end_str = NULL;
					unsigned long symbol_section;
					unsigned long symbol_address;
					unsigned long section_offset = NONE;
					char symbol_name[MAXIMUM_SYMBOL_NAME_LENGTH];
					char library_object_file_name[MAXIMUM_SYMBOL_NAME_LENGTH];
					unsigned long symbol_rva_base;
					char *tok;

					symbol_section = strtoul(line, &end_str, 16);
					tok = strtok_debug(line, ":");
					if (tok && *tok == ' ')
					{
						tok = strtok_debug(NULL, delimiters);
						if (tok)
						{
							symbol_address = strtoul(tok, &end_str, 16);
						}
						else
						{
							break;
						}

						tok = strtok_debug(NULL, delimiters);
						if (tok)
						{
							UnDecSymbol(tok, symbol_name, sizeof(symbol_name), k_undecorate_name_only);
						}
						else if (strstr(line, "entry point at"))
						{
							/* the static symbols come after the entry point */
							fgets(line, MAXIMUM_LINE_LENGTH, file_ptr);
							if (!isspace(line[0]))
							{
								break;
							}

							fgets(line, MAXIMUM_LINE_LENGTH, file_ptr);
							if (!strstr(line, "Static symbols"))
							{
								break;
							}

							fgets(line, MAXIMUM_LINE_LENGTH, file_ptr);
							if (!isspace(line[0]))
							{
								break;
							}

							fgets(line, MAXIMUM_LINE_LENGTH, file_ptr);
							tok = strtok_debug(line, ":");
							if (tok && *tok == ' ')
							{
								tok = strtok_debug(NULL, delimiters);
								if (tok)
								{
									symbol_address = strtoul(tok, &end_str, 16);
								}
								else
								{
									break;
								}

								tok = strtok_debug(NULL, delimiters);
								if (tok)
								{
									csstrnzcpy(symbol_name, tok, sizeof(symbol_name));
								}
							}
							else
							{
								break;
							}
						}
						else
						{
							break;
						}

						tok = strtok_debug(NULL, delimiters);
						if (tok)
						{
							symbol_rva_base = strtoul(tok, &end_str, 16);
						}
						else
						{
							break;
						}

						if (!end_str)
						{
							break;
						}

						/* skips the flags between the address and the object file */
						end_str += 5;
						tok = strtok_debug(end_str, delimiters);
						if (tok)
						{
							csstrnzcpy(library_object_file_name, tok, sizeof(library_object_file_name));
						}
						else
						{
							break;
						}

						section_offset = offset_from_section(symbol_section);
						if (section_offset != NONE)
						{
							debug_symbol *symbol;

							if (symbol_table->number_of_symbols >= symbol_storage_size)
							{
								debug_symbol *new_memory;

								symbol_storage_size += SYMBOL_ALLOCATION_BLOCK_SIZE;
								new_memory = (debug_symbol *)debug_realloc(symbol_table->symbols, symbol_storage_size * sizeof(debug_symbol), 0, THIS_FILE, 920, NULL, NULL, NULL);
								if (!new_memory)
								{
									out_of_memory = true;
									break;
								}

								symbol_table->symbols = new_memory;
							}

							if (string_storage_used + strlen(symbol_name) + 1 + strlen(library_object_file_name) + 1 >= string_storage_size)
							{
								char *new_memory;

								string_storage_size += SYMBOL_STRING_BLOCK_SIZE;
								new_memory = (char *)debug_realloc(symbol_table->string_storage, string_storage_size, 0, THIS_FILE, 937, NULL, NULL, NULL);
								if (!new_memory)
								{
									out_of_memory = true;
									break;
								}

								symbol_table->string_storage = new_memory;
								symbol_table->string_storage_size = string_storage_size;
								match_assert(THIS_FILE, 950, string_storage_used + strlen(symbol_name) + 1 + strlen(library_object_file_name) + 1 < string_storage_size);
							}

							symbol = &symbol_table->symbols[symbol_table->number_of_symbols++];
							symbol->address = symbol_address + section_offset;

							match_assert(THIS_FILE, 956, string_storage_used + strlen(symbol_name) + 1 < string_storage_size);
							csstrnzcpy(symbol_table->string_storage + string_storage_used, symbol_name, string_storage_size - string_storage_used);
							symbol->name_string_offset = string_storage_used;
							string_storage_used += strlen(symbol_name) + 1;

							if (strcmp(last_object_file_name, library_object_file_name) == 0)
							{
								symbol->library_object_string_offset = last_object_file_string_offset;
							}
							else
							{
								match_assert(THIS_FILE, 968, string_storage_used + strlen(library_object_file_name) + 1 < string_storage_size);
								csstrnzcpy(symbol_table->string_storage + string_storage_used, library_object_file_name, string_storage_size - string_storage_used);
								symbol->library_object_string_offset = string_storage_used;
								string_storage_used += strlen(library_object_file_name) + 1;
								last_object_file_string_offset = symbol->library_object_string_offset;
								csstrnzcpy(last_object_file_name, library_object_file_name, sizeof(last_object_file_name));
							}
						}
					}
				}
				else
				{
					map_file_corrupt = false;
					break;
				}

				map_file_corrupt = false;
			}

			if (out_of_memory)
			{
				error(ERROR_LOGGING_LEVEL, "could not allocate enough memory for code map file", filename);
				free_symbol_table(symbol_table);
			}
			else if (map_file_corrupt)
			{
				error(ERROR_LOGGING_LEVEL, "### ERROR code map file '%s' appears corrupt", filename);
				free_symbol_table(symbol_table);
			}
			else
			{
				stack_walk_globals.symbol_table_load_failure = false;
			}
		}
	}

	if (file_ptr)
	{
		fclose(file_ptr);
	}

	if (symbol_table->number_of_symbols > 0)
	{
		qsort(symbol_table->symbols, symbol_table->number_of_symbols, sizeof(debug_symbol), symbol_sort_proc);

		while (symbol_table->symbols[symbol_table->number_of_symbols - 1].address == 0)
		{
			symbol_table->number_of_symbols--;
		}
	}

	return symbol_table->number_of_symbols > 0;
}

static int __cdecl symbol_sort_proc(void const *elem1, void const *elem2)
{
	debug_symbol const *s1 = (debug_symbol const *)elem1;
	debug_symbol const *s2 = (debug_symbol const *)elem2;

	/* symbols without an address go to the end */
	if (s1->address == 0 || s1->address > s2->address)
	{
		return 1;
	}
	else if (s2->address == 0 || s1->address < s2->address)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

void free_symbol_table(debug_symbol_table *symbol_table)
{
	match_assert(THIS_FILE, 1024, symbol_table);

	if (symbol_table->string_storage)
	{
		match_free(THIS_FILE, 1026, symbol_table->string_storage);
	}
	if (symbol_table->symbols)
	{
		match_free(THIS_FILE, 1027, symbol_table->symbols);
	}

	symbol_table->number_of_symbols = 0;
	symbol_table->string_storage = NULL;
	symbol_table->symbols = NULL;
}

char const *symbol_name_from_address(unsigned long address, debug_symbol_table *symbol_table, long *out_fixup_offset)
{
	static char symbol_buffer[MAXIMUM_LINE_LENGTH];

	if (!symbol_table)
	{
		symbol_table = &stack_walk_globals.symbol_table;
	}

	csstrnzcpy(symbol_buffer, "<unknown>", sizeof(symbol_buffer));

	long offset = find_symbol_offset((void *)address);
	unsigned long map_file_address = address + offset;

	if (symbol_table->number_of_symbols > 0 &&
		!stack_walk_globals.disregard_symbol_names &&
		map_file_address >= symbol_table->symbols[0].address &&
		map_file_address < symbol_table->symbols[symbol_table->number_of_symbols - 1].address + k_maximum_symbol_size)
	{
		for (long i = 1; i < symbol_table->number_of_symbols; i++)
		{
			if (symbol_table->symbols[i - 1].address <= map_file_address && map_file_address < symbol_table->symbols[i].address)
			{
				char const *symbol_name = symbol_table->string_storage + symbol_table->symbols[i - 1].name_string_offset;
				char const *library_object_name = symbol_table->string_storage + symbol_table->symbols[i - 1].library_object_string_offset;

				csnzprintf(symbol_buffer, sizeof(symbol_buffer), "%s + %04lX : %s", symbol_name, map_file_address - symbol_table->symbols[i - 1].address, library_object_name);
				break;
			}
		}
	}

	if (out_fixup_offset)
	{
		*out_fixup_offset = offset;
	}

	return symbol_buffer;
}

unsigned long base_address_from_symbol_name(char const *name, debug_symbol_table *symbol_table)
{
	long symbol_index = find_symbol_by_name(symbol_table, name);
	unsigned long address = 0;

	if (symbol_index != NONE)
	{
		match_assert(THIS_FILE, 1112, (symbol_index >= 0) && (symbol_index < symbol_table->number_of_symbols));
		address = symbol_table->symbols[symbol_index].address;
	}

	return address;
}

/* ---------- private code */

static bool initialize_section_table(void)
{
	bool success = false;
#ifdef _XBOX
	PDM_WALK_MODULES walk_modules = NULL;
	DMN_MODLOAD module;

	while (DmWalkLoadedModules(&walk_modules, &module) != XBDM_ENDOFLIST)
	{
		if (module.Flags & DMN_MODFLAG_XBE)
		{
			PDM_WALK_MODSECT walk_sections = NULL;
			DMN_SECTIONLOAD section;

			success = true;

			while (DmWalkModuleSections(&walk_sections, module.Name, &section) != XBDM_ENDOFLIST)
			{
				long section_index = section_reference_table.section_count++;

				section_reference_table.sections = (s_section_reference *)debug_realloc(section_reference_table.sections, section_reference_table.section_count * sizeof(s_section_reference), 0, THIS_FILE, 1157, NULL, NULL, NULL);
				if (section_reference_table.sections)
				{
					s_section_reference *section_reference = &section_reference_table.sections[section_index];

					csmemset(section_reference->name, 0, sizeof(section_reference->name));
					csstrnzcpy(section_reference->name, section.Name, sizeof(section_reference->name));
					section_reference->base_address = (unsigned long)section.BaseAddress;
				}
				else
				{
					success = false;
					break;
				}
			}

			DmCloseModuleSections(walk_sections);
			break;
		}
	}

	DmCloseLoadedModules(walk_modules);
#else
	HMODULE module = GetModuleHandle(NULL);
	IMAGE_NT_HEADERS *nt_headers = ImageNtHeader(module);
	IMAGE_SECTION_HEADER *section_header = (IMAGE_SECTION_HEADER *)(nt_headers + 1);
	long section_count = nt_headers->FileHeader.NumberOfSections;

	section_reference_table.map_section_to_section_indices = (long *)debug_malloc(section_count * sizeof(long), 0, THIS_FILE, 1186, NULL, NULL, NULL);
	if (section_reference_table.map_section_to_section_indices)
	{
		long map_section_index;

		csmemset(section_reference_table.map_section_to_section_indices, NONE, section_count * sizeof(long));
		section_reference_table.map_section_count = section_count;

		for (map_section_index = 0; map_section_index < section_count; map_section_index++)
		{
			long section_index = section_reference_table.section_count++;
			s_section_reference *section_reference;

			section_reference_table.sections = (s_section_reference *)debug_realloc(section_reference_table.sections, section_reference_table.section_count * sizeof(s_section_reference), 0, THIS_FILE, 1201, NULL, NULL, NULL);
			if (!section_reference_table.sections)
			{
				break;
			}

			section_reference = &section_reference_table.sections[section_index];
			csmemset(section_reference->name, 0, sizeof(section_reference->name));
			csstrnzcpy(section_reference->name, (char const *)section_header[map_section_index].Name, sizeof(section_header[map_section_index].Name));
			section_reference->base_address = (unsigned long)module + section_header[map_section_index].VirtualAddress;
			section_reference_table.map_section_to_section_indices[map_section_index] = map_section_index;
		}

		success = (map_section_index == section_count);
	}
#endif

	if (!success)
	{
		dispose_section_table();
	}

	return success;
}

static void dispose_section_table(void)
{
	if (section_reference_table.sections)
	{
		match_free(THIS_FILE, 1236, section_reference_table.sections);
	}

	if (section_reference_table.map_section_to_section_indices)
	{
		match_free(THIS_FILE, 1241, section_reference_table.map_section_to_section_indices);
	}

	csmemset(&section_reference_table, 0, sizeof(section_reference_table));
}

static void initialize_stack_walk_no_context(void)
{
	stack_frame_valid = false;
}

static void initialize_stack_walk_with_context(CONTEXT *context)
{
	old_ebp = (unsigned long *)context->Esp;
	current_ebp = (unsigned long *)context->Ebp;
	stack_frame_valid = true;
}

static void walk_stack(unsigned long *routine_addresses, unsigned long number_of_levels, unsigned long ignore_levels, unsigned long *levels_dumped)
{
	unsigned long level;

	if (!stack_frame_valid)
	{
		__asm
		{
			mov current_ebp, ebp
			mov old_ebp, esp
		}
	}

	if (!is_valid_ebp())
	{
		current_ebp = NULL;
	}

	if (ignore_levels)
	{
		while (--ignore_levels)
		{
			walk_up();
		}
	}

	for (level = 0; level < number_of_levels; level++)
	{
		routine_addresses[level] = walk_up();
		if (!routine_addresses[level])
		{
			break;
		}
	}

	*levels_dumped = level;
}

static bool is_valid_ebp(void)
{
#ifdef _XBOX
	return !IsBadReadPtr(current_ebp, sizeof(*current_ebp)) && ((unsigned long)current_ebp & 3) == 0 && current_ebp >= old_ebp;
#else
	/* the stack of a Windows program lies in the lower half of the address space */
	return !IsBadReadPtr(current_ebp, sizeof(*current_ebp)) && ((unsigned long)current_ebp & 3) == 0 && current_ebp >= old_ebp && (unsigned long)current_ebp <= 0x80000000;
#endif
}

static unsigned long walk_up(void)
{
	unsigned long return_address = 0;

	if (current_ebp)
	{
		unsigned long *stack_frame = current_ebp;
		unsigned long previous_ebp = stack_frame[0];
		bool valid;

		return_address = stack_frame[1];
		current_ebp = (unsigned long *)previous_ebp;

		valid = is_valid_ebp();
		if (!valid)
		{
			current_ebp = NULL;
		}

		old_ebp = current_ebp;
	}

	return return_address;
}

static long find_symbol_by_name(debug_symbol_table const *symbol_table, char const *symbol_name)
{
	long symbol_index = NONE;
	long index;

	for (index = 0; index < symbol_table->number_of_symbols; index++)
	{
		char const *test_name = symbol_table->string_storage + symbol_table->symbols[index].name_string_offset;

		if (strcmp(test_name, symbol_name) == 0)
		{
			symbol_index = index;
			break;
		}
	}

	return symbol_index;
}

/* How far the code is from where the map file has it. */
static long find_symbol_offset(void *address)
{
	long offset = 0;

	return offset;
}

static unsigned long offset_from_section(unsigned long map_section)
{
	unsigned long offset = NONE;
	unsigned long true_map_section = map_section - 1;

	if (section_reference_table.map_section_to_section_indices && true_map_section < section_reference_table.map_section_count)
	{
		long section_index = section_reference_table.map_section_to_section_indices[true_map_section];

		if (section_index != NONE)
		{
			offset = section_reference_table.sections[section_index].base_address;
		}
	}

	return offset;
}

/* ---------- inline code */

extern "C" inline char *UnDecSymbol(char *decorated_name, char *undecorated_name, int undecorated_length, int flags)
{
	return __unDName(undecorated_name, decorated_name, undecorated_length - 1, malloc, free, flags);
}
