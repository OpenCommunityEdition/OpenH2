/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "dialogs/edit_text.h"
#include "editor/editor_stubs.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/debug_keys.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\console.cpp"

#ifdef _XBOX
#define INITIAL_COMMANDS_FILE_NAME "d:\\init.txt"
#else
#define INITIAL_COMMANDS_FILE_NAME "init.txt"
#endif

enum
{
	_console_key = _key_backquote,

	MAXIMUM_CONSOLE_LINE_LENGTH = 255,
	MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS = 8,

	MAXIMUM_COMPLETION_ITEMS = 256,
	MAXIMUM_UNCOLUMNIZED_COMPLETION_ITEMS = 16,
	NUMBER_OF_COMPLETION_COLUMNS = 4,

	MAXIMUM_FULL_SIZE_STATUS_LINES = 20
};

/* ---------- types */

struct s_console_globals
{
	bool active;
	real open_timeout_seconds;
	terminal_gets_state input_state;
	char previous_commands[MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS][MAXIMUM_CONSOLE_LINE_LENGTH];
	short previous_command_count;
	short newest_previous_command_index;
	short selected_previous_command_index;
};

/* ---------- prototypes */

static bool console_process_command(char const *command, bool interactive);
static void console_complete(void);
static char *console_get_token(void);
static void status_line_add_single(status_line *inStatusLine);

/* ---------- globals */

static real_argb_color console_color = { 1.0f, 1.0f, 0.3f, 1.0f };

static s_console_globals console_globals;

unsigned char console_dump_to_file = false;
status_line *g_status_line_head = NULL;
status_line *g_status_line_tail = NULL;

/* ---------- code */

void console_initialize(void)
{
	terminal_initialize();

	console_globals.input_state.color = console_color;
	strcpy(console_globals.input_state.prompt, "halo( ");
	console_globals.input_state.result[0] = '\0';
	console_globals.newest_previous_command_index = NONE;
	console_globals.previous_command_count = 0;
	console_globals.selected_previous_command_index = NONE;

	debug_keys_initialize();
}

void console_execute_initial_commands(void)
{
	char buffer[200];
	FILE *init;

	if (!game_in_editor())
	{
		init = fopen(INITIAL_COMMANDS_FILE_NAME, "r");
	}
	else
	{
		init = fopen("editor_" INITIAL_COMMANDS_FILE_NAME, "r");
	}

	if (init)
	{
		while (fgets(buffer, sizeof(buffer) - 1, init))
		{
			strtok_debug(buffer, "\r\n\t");
			console_process_command(buffer, false);
		}

		fclose(init);
	}
}

void console_dispose(void)
{
	console_close();
	debug_keys_dispose();
	terminal_dispose();
}

void console_initialize_for_new_map(void)
{
}

