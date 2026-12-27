#include "mcc/vista.h"

#define fopen __h2_unused_fopen
#define fgets __h2_unused_fgets
#define fread __h2_unused_fread
#define tolower __h2_unused_tolower
#include <ctype.h>
#include <stdio.h>
#undef fopen
#undef fgets
#undef fread
#undef tolower

extern "C"
{
	__declspec(dllimport) FILE *__cdecl fopen(char const *filename, char const *mode);
	__declspec(dllimport) char *__cdecl fgets(char *buffer, int count, FILE *file);
	__declspec(dllimport) size_t __cdecl fread(void *buffer, size_t size, size_t count, FILE *file);
	__declspec(dllimport) int __cdecl tolower(int c);
}

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/threads.h"
#include "debug/menu/debug_menu_main.h"
#include "dialogs/edit_text.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/debug_keys.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "../memory/wrapped_arrays.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "shell/shell.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <stdarg.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"

#undef memset
#undef memcpy
#define strlen strlen_debug
#define strncmp strncmp_debug

extern "C"
{
	int strncmp_debug(char const *s1, char const *s2, size_t n);
}
void string_terminate_at_delimiter(char *string, char const *delimiters);
char const *shell_get_data_directory(void);
bool shell_console_input_suppressed(void);
void pix_begin_event(wchar_t const *name);
void pix_end_event(void);
long font_get_scaled_line_height(e_font_id font);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\console.cpp"

#ifdef _XBOX
#define INIT_FILE_NAME "d:\\init.txt"
#else
#define INIT_FILE_NAME "init.txt"
#endif

#define EOL_STRING "\r\n"

enum
{
	_console_key = _key_backquote,

	MAXIMUM_CONSOLE_LINE_LENGTH = 255,
	MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS = 16,

	MAXIMUM_COMPLETION_ITEMS = 256,
	MAXIMUM_UNCOLUMNIZED_COMPLETION_ITEMS = 16,
	NUMBER_OF_COMPLETION_COLUMNS = 4,

	NUMBER_OF_STATUS_STRINGS = 20,
	MAXIMUM_FULL_SIZE_STATUS_LINES = 10
};

/* ---------- types */

struct s_console_globals
{
	bool active;
	bool status_render;
	real open_timeout_seconds;
	terminal_gets_state input_state;
	char previous_commands[MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS][MAXIMUM_CONSOLE_LINE_LENGTH];
	short previous_command_count;
	short newest_previous_command_index;
	short selected_previous_command_index;
};

struct s_status_string
{
	c_static_string<256> format_string;
	unsigned long time_created;
	s_status_line line;
};

/* Consecutive status lines that look the same are drawn as one string. */
struct s_string_cache
{
	c_static_string<4096> string;
	long line_count;
	real alpha;
	real_rgb_color color;
	e_text_justification justification;
	e_font_id font;
	long line_height;
};

class c_pix_scope_event
{
public:
	c_pix_scope_event(wchar_t const *name)
	{
		pix_begin_event(name);
	}

	~c_pix_scope_event()
	{
		pix_end_event();
	}
};

/* ---------- prototypes */

FILE *console_open_init(int application_type);
void console_execute_commands(FILE *init);
static bool console_process_command(char const *command, bool interactive);
static void console_complete(void);
static char *console_get_token(void);
static inline void status_line_add_single(s_status_line *inStatusLine);
static void status_line_remove_single(s_status_line *status_line);
static void status_printf_va(char const *format, char *argument_list);
static void status_string_internal(char const *format_string, char const *string);
static bool status_line_visible(s_status_line const *line);
static void string_cache_initialize(e_font_id font, s_string_cache *cache);
static bool string_cache_add(s_string_cache *cache, char const *string, real alpha, real_rgb_color const &color, e_text_justification justification);
void string_cache_render(s_string_cache *cache, long *row);

/* ---------- globals */

static real_argb_color console_color = { 1.0f, 1.0f, 0.3f, 1.0f };
static long suggestion_current_index = NONE;

static s_console_globals console_globals;

