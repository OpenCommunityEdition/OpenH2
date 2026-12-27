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
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "shell/shell.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\main\\console.cpp"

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
	MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS = 8,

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

/* ---------- prototypes */

static FILE *console_open_init(void);
static bool console_process_command(char const *command, bool interactive);
static void console_complete(void);
static char *console_get_token(void);
static void status_line_add_single(s_status_line *inStatusLine);
static void status_printf_va(char const *format, char *argument_list);
static void status_string_internal(char const *format_string, char const *string);
static bool status_line_visible(s_status_line const *line);
static void string_cache_initialize(e_font_id font, s_string_cache *cache);
static bool string_cache_add(s_string_cache *cache, char const *string, real alpha, real_rgb_color const &color, e_text_justification justification);
static void string_cache_render(s_string_cache *cache, long *row);

/* ---------- globals */

static real_argb_color console_color = { 1.0f, 1.0f, 0.3f, 1.0f };

static s_console_globals console_globals;

bool *console_status_render = &console_globals.status_render;
bool console_dump_to_file = false;
bool console_dump_to_debug_display = false;
s_status_line *g_status_line_head = NULL;
s_status_line *g_status_line_tail = NULL;
s_status_string g_status_strings[NUMBER_OF_STATUS_STRINGS];

/* ---------- code */

void console_initialize(void)
{
	static bool x_once = true;

	if (x_once)
	{
		terminal_initialize();

		console_globals.status_render = true;
		console_globals.input_state.color = console_color;
		csstrnzcpy(console_globals.input_state.prompt, "halo( ", sizeof(console_globals.input_state.prompt));
		console_globals.input_state.result[0] = '\0';
		console_globals.newest_previous_command_index = NONE;
		console_globals.previous_command_count = 0;
		console_globals.selected_previous_command_index = NONE;

		debug_keys_initialize();

		for (long index = 0; index < NUMBEROF(g_status_strings); index++)
		{
			s_status_line *line = &g_status_strings[index].line;

			status_lines_initialize(line, NULL, 1);
			line->flags.set(_status_line_left_justify_bit, true);
		}

		x_once = false;
	}
}

void console_execute_initial_commands(void)
{
	FILE *init = console_open_init();

	if (init)
	{
		char buffer[200] = "";
		char *nextToken = NULL;

		while (fgets(buffer, sizeof(buffer) - 1, init))
		{
			strtok_s(buffer, "\r\n\t", &nextToken);
			console_process_command(buffer, false);
		}

		fclose(init);
	}
}

static FILE *console_open_init(void)
{
	FILE *init = NULL;

	switch (shell_application_type())
	{
	case _shell_application_editor:
		fopen_s(&init, "editor_" INIT_FILE_NAME, "r");
		break;
	case _shell_application_tool:
		fopen_s(&init, "tool_" INIT_FILE_NAME, "r");
		break;
	default:
		fopen_s(&init, INIT_FILE_NAME, "r");
		break;
	}

	return init;
}