void console_open(void)
{
	if (!console_globals.active)
	{
		console_globals.input_state.result[0] = '\0';
		console_globals.active = terminal_gets_begin(&console_globals.input_state);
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
}

bool console_is_active(void)
{
	return console_globals.active;
}

bool console_is_empty(void)
{
	return console_globals.active && console_globals.input_state.result[0] == '\0';
}

void console_update(real dt)
{
	if (console_globals.active)
	{
		short key_index;

		for (key_index = 0; key_index < console_globals.input_state.key_count; key_index++)
		{
			key_stroke const *key = &console_globals.input_state.keys[key_index];

			match_assert(THIS_FILE, 205, key->key_code!=NONE);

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

			case _key_down_arrow:
				console_globals.selected_previous_command_index -= 1;
				console_globals.selected_previous_command_index = MAX(console_globals.selected_previous_command_index, 0);
				console_globals.selected_previous_command_index =
					MIN(console_globals.selected_previous_command_index, console_globals.previous_command_count - 1);

				if (console_globals.selected_previous_command_index != NONE)
				{
					strcpy(console_globals.input_state.result,
						console_globals.previous_commands[(console_globals.newest_previous_command_index -
							console_globals.selected_previous_command_index + MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS) %
							MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS]);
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
			console_open();
		}
		else
		{
			debug_keys_update();
		}
	}

	console_globals.open_timeout_seconds = MAX(0.0f, console_globals.open_timeout_seconds - dt);
}

void console_printf(char const *format, ...)
{
	char buffer[1024];
	va_list arglist;

	va_start(arglist, format);
	vsprintf(buffer, format, arglist);
	buffer[MAXIMUM_CONSOLE_LINE_LENGTH] = '\0';

	terminal_printf(NULL, "%s", buffer);

	if (console_dump_to_file)
	{
		strncat_debug(buffer, "\r\n", sizeof(buffer));
		write_to_error_file(buffer, true);
	}

	va_end(arglist);
}

void console_clear(void)
{
	terminal_clear();
}

void console_warning(char const *format, ...)
{
	char buffer[1024];
	va_list arglist;

	va_start(arglist, format);
	vsprintf(buffer, format, arglist);
	buffer[MAXIMUM_CONSOLE_LINE_LENGTH] = '\0';

	terminal_printf(global_real_argb_red, "%s", buffer);

	if (console_dump_to_file)
	{
		strncat_debug(buffer, "\r\n", sizeof(buffer));
		write_to_error_file(buffer, true);
	}

	va_end(arglist);
}

static bool console_process_command(char const *command, bool interactive)
{
	console_globals.newest_previous_command_index =
		(console_globals.newest_previous_command_index + 1) % MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS;
	strcpy(console_globals.previous_commands[console_globals.newest_previous_command_index], command);
	console_globals.previous_command_count = MIN(console_globals.previous_command_count + 1, MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS);
	console_globals.selected_previous_command_index = NONE;

	return hs_compile_and_evaluate(command, interactive);
}

static void console_complete(void)
{
	char *token = console_get_token();
	char const *matching_items[MAXIMUM_COMPLETION_ITEMS];
	short matching_item_count = hs_tokens_enumerate(token, NONE, matching_items, NUMBEROF(matching_items));

	if (matching_item_count)
	{
		short last_similar_character_index = SHORT_MAX;
		short item_index;
		bool columnize = matching_item_count > MAXIMUM_UNCOLUMNIZED_COMPLETION_ITEMS;
		char print_buffer[1024];

		print_buffer[0] = '\0';
		console_printf("");

		for (item_index = 0; item_index < matching_item_count; item_index++)
		{
			short character_index;

			last_similar_character_index = MIN(last_similar_character_index, strlen(matching_items[item_index]) - 1);

			for (character_index = 0;
				tolower(matching_items[item_index][character_index]) == tolower(matching_items[0][character_index]) &&
					character_index <= last_similar_character_index;
				character_index++)
			{
			}

			last_similar_character_index = character_index - 1;

			if (columnize)
			{
				strcat(print_buffer, matching_items[item_index]);
				strcat(print_buffer, "|t");

				if (item_index % NUMBER_OF_COMPLETION_COLUMNS == NUMBER_OF_COMPLETION_COLUMNS - 1)
				{
					console_printf(print_buffer);
					print_buffer[0] = '\0';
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

		strncpy(token, matching_items[0], last_similar_character_index + 1);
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

void status_line_initialize(status_line *lines, bool *flag, long count)
{
	csmemset(lines, 0, sizeof(*lines) * count);

	for (long index = 0; index < count; index++)
	{
		status_line *line = &lines[index];

		line->in_use = flag;
		line->color = *global_real_rgb_white;
		status_line_add_single(line);
	}
}

static void status_line_add_single(status_line *inStatusLine)
{
	match_assert(THIS_FILE, 409, NULL == inStatusLine->prev);
	match_assert(THIS_FILE, 410, NULL == inStatusLine->next);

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

void status_line_draw(void)
{
	font_id terminal_font = _terminal_font;
	font_id normal_font = _large_body_text_font;
	short string_height = 0;
	long total_lines = 0;
	font_id status_font;

	for (status_line *line = g_status_line_head; line; line = line->next)
	{
		if (!line->in_use || *line->in_use)
		{
			total_lines++;
		}
	}

	status_font = total_lines > MAXIMUM_FULL_SIZE_STATUS_LINES ? terminal_font : normal_font;

	{
		font_header *header = font_get_header(status_font);
		long count;

		if (header)
		{
			string_height = header->ascending_height + header->descending_height + header->leading_height;
		}

		count = 0;

		for (status_line *line = g_status_line_head; line; line = line->next)
		{
			if ((!line->in_use || *line->in_use) && !TEST_FLAG(line->flags, _status_line_inhibit_drawing_bit))
			{
				long justification = TEST_FLAG(line->flags, _status_line_left_justify_bit) ? _text_justification_left : _text_justification_right;
				real_argb_color color;
				real_argb_color shadow_color;

				color.rgb = line->color;
				color.alpha = 0.5f;
				shadow_color.rgb = *global_real_rgb_black;
				shadow_color.alpha = color.alpha;

				if (TEST_FLAG(line->flags, _status_line_inhibit_drawing_bit) && system_milliseconds() % 500 < 250)
				{
				}
				else
				{
					rectangle2d bounds;

					bounds.x0 = render.camera.window_bounds.x0;
					bounds.x1 = render.camera.window_bounds.x1;
					bounds.y0 = render.camera.window_bounds.y0 + (count + 1) * string_height;
					bounds.y1 = bounds.y0 + string_height;
					offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

					draw_string_set_draw_mode(status_font, _text_style_plain, justification, 0, &color, &shadow_color);
					rasterizer_draw_string(&bounds, NULL, NULL, 0, line->text);
				}

				count++;
			}
		}
	}
}