bool *console_status_render = &console_globals.status_render;
bool console_dump_to_file = false;
bool console_dump_to_debug_display = false;
s_status_line *g_status_line_head = NULL;
s_status_line *g_status_line_tail = NULL;
s_status_string g_status_strings[NUMBER_OF_STATUS_STRINGS];
static char last_token[256];

/* ---------- code */

template<>
inline void c_flags_no_init<e_status_line_flags, unsigned long, k_status_line_flags_count>::set(e_status_line_flags bit, bool value)
{
	match_assert(STATIC_ARRAYS_H, 1477, valid_bit(bit));

	if (value)
	{
		m_flags |= ((unsigned long)1 << bit);
	}
	else
	{
		m_flags &= ~((unsigned long)1 << bit);
	}
}

void console_initialize(void)
{
	static bool x_once = true;

	if (x_once)
	{
		terminal_initialize();

		console_globals.status_render = true;
		memset(&console_globals.input_state, 0, sizeof(console_globals.input_state));
		console_globals.input_state.color = console_color;
		csstrnzcpy(console_globals.input_state.prompt, "H2( ", sizeof(console_globals.input_state.prompt));
		console_globals.input_state.result[0] = '\0';
		console_globals.newest_previous_command_index = NONE;
		console_globals.previous_command_count = 0;
		console_globals.selected_previous_command_index = NONE;

		debug_keys_initialize();

		for (long index = 0; index < NUMBEROF(g_status_strings); index++)
		{
			s_status_line *line = &g_status_strings[index].line;

			memset(line, 0, sizeof(*line));
			line->in_use = NULL;
			line->color = *global_real_rgb_white;
			line->alpha = 1.0f;
			status_line_add_single(line);
			line->flags.set(_status_line_left_justify_bit, true);
		}

		x_once = false;
	}
}

void console_execute_initial_commands(void)
{
	console_execute_commands(console_open_init(shell_application_type()));
}

void console_execute_file(char const *filename)
{
	console_execute_commands(fopen(filename, "r"));
}

void console_execute_commands(FILE *init)
{
	if (init)
	{
		char buffer[200];

		while (fgets(buffer, sizeof(buffer), init))
		{
			string_terminate_at_delimiter(buffer, EOL_STRING);
			console_process_command(buffer, false);
		}

		fclose(init);
	}
}

FILE *console_open_init(int application_type)
{
	FILE *init = NULL;
	c_static_string<256> filename;

	switch (application_type)
	{
	case _shell_application_editor:
		filename.print("editor_" INIT_FILE_NAME);
		break;
	case _shell_application_tool:
		switch (shell_tool_type())
		{
		case _shell_tool_interactive:
			filename.print("guerilla_" INIT_FILE_NAME);
			break;
		case _shell_tool_command_line:
			filename.print("tool_" INIT_FILE_NAME);
			break;
		default:
			filename.print("%s" INIT_FILE_NAME, shell_get_data_directory());
			break;
		}
		break;
	default:
		filename.print("%s" INIT_FILE_NAME, shell_get_data_directory());
		break;
	}

	fopen_s(&init, filename.get_string(), "r");

	return init;
}

bool console_get_command_slow(char const *command, c_static_string<256> *buffer)
{
	bool found = false;
	FILE *init = console_open_init(shell_application_type());
	long length = (long)strlen(command);

	if (init)
	{
		char temp[200];

		while (fgets(temp, sizeof(temp), init))
		{
			string_terminate_at_delimiter(temp, EOL_STRING);

			if (strncmp(command, temp, length) == 0)
			{
				buffer->set(temp);
				found = true;
			}
		}

		fclose(init);
	}

	return found;
}

void console_get_input_text(char *buffer, long buffer_size)
{
	csstrnzcpy(buffer, console_globals.input_state.result, buffer_size);
}

bool console_get_init_file_contents(e_shell_application_type application_type, c_wrapped_array<char> *out_command_buffer)
{
	match_assert(THIS_FILE, 750, out_command_buffer);

	FILE *init_file = console_open_init(application_type);

	if (init_file != NULL)
	{
		size_t bytes_read = fread(out_command_buffer->begin(), 1, out_command_buffer->count(), init_file);

		if (bytes_read < (size_t)out_command_buffer->count())
		{
			(*out_command_buffer)[(long)bytes_read] = '\0';
		}

		fclose(init_file);
	}

	return false;
}