bool console_get_command_slow(char const *command, c_static_string<256> *buffer)
{
	bool found = false;
	FILE *init = console_open_init();
	long length = strlen(command);

	if (init)
	{
		char temp[200] = "";
		char *nextToken = NULL;

		while (fgets(temp, sizeof(temp) - 1, init))
		{
			strtok_s(temp, "\r\n\t", &nextToken);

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
			console_globals.input_state.result[0] = '\0';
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

bool console_is_active(void)
{
	return console_globals.active || debug_menu_get_active();
}

bool console_is_empty(void)
{
	return console_globals.active && console_globals.input_state.result[0] == '\0';
}

void console_update(real dt)
{
	if (console_is_active() && !debug_menu_get_active())
	{
		for (short key_index = 0; key_index < console_globals.input_state.key_count; key_index++)
		{
			key_stroke const *key = &console_globals.input_state.keys[key_index];

			match_assert(THIS_FILE, 336, key->key_code!=NONE);

			switch (key->key_code)
			{
			case _console_key:
				console_close();
				break;

			case _key_return:
			case _keypad_enter:
				if (console_globals.input_state.result[0])
				{
					console_process_command(console_globals.input_state.result, true);
					console_globals.input_state.result[0] = '\0';
					csmemset(console_globals.input_state.result, 0, sizeof(console_globals.input_state.result));
					edit_text_selection_reset(&console_globals.input_state.edit);
				}
				else
				{
					console_close();
				}
				break;

			case _key_tab:
				console_complete();
				break;

			case _key_up_arrow:
				console_globals.selected_previous_command_index += 2;
				do { } while (0); // falls through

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
			}
		}
	}
	else
	{
		key_stroke key;

		if (input_peek_key(&key) && !key.repeating && key.key_code == _console_key)
		{
			input_get_key(&key);
			console_open(false);
		}
		else
		{
			debug_keys_update();
		}
	}

	console_globals.open_timeout_seconds = MAX(0.0f, console_globals.open_timeout_seconds - dt);
}

void console_printf(wchar_t const *format, ...)
{
	if (is_main_thread())
	{
		wchar_t buffer[MAXIMUM_CONSOLE_LINE_LENGTH + sizeof(EOL_STRING)];
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(buffer, MAXIMUM_CONSOLE_LINE_LENGTH, format, arglist);
		va_end(arglist);

#ifdef TAG_BUILD
		terminal_printf(NULL, c_string_resource(2269).c_str(), c_string_converter(buffer).get_wide());
#else
		terminal_printf(NULL, "%s", buffer);
#endif

		if (console_dump_to_file)
		{
			wcscat_s(buffer, sizeof(buffer), L"\r\n");
			write_to_error_file(_error_category_generic, _error_delayed, c_string_converter(buffer).get_utf8(), true);
		}

		if (console_dump_to_debug_display)
		{
			display_debug_string(c_string_converter(buffer).get_utf8());
		}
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

void console_warning(wchar_t const *format, ...)
{
	if (is_main_thread())
	{
		wchar_t buffer[MAXIMUM_CONSOLE_LINE_LENGTH + sizeof(EOL_STRING)];
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(buffer, MAXIMUM_CONSOLE_LINE_LENGTH, format, arglist);
		va_end(arglist);

#ifdef TAG_BUILD
		terminal_printf(global_real_argb_red, c_string_resource(2269).c_str(), c_string_converter(buffer).get_wide());
#else
		terminal_printf(global_real_argb_red, "%s", buffer);
#endif

		if (console_dump_to_file)
		{
			match_assert(THIS_FILE, 495, strlen(EOL_STRING) <= 2);

			wcscat_s(buffer, sizeof(buffer), L"\r\n");
			write_to_error_file(_error_category_generic, _error_silent, c_string_converter(buffer).get_utf8(), true);
		}
	}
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
			match_assert(THIS_FILE, 523, strlen(EOL_STRING) <= 2);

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
#ifndef TAG_BUILD
		main_status("console_command", "%s", command);
#endif

		console_globals.newest_previous_command_index =
			(console_globals.newest_previous_command_index + 1) % MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS;
		csstrnzcpy(console_globals.previous_commands[console_globals.newest_previous_command_index], command, MAXIMUM_CONSOLE_LINE_LENGTH);
		console_globals.previous_command_count = MIN(console_globals.previous_command_count + 1, MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS);
		console_globals.selected_previous_command_index = NONE;

		result = hs_compile_and_evaluate(command, interactive);

#ifndef TAG_BUILD
		main_status("console_command", NULL);
#endif
	}

	return result;
}

static void console_complete(void)
{
	char *token = console_get_token();
	char const *matching_items[MAXIMUM_COMPLETION_ITEMS];
	short matching_item_count = hs_tokens_enumerate(token, NONE, matching_items, NUMBEROF(matching_items));

	if (matching_item_count)
	{
		short item_index;
		short last_similar_character_index = SHORT_MAX;
		char print_buffer[1024];
		bool columnize = matching_item_count > MAXIMUM_UNCOLUMNIZED_COMPLETION_ITEMS;

		csstrnzcpy(print_buffer, "", sizeof(print_buffer));
		console_printf("");

		for (item_index = 0; item_index < matching_item_count; item_index++)
		{
			short character_index;

			last_similar_character_index = _tmpl_MIN<unsigned int>(last_similar_character_index, strlen(matching_items[item_index]) - 1);

			for (character_index = 0;
				tolower(matching_items[item_index][character_index]) == tolower(matching_items[0][character_index]) &&
					character_index <= last_similar_character_index;
				character_index++)
			{
			}

			last_similar_character_index = character_index - 1;

			if (columnize)
			{
				csstrnzcat(print_buffer, matching_items[item_index], sizeof(print_buffer));
				csstrnzcat(print_buffer, "|t", sizeof(print_buffer));

				if (item_index % NUMBER_OF_COMPLETION_COLUMNS == NUMBER_OF_COMPLETION_COLUMNS - 1)
				{
					console_printf(print_buffer);
					csstrnzcpy(print_buffer, "", sizeof(print_buffer));
				}
			}
			else
			{
				console_printf(matching_items[item_index]);
			}
		}

		if (columnize && (item_index - 1) % NUMBER_OF_COMPLETION_COLUMNS != NUMBER_OF_COMPLETION_COLUMNS - 1)
		{
			console_printf(print_buffer);
		}

		match_assert(THIS_FILE, 626, strlen(matching_items[0]) >= (last_similar_character_index+1));

		csmemcpy(token, matching_items[0], last_similar_character_index + 1);
		token[last_similar_character_index + 1] = '\0';
		console_globals.input_state.edit.insertion_point_index =
			&token[last_similar_character_index + 1] - console_globals.input_state.result;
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
	csmemset(status_line, 0, sizeof(*status_line) * count);

	for (long index = 0; index < count; index++)
	{
		s_status_line *line = &status_line[index];

		line->in_use = flag;
		line->color = *global_real_rgb_white;
		line->alpha = 1.0f;
		status_line_add_single(line);
	}
}

static void status_line_add_single(s_status_line *inStatusLine)
{
	match_assert(THIS_FILE, 640, NULL == inStatusLine->prev);
	match_assert(THIS_FILE, 641, NULL == inStatusLine->next);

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
			long count = 0;
			s_string_cache string_cache;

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
	cache->line_height = font_get_line_height(font);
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

static void string_cache_render(s_string_cache *cache, long *row)
{
	if (!cache->string.is_empty())
	{
		rectangle2d bounds;
		real_argb_color color;
		real_argb_color shadow_color;

		color.rgb = cache->color;
		color.alpha = cache->alpha * 0.5f;
		shadow_color.rgb = *global_real_rgb_black;
		shadow_color.alpha = color.alpha;

		bounds.x0 = render.camera.window_bounds.x0;
		bounds.x1 = render.camera.window_bounds.x1;
		bounds.y0 = render.camera.window_bounds.y0 + (*row + 1) * cache->line_height;
		bounds.y1 = bounds.y0 + cache->line_count * cache->line_height;
		offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

		draw_string_set_draw_mode(cache->font, _text_style_plain, cache->justification, 0, &color, &shadow_color);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, cache->string.get_string());

		*row += cache->line_count;
		cache->string.clear();
	}
}