void console_dispose(void)
{
	static bool x_once = true;

	if (x_once)
	{
		console_close();
		debug_keys_dispose();
		terminal_dispose();

		x_once = false;
	}
}

void console_initialize_for_new_map(void)
{
}

void console_open(bool open_debug_menu)
{
	if (!console_is_active())
	{
		if (open_debug_menu)
		{
			debug_menu_open();
		}
		else
		{
			memset(console_globals.input_state.result, 0, sizeof(console_globals.input_state.result));
			console_globals.active = terminal_gets_begin(&console_globals.input_state);
		}
	}
}

void console_close(void)
{
	if (console_globals.active)
	{
		terminal_gets_end(&console_globals.input_state);
		console_globals.active = false;
		console_globals.open_timeout_seconds = 0.1f;
	}
	else
	{
		debug_menu_close();
	}
}

void console_set_input_text(char const *text)
{
	csstrnzcpy(console_globals.input_state.result, text, sizeof(console_globals.input_state.result));
	edit_text_selection_reset(&console_globals.input_state.edit);
}

bool console_is_active(void)
{
	return console_globals.active || debug_menu_get_active();
}

bool console_is_empty(void)
{
	return console_globals.active && console_globals.input_state.result[0] == '\0';
}

bool console_is_active_or_debug_menu(void)
{
	return console_is_active() || debug_menu_get_active();
}

void console_update(real dt)
{
	bool closed = false;

	if (!shell_console_input_suppressed())
	{
		if (console_is_active() && !debug_menu_get_active())
		{
			for (short key_index = 0; key_index < console_globals.input_state.key_count; key_index++)
			{
				key_stroke const *key = &console_globals.input_state.keys[key_index];

				match_assert(THIS_FILE, 845, key->key_code!=NONE);

				switch (key->key_code)
				{
				case _console_key:
					console_close();
					closed = true;
					break;

				case _key_return:
				case _keypad_enter:
					if (console_globals.input_state.result[0])
					{
						console_process_command(console_globals.input_state.result, true);
						memset(console_globals.input_state.result, 0, sizeof(console_globals.input_state.result));
						edit_text_selection_reset(&console_globals.input_state.edit);
					}
					else
					{
						console_close();
						closed = true;
					}
					break;

				case _key_tab:
					console_complete();
					break;

				case _key_up_arrow:
					console_globals.selected_previous_command_index += 2;

				case _key_down_arrow:
					console_globals.selected_previous_command_index -= 1;
					console_globals.selected_previous_command_index = MAX(console_globals.selected_previous_command_index, 0);
					console_globals.selected_previous_command_index =
						MIN(console_globals.selected_previous_command_index, console_globals.previous_command_count - 1);

					if (console_globals.selected_previous_command_index != NONE)
					{
						long previous_command_index = (console_globals.newest_previous_command_index - console_globals.selected_previous_command_index +
							MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS) % MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS;
						char const *previous_command = console_globals.previous_commands[previous_command_index];

						csstrnzcpy(console_globals.input_state.result, previous_command, sizeof(console_globals.input_state.result));
						edit_text_selection_reset(&console_globals.input_state.edit);
					}
					break;

				default:
					last_token[0] = '\0';
					suggestion_current_index = 0;
					break;
				}
			}

			if (closed)
			{
				return;
			}
		}
		else if (!console_is_active())
		{
			if (!debug_menu_get_active())
			{
				key_stroke key;

				if (input_peek_key(&key) && !key.repeating && key.modifier_flags == 0 && key.key_code == _console_key)
				{
					input_get_key(&key);
					console_open(false);
				}

				debug_keys_update();
			}
		}

		console_globals.open_timeout_seconds = MAX(0.0f, console_globals.open_timeout_seconds - dt);
	}
}

void console_printf(char const *format, ...)
{
	if (is_main_thread())
	{
		char buffer[MAXIMUM_CONSOLE_LINE_LENGTH + sizeof(EOL_STRING)];
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(buffer, MAXIMUM_CONSOLE_LINE_LENGTH, format, arglist);
		va_end(arglist);

		terminal_printf(NULL, "%s", buffer);

		if (console_dump_to_file)
		{
			csstrnzcat(buffer, EOL_STRING, sizeof(buffer));
			write_to_error_file(_error_category_generic, _error_delayed, buffer, true);
		}

		if (console_dump_to_debug_display)
		{
			display_debug_string(buffer);
		}
	}
}

void console_clear(void)
{
	terminal_clear();
}

void console_warning(char const *format, ...)
{
	if (is_main_thread())
	{
		char buffer[MAXIMUM_CONSOLE_LINE_LENGTH + sizeof(EOL_STRING)];
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(buffer, MAXIMUM_CONSOLE_LINE_LENGTH, format, arglist);
		va_end(arglist);

		terminal_printf(global_real_argb_red, "%s", buffer);

		if (console_dump_to_file)
		{
			match_assert(THIS_FILE, 1003, strlen(EOL_STRING) <= 2);

			csstrnzcat(buffer, EOL_STRING, sizeof(buffer));
			write_to_error_file(_error_category_generic, _error_silent, buffer, true);
		}
	}
}

static bool console_process_command(char const *command, bool interactive)
{
	bool result = false;

	if (strlen(command) < MAXIMUM_CONSOLE_LINE_LENGTH)
	{
		console_globals.newest_previous_command_index =
			(console_globals.newest_previous_command_index + 1) % MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS;
		csstrnzcpy(console_globals.previous_commands[console_globals.newest_previous_command_index], command, MAXIMUM_CONSOLE_LINE_LENGTH);
		console_globals.previous_command_count = MIN(console_globals.previous_command_count + 1, MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS);
		console_globals.selected_previous_command_index = NONE;

		result = hs_compile_and_evaluate(command, interactive);
	}

	return result;
}

template<>
char const *c_static_string<1024>::append_print(char const *format, ...)
{
	va_list arglist;
	long current_length = length();

	match_assert(STATIC_ARRAYS_H, 872, format);
	match_assert(STATIC_ARRAYS_H, 873, current_length>=0 && current_length<NUMBEROF(m_string));

	va_start(arglist, format);
	cvsnzprintf(m_string + current_length, NUMBEROF(m_string) - current_length, format, arglist);
	va_end(arglist);

	return m_string;
}

template<typename t_type>
static t_type const &minimum(t_type const &left, t_type const &right)
{
	return left > right ? right : left;
}

static void console_complete(void)
{
	bool print_suggestions = false;

	if (last_token[0] == '\0')
	{
		char const *current_token = console_get_token();

		csstrnzcpy(last_token, current_token, sizeof(last_token));

		long insertion_point = console_globals.input_state.edit.insertion_point_index;

		if (insertion_point >= 0 && insertion_point < MAXIMUM_CONSOLE_LINE_LENGTH)
		{
			*(last_token + insertion_point) = '\0';
		}

		suggestion_current_index = NONE;
		print_suggestions = true;
	}

	char *token = console_get_token();
	char const *matching_items[MAXIMUM_COMPLETION_ITEMS];
	short matching_item_count = hs_tokens_enumerate(last_token, NONE, matching_items, NUMBEROF(matching_items));

	if (matching_item_count)
	{
		short item_index;
		short last_similar_character_index = SHORT_MAX;
		c_static_string<1024> print_buffer;
		bool columnize = matching_item_count > MAXIMUM_UNCOLUMNIZED_COMPLETION_ITEMS;

		print_buffer.clear();

		if (print_suggestions)
		{
			console_printf("");

			for (item_index = 0; item_index < matching_item_count; item_index++)
			{
				short character_index;

				last_similar_character_index = minimum<int>(last_similar_character_index, (int)strlen(matching_items[item_index]) - 1);

				for (character_index = 0; ; character_index++)
				{
					int character = matching_items[item_index][character_index];
					int current = tolower(character);
					int first = tolower(matching_items[0][character_index]);

					if (current != first || character_index > last_similar_character_index)
					{
						break;
					}
				}

				if (character_index != 0)
				{
					if (character_index >= (long)csstrnlen(last_token, MAXIMUM_CONSOLE_LINE_LENGTH))
					{
						last_similar_character_index = character_index - 1;
					}
				}

				if (columnize)
				{
					print_buffer.append_print("%s|t", matching_items[item_index]);

					if (item_index % NUMBER_OF_COMPLETION_COLUMNS == NUMBER_OF_COMPLETION_COLUMNS - 1)
					{
						console_printf("%s", print_buffer.get_string());
						print_buffer.clear();
					}
				}
				else
				{
					console_printf("%s", matching_items[item_index]);
				}
			}

			if (columnize && (item_index - 1) % NUMBER_OF_COMPLETION_COLUMNS != NUMBER_OF_COMPLETION_COLUMNS - 1)
			{
				console_printf(print_buffer.get_string());
			}

			match_assert(THIS_FILE, 1120, strlen(matching_items[0]) >= (last_similar_character_index+1));

			memcpy(token, matching_items[0], last_similar_character_index + 1);
			token[last_similar_character_index + 1] = '\0';
			console_globals.input_state.edit.insertion_point_index =
				(short)(&token[last_similar_character_index + 1] - console_globals.input_state.result);
			suggestion_current_index = strlen(matching_items[0]) == ((size_t)last_similar_character_index + 1) ? 1 : 0;
		}
		else
		{
			if (suggestion_current_index == matching_item_count)
			{
				suggestion_current_index = 0;
				csstrnzcpy(token, last_token, MAXIMUM_CONSOLE_LINE_LENGTH + 1);
				console_globals.input_state.edit.insertion_point_index =
					(short)(csstrnlen(last_token, MAXIMUM_CONSOLE_LINE_LENGTH) + 1);
			}
			else
			{
				match_assert(THIS_FILE, 1140, VALID_INDEX(suggestion_current_index, NUMBEROF(matching_items)));

				memcpy(token, matching_items[suggestion_current_index], strlen(matching_items[suggestion_current_index]));
				token[strlen(matching_items[suggestion_current_index])] = '\0';
				console_globals.input_state.edit.insertion_point_index =
					(short)(token + strlen(matching_items[suggestion_current_index]) - console_globals.input_state.result);
				suggestion_current_index++;
			}
		}
	}
}

static char *console_get_token(void)
{
	char *result = console_globals.input_state.result;
	char *last_space = strrchr(result, ' ') + 1;
	char *last_paren = strrchr(result, '(') + 1;
	char *last_quote = strrchr(result, '"') + 1;

	result = MAX(result, last_space);
	result = MAX(result, last_paren);
	result = MAX(result, last_quote);

	return result;
}

void status_lines_initialize(s_status_line *status_line, bool *flag, long count)
{
	memset(status_line, 0, sizeof(*status_line) * count);

	for (long index = 0; index < count; index++)
	{
		s_status_line *line = &status_line[index];

		line->in_use = flag;
		line->color = *global_real_rgb_white;
		line->alpha = 1.0f;
		status_line_add_single(line);
	}
}

void status_lines_initialize(s_status_line *status_line, bool *flag, char const *name, long count)
{
	memset(status_line, 0, sizeof(*status_line) * count);

	for (long index = 0; index < count; index++)
	{
		s_status_line *line = &status_line[index];

		line->in_use = flag;
		line->color = *global_real_rgb_white;
		line->alpha = 1.0f;
		status_line_add_single(line);
	}
}

static inline void status_line_add_single(s_status_line *inStatusLine)
{
	match_assert(THIS_FILE, 119, NULL == inStatusLine->prev);
	match_assert(THIS_FILE, 120, NULL == inStatusLine->next);

	inStatusLine->prev = g_status_line_tail;
	inStatusLine->next = NULL;

	if (inStatusLine->prev == NULL)
	{
		g_status_line_head = inStatusLine;
	}
	else
	{
		inStatusLine->prev->next = inStatusLine;
	}

	if (inStatusLine->next == NULL)
	{
		g_status_line_tail = inStatusLine;
	}
	else
	{
		inStatusLine->next->prev = inStatusLine;
	}
}

void status_lines_dispose(s_status_line *in_status_lines, long count)
{
	for (long status_line_index = 0; status_line_index < count; status_line_index++)
	{
		status_line_remove_single(&in_status_lines[status_line_index]);
	}
}

static void status_line_remove_single(s_status_line *status_line)
{
	match_assert(THIS_FILE, 149, status_line->next!=NULL || status_line==g_status_line_tail);
	match_assert(THIS_FILE, 150, status_line->prev!=NULL || status_line==g_status_line_head);

	if (status_line->prev != NULL)
	{
		status_line->prev->next = status_line->next;
	}
	else
	{
		g_status_line_head = status_line->next;
	}

	if (status_line->next != NULL)
	{
		status_line->next->prev = status_line->prev;
	}
	else
	{
		g_status_line_tail = status_line->prev;
	}

	status_line->next = NULL;
	status_line->prev = NULL;
}

void status_lines_clear_text(s_status_line *in_status_lines, long count)
{
	for (long status_line_index = 0; status_line_index < count; status_line_index++)
	{
		s_status_line *current_line = &in_status_lines[status_line_index];

		current_line->text.set("");
	}
}

void status_lines_set_flags(s_status_line *in_status_line, e_status_line_flags flag, bool value, long count)
{
	for (long status_line_index = 0; status_line_index < count; status_line_index++)
	{
		s_status_line *current_line = &in_status_line[status_line_index];

		current_line->flags.set(flag, value);
	}
}

void status_printf(char const *format, ...)
{
	if (is_main_thread())
	{
		va_list argument_list;

		va_start(argument_list, format);
		status_printf_va(format, argument_list);
		va_end(argument_list);
	}
}

static void status_printf_va(char const *format, char *argument_list)
{
	char buffer[1024];

	cvsnzprintf(buffer, sizeof(buffer), format, argument_list);
	status_string_internal(format, buffer);
}

static void status_string_internal(char const *format_string, char const *string)
{
	long count = NUMBEROF(g_status_strings);
	bool found = false;

	for (long index = 0; index < count; index++)
	{
		s_status_string *status_string = &g_status_strings[index];

		if (!status_string->line.text.is_empty() && status_string->format_string.is_equal(format_string))
		{
			status_string->time_created = system_milliseconds();
			status_string->line.text.set(string);
			found = true;
			break;
		}
	}

	if (!found)
	{
		for (long index = 0; index < count; index++)
		{
			s_status_string *status_string = &g_status_strings[index];
			s_status_line *line = &status_string->line;

			if (line->text.is_empty())
			{
				status_string->time_created = system_milliseconds();
				line->text.set(string);
				status_string->format_string.set(format_string);
				break;
			}
		}
	}
}

void status_strings(char const *unique_string, char const *string)
{
	if (is_main_thread())
	{
		char buffer[1024];
		csstrtok_data data;
		long count = 0;

		csstrnzcpy(buffer, string, sizeof(buffer));

		for (char *current_string = csstrtok(buffer, "\r\n", true, &data);
			current_string;
			current_string = csstrtok(NULL, "\r\n", true, &data))
		{
			c_static_string<256> current_unique_string;

			current_unique_string.print("%d%s", count, unique_string);
			status_string_internal(current_unique_string.get_string(), current_string);
			count++;
		}
	}
}

void status_line_draw(void)
{
	if (console_globals.status_render)
	{
		c_pix_scope_event event(L"status_line_draw");

		e_font_id terminal_font = _terminal_font;
		e_font_id normal_font = _full_screen_hud_message_font;
		e_font_id status_font;
		long const fade_start = 5000;
		long const fade_duration = 5000;
		long number_of_status_strings = NUMBEROF(g_status_strings);

		for (long index = 0; index < number_of_status_strings; index++)
		{
			s_status_string *status_string = &g_status_strings[index];
			s_status_line *line = &status_string->line;

			if (!line->text.is_empty())
			{
				long age = system_milliseconds() - status_string->time_created;

				if (age > fade_start + fade_duration)
				{
					line->text.clear();
				}
				else if (age > fade_start)
				{
					line->alpha = 1.0f - (real)(age - fade_start) / (real)fade_duration;
				}
				else
				{
					line->alpha = 1.0f;
				}
			}
		}

		{
			long line_count = 0;

			for (s_status_line *line = g_status_line_head; line; line = line->next)
			{
				if (status_line_visible(line))
				{
					line_count++;
				}
			}

			status_font = line_count > MAXIMUM_FULL_SIZE_STATUS_LINES ? terminal_font : normal_font;
		}

		{
			s_string_cache string_cache;
			long count = 0;

			string_cache_initialize(status_font, &string_cache);

			for (s_status_line *line = g_status_line_head; line; line = line->next)
			{
				if (status_line_visible(line))
				{
					char const *string_to_add;
					e_text_justification justification =
						line->flags.test(_status_line_left_justify_bit) ? _text_justification_left : _text_justification_right;

					if (line->flags.test(_status_line_blink_bit) && system_milliseconds() % 500 < 250)
					{
						string_to_add = "\r";
					}
					else
					{
						string_to_add = line->text.get_string();
					}

					bool result = string_cache_add(&string_cache, string_to_add, line->alpha, line->color, justification);

					if (!result)
					{
						string_cache_render(&string_cache, &count);
						string_cache_add(&string_cache, string_to_add, line->alpha, line->color, justification);
					}

					if (line->flags.test(_status_line_draw_once_bit))
					{
						line->text.clear();
					}
				}
			}

			string_cache_render(&string_cache, &count);
		}
	}
}

static bool status_line_visible(s_status_line const *line)
{
	bool visible = false;

	if ((!line->in_use || *line->in_use) &&
		!line->text.is_empty() &&
		!line->flags.test(_status_line_inhibit_drawing_bit))
	{
		visible = true;
	}

	return visible;
}

static void string_cache_initialize(e_font_id font, s_string_cache *cache)
{
	cache->string.clear();
	cache->font = font;
	cache->line_height = font_get_scaled_line_height(font);
}

static bool string_cache_add(s_string_cache *cache, char const *string, real alpha, real_rgb_color const &color, e_text_justification justification)
{
	bool add = false;

	if (cache->string.is_empty())
	{
		cache->color = color;
		cache->alpha = alpha;
		cache->justification = justification;
		cache->line_count = 0;
		add = true;
	}
	else if (cache->alpha == alpha &&
		cache->color.red == color.red &&
		cache->color.green == color.green &&
		cache->color.blue == color.blue &&
		justification == cache->justification)
	{
		add = true;
	}

	if (add)
	{
		cache->string.append(string);
		cache->string.append("\r");
		cache->line_count = cache->line_count + 1;
	}

	return add;
}

void string_cache_render(s_string_cache *cache, long *row)
{
	if (!cache->string.is_empty())
	{
		struct
		{
			real_argb_color shadow_color;
			real_argb_color color;
			rectangle2d bounds;
		} draw;

		draw.color.rgb = cache->color;
		draw.color.alpha = cache->alpha * 0.8f;
		draw.shadow_color.rgb = *global_real_rgb_black;
		draw.shadow_color.alpha = draw.color.alpha;

		draw.bounds.x0 = render.camera.window_bounds.x0;
		draw.bounds.x1 = render.camera.window_bounds.x1;
		draw.bounds.y0 = render.camera.window_bounds.y0 + (*row + 1) * cache->line_height;
		draw.bounds.y1 = draw.bounds.y0 + cache->line_count * cache->line_height;
		offset_rectangle2d(&draw.bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

		draw_string_set_draw_mode(cache->font, _text_style_plain, cache->justification, 0, &draw.color, &draw.shadow_color, false);
		rasterizer_draw_string(&draw.bounds, NULL, NULL, 0, cache->string.get_string());

		*row += cache->line_count;
		cache->string.clear();
	}
}
