/*
NETWORK_EVENT.CPP
*/

/* ---------- headers */

#include <ctype.h>
#include <stdarg.h>

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport_security.h"
#include "render/render.h"

/* ---------- constants */

enum
{
	k_network_event_maximum_length = 2048,
	k_network_event_maximum_categories = 1024,
	k_network_event_category_maximum_depth = 8,
	k_network_event_category_name_maximum_length = 64,
};

enum
{
	_network_event_response_display_bit = 0,
	_network_event_response_log_bit,
	_network_event_response_data_mine_bit,
	_network_event_response_critical_bit,
	k_network_event_response_flag_count,
};

/* ---------- macros */

#define strnlen csstrnlen

#define THIS_FILE "..\\networking\\network_event.cpp"

/* ---------- types */

struct s_network_event_category
{
	short identifier;
	short depth;
	char name[k_network_event_category_name_maximum_length];
	long current_display_level;
	long current_log_level;
	long parent_index;
	long first_child_index;
	long sibling_index;
};

/* ---------- prototypes */

static void network_event_generate(e_network_event_level event_level, long event_category_index, char const *format, char *arguments);
static unsigned long network_event_query(e_network_event_level event_level, long event_category_index);
static void network_event_dump_categories_recursive(long category_index);
static void network_event_set_properties_recursive(long category_index, long display_level, long log_level, bool set_siblings);
static void network_event_describe_category(long category_index, char *buffer, long buffer_length);
static long network_event_category_from_name(char const *event_name, bool create_if_missing);
static long network_event_parse_categories(char const *event_name, long maximum_category_count, long maximum_category_length, char category_names[][k_network_event_category_name_maximum_length]);
static long network_event_find_category(bool create_if_missing, long category_count, char const category_names[][k_network_event_category_name_maximum_length]);
static long network_event_find_category_recursive(long parent_category_index, bool create_if_missing, long category_count, char const category_names[][k_network_event_category_name_maximum_length]);
static void network_event_recalculate_minimum_level(void);
static void network_event_recalculate_minimum_category_level(void);

/* ---------- globals */

char const *k_network_event_level_names[k_network_event_level_count] =
{
	"verbose",
	"status",
	"message",
	"warning",
	"error",
	"critical",
};

char const *k_network_event_level_severity_strings[k_network_event_level_count] =
{
	"verbose",
	"status ",
	"message",
	"WARNING",
	"-ERROR-",
	"-FATAL-",
};

s_network_event_globals network_event_globals =
{
	false,
	true,
#ifdef DEBUG
	_network_event_level_warning,
	_network_event_level_message,
	_network_event_level_message,
#else
	_network_event_level_error,
	_network_event_level_error,
	_network_event_level_error,
#endif
	NONE,
	NONE,
	NULL,
};

/* ---------- public code */

c_network_event::c_network_event(void)
{
	m_event_level = _network_event_level_none;
	m_category_initialized = false;
	m_event_category_index = NONE;
}

bool c_network_event::query(e_network_event_level event_level)
{
	m_event_level = event_level;
	return network_event_level_query(event_level);
}

void c_network_event::generate(char *format, ...)
{
	if (network_event_globals.initialized && !m_category_initialized)
	{
		m_event_category_index = network_event_category_from_name(format, true);
		m_category_initialized = true;
	}

	va_list arguments;
	va_start(arguments, format);
	network_event_generate(m_event_level, m_event_category_index, format, arguments);
	va_end(arguments);
}

void network_event_initialize(void)
{
	error_enable_output_to_generic_file(_error_category_networking, false);

	network_event_globals.categories = data_new(
		"network events",
		k_network_event_maximum_categories,
		sizeof(s_network_event_category),
		0,
		THIS_FILE,
		176,
		g_normal_allocation);
	match_assert(THIS_FILE, 177, network_event_globals.categories);
	data_make_valid(network_event_globals.categories);

	long root_index = datum_new_at_absolute_index(network_event_globals.categories, 0);
	s_network_event_category *root_category = DATUM_GET(network_event_globals.categories, root_index, s_network_event_category);

	csstrnzcpy(root_category->name, "", sizeof(root_category->name));
	root_category->current_display_level = NONE;
	root_category->current_log_level = NONE;
	root_category->depth = 0;
	root_category->parent_index = NONE;
	root_category->first_child_index = NONE;
	root_category->sibling_index = NONE;

	network_event_globals.initialized = true;

	NETWORK_EVENT(_network_event_level_message, ("lifecycle: STARTUP"));

	network_event_recalculate_minimum_category_level();
	network_event_recalculate_minimum_level();
}

void network_event_update(void)
{
	network_event_recalculate_minimum_level();
}

void network_event_dispose(void)
{
	if (network_event_globals.categories != NULL)
	{
		data_make_invalid(network_event_globals.categories);
		data_dispose(network_event_globals.categories, THIS_FILE, 219);
		network_event_globals.categories = NULL;
	}

	network_event_globals.initialized = false;
}

void network_event_set_display_level_by_name(char const *event_name, long display_level)
{
	long category_index = network_event_category_from_name(event_name, true);
	if (category_index != NONE && display_level >= 0 && display_level < k_network_event_level_count)
	{
		network_event_set_properties_recursive(category_index, display_level, NONE, false);
		network_event_recalculate_minimum_category_level();
		network_event_recalculate_minimum_level();
	}
	else
	{
		error(_error_silent, "### ERROR invalid network event category '%s'", event_name);
	}
}

void network_event_set_log_level_by_name(char const *event_name, long log_level)
{
	long category_index = network_event_category_from_name(event_name, true);
	if (category_index != NONE && log_level >= 0 && log_level < k_network_event_level_count)
	{
		network_event_set_properties_recursive(category_index, NONE, log_level, false);
		network_event_recalculate_minimum_category_level();
		network_event_recalculate_minimum_level();
	}
	else
	{
		error(_error_silent, "### ERROR invalid network event category '%s'", event_name);
	}
}

void network_event_dump_categories(char const *event_name)
{
	long category_index = network_event_category_from_name(event_name, false);
	match_assert(THIS_FILE, 282, event_name);

	if (category_index != NONE)
	{
		error(_error_silent, "dumping categories:");
		network_event_dump_categories_recursive(category_index);
	}
	else
	{
		error(_error_silent, "### ERROR category '%s' not found", event_name);
	}
}

bool network_event_level_query(e_network_event_level event_level)
{
	return event_level >= network_event_globals.current_minimum_level;
}

/* ---------- private code */

static unsigned long network_event_query(e_network_event_level event_level, long event_category_index)
{
	unsigned long flags = 0;
	/* a guess: the code only shows that the parameter's address was taken, since it is not passed in a register */
	long const &category_index = event_category_index;

	match_assert(THIS_FILE, 313, event_level>=0 && event_level<k_network_event_level_count);

	if (network_event_globals.initialized && network_event_globals.enabled)
	{
		SET_BIT(flags, _network_event_response_display_bit, event_level >= network_event_globals.current_display_level);
		SET_BIT(flags, _network_event_response_log_bit, event_level >= network_event_globals.current_log_level);
		SET_BIT(flags, _network_event_response_data_mine_bit, event_level >= network_event_globals.current_data_mine_level);
		SET_BIT(flags, _network_event_response_critical_bit, event_level >= _network_event_level_critical);

		if (category_index != NONE)
		{
			s_network_event_category *category = DATUM_GET(network_event_globals.categories, event_category_index, s_network_event_category);

			if (category->current_display_level != NONE)
			{
				SET_BIT(flags, _network_event_response_display_bit, event_level >= category->current_display_level);
			}

			if (category->current_log_level != NONE)
			{
				SET_BIT(flags, _network_event_response_log_bit, event_level >= category->current_log_level);
			}
		}
	}

	return flags;
}

static void network_event_generate(e_network_event_level event_level, long event_category_index, char const *format, char *arguments)
{
	unsigned long flags = network_event_query(event_level, event_category_index);

	if (flags != 0)
	{
		char const *severity_string = k_network_event_level_severity_strings[event_level];
		char message[k_network_event_maximum_length];

		match_assert(THIS_FILE, 361, format);

		cvsnzprintf(message, sizeof(message), format, arguments);

		char time_string[256];
		time_string[0] = '\0';

		for (long session_index = 0; session_index < k_network_maximum_sessions; session_index++)
		{
			s_transport_secure_identifier id;
			char session_time_buf[256];
			unsigned long time = 0;

			if (network_session_time_get_id_and_time(session_index, &id, &time))
			{
				long time_msecs = time;
				long time_secs = time_msecs / 1000;
				long time_mins = time_secs / 60;
				long time_hrs = time_mins / 60;

				time_msecs %= 1000;
				time_secs %= 60;
				time_mins %= 60;

				csnzprintf(
					session_time_buf,
					sizeof(session_time_buf),
					"%02d:%02d:%02d.%03d%s",
					time_hrs,
					time_mins,
					time_secs,
					time_msecs,
					session_index == k_network_maximum_sessions - 1 ? "" : " ");
			}
			else
			{
				csnzprintf(
					session_time_buf,
					sizeof(session_time_buf),
					"            %s",
					session_index == k_network_maximum_sessions - 1 ? "" : " ");
			}

			csstrnzcat(time_string, session_time_buf, sizeof(time_string));
		}

		{
			char game_time_string[256];
			if (game_in_progress())
			{
				csnzprintf(game_time_string, sizeof(game_time_string), "g%06d f%07d", game_time_get(), render_globals.frame_index);
			}
			else
			{
				csnzprintf(game_time_string, sizeof(game_time_string), "        f%07d", render_globals.frame_index);
			}
			csstrnzcat(time_string, game_time_string, sizeof(time_string));
		}

		if (TEST_BIT(flags, _network_event_response_display_bit))
		{
			if (event_level >= _network_event_level_warning)
			{
				console_warning("%s", message);
			}
			else
			{
				console_printf("%s", message);
			}
		}

		if (TEST_BIT(flags, _network_event_response_log_bit))
		{
			error(_error_category_networking, _error_delayed, "NET %s %s %s", severity_string, time_string, message);
		}

		if (TEST_BIT(flags, _network_event_response_data_mine_bit))
		{
			data_mine_insert_network_event(event_level, message);
		}

		if (TEST_BIT(flags, _network_event_response_critical_bit))
		{
			static bool ignore_critical_events = false;
			if (!ignore_critical_events)
			{
				char critical_message[k_network_event_maximum_length];
				csnzprintf(critical_message, sizeof(critical_message), "critical network event encountered: %s", message);

				if (network_globals.halt_on_critical_events)
				{
					match_vassert(THIS_FILE, 451, false, critical_message);
				}

#ifdef DEBUG
				match_vwarn(THIS_FILE, 454, false, critical_message);
#else
				error(_error_category_networking, _error_log, critical_message);
#endif
			}
		}
	}
}

static void network_event_dump_categories_recursive(long category_index)
{
	while (category_index != NONE)
	{
		s_network_event_category *category = DATUM_GET(network_event_globals.categories, category_index, s_network_event_category);
		char category_buffer[1024];

		network_event_describe_category(category_index, category_buffer, sizeof(category_buffer));
		console_printf("  '%s'", category_buffer);

		network_event_dump_categories_recursive(category->first_child_index);
		category_index = category->sibling_index;
	}
}

static void network_event_set_properties_recursive(long category_index, long display_level, long log_level, bool set_siblings)
{
	while (category_index != NONE)
	{
		s_network_event_category *category = DATUM_GET(network_event_globals.categories, category_index, s_network_event_category);

		if (display_level != NONE)
		{
			match_assert(THIS_FILE, 498, display_level>=0 && display_level<k_network_event_level_count);
			category->current_display_level = display_level;
		}

		if (log_level != NONE)
		{
			match_assert(THIS_FILE, 504, log_level>=0 && log_level<k_network_event_level_count);
			category->current_log_level = log_level;
		}

		char category_buffer[1024];
		network_event_describe_category(category_index, category_buffer, sizeof(category_buffer));
		console_printf("set category: '%s'", category_buffer);

		network_event_set_properties_recursive(category->first_child_index, display_level, log_level, true);
		if (set_siblings)
		{
			category_index = category->sibling_index;
		}
		else
		{
			category_index = NONE;
		}
	}
}

static void network_event_describe_category(long category_index, char *buffer, long buffer_length)
{
	long category_indices[k_network_event_category_maximum_depth];
	long category_count = 0;

	match_assert(THIS_FILE, 536, buffer_length>0);
	match_assert(THIS_FILE, 537, buffer);

	while (category_index != NONE)
	{
		s_network_event_category *category = DATUM_GET(network_event_globals.categories, category_index, s_network_event_category);

		if (category->depth == 0)
		{
			match_assert(THIS_FILE, 547, category->parent_index==NONE);
			break;
		}

		match_assert(THIS_FILE, 552, category_count<k_network_event_category_maximum_depth);
		category_indices[category_count++] = category_index;
		category_index = category->parent_index;
	}

	csstrnzcpy(buffer, "", buffer_length);

	for (long i = category_count - 1; i >= 0; i--)
	{
		s_network_event_category *category = DATUM_GET(network_event_globals.categories, category_indices[i], s_network_event_category);
		csstrnzcat(buffer, category->name, buffer_length);
		if (i > 0)
		{
			csstrnzcat(buffer, ":", buffer_length);
		}
	}
}

static long network_event_category_from_name(char const *event_name, bool create_if_missing)
{
	long category_index = NONE;

	match_assert(THIS_FILE, 586, event_name);
	match_assert(THIS_FILE, 587, network_event_globals.initialized);

	char category_names[k_network_event_category_maximum_depth][k_network_event_category_name_maximum_length];
	long category_count = network_event_parse_categories(
		event_name,
		k_network_event_category_maximum_depth,
		k_network_event_category_name_maximum_length,
		category_names);

	category_index = network_event_find_category(create_if_missing, category_count, category_names);

	return category_index;
}

static long network_event_parse_categories(char const *event_name, long maximum_category_count, long maximum_category_length, char category_names[][k_network_event_category_name_maximum_length])
{
	char const *cursor = event_name;
	long category_count = 0;
	bool reached_end = false;
	bool error_occurred = false;

	do
	{
		char const *category_start = cursor;
		long category_length = 0;
		bool category_done = false;

		do
		{
			char current_char = *cursor;

			if (category_length >= maximum_category_length)
			{
				error(
					_error_silent,
					"### ERROR network event category substring #%d '%s' exceeded %d characters",
					category_count,
					category_start,
					maximum_category_length);
				error_occurred = true;
			}
			else if (isalnum(static_cast<byte>(current_char)) || current_char == '-' || current_char == '_')
			{
				cursor++;
				category_length++;
			}
			else
			{
				category_done = true;
				if (current_char == ':')
				{
					cursor++;
				}
			}
		} while (!category_done && !error_occurred);

		if (category_done)
		{
			if (category_length == 0)
			{
				reached_end = true;
			}
			else if (category_count >= maximum_category_count)
			{
				error(
					_error_silent,
					"### ERROR network event category #%d '%s' exceeded %d category substrings",
					category_count,
					cursor,
					maximum_category_count);
				error_occurred = true;
			}
			else
			{
				csstrnzcpy(category_names[category_count], category_start, maximum_category_length);
				category_names[category_count][category_length] = '\0';
				csstrnlwr(category_names[category_count], category_length);
				category_count++;
			}
		}
	} while (!reached_end && !error_occurred);

	match_vwarn(
		THIS_FILE,
		683,
		!error_occurred,
		csnzprintf(temporary, sizeof(temporary), "failed to parse network event '%s'", event_name));

	return category_count;
}

static long network_event_find_category(bool create_if_missing, long category_count, char const category_names[][k_network_event_category_name_maximum_length])
{
	long root_category_index = datum_absolute_index_to_index(network_event_globals.categories, 0);
	long category_index;

	if (category_count > 0)
	{
		category_index = network_event_find_category_recursive(root_category_index, create_if_missing, category_count, category_names);
	}
	else
	{
		category_index = root_category_index;
	}

	return category_index;
}

static long network_event_find_category_recursive(long parent_category_index, bool create_if_missing, long category_count, char const category_names[][k_network_event_category_name_maximum_length])
{
	s_network_event_category *parent_category = DATUM_GET(network_event_globals.categories, parent_category_index, s_network_event_category);
	long category_index = NONE;

	match_assert(THIS_FILE, 717, category_count>0);
	match_assert(THIS_FILE, 718, strnlen(category_names[0], NUMBEROF(category_names[0]))>0);

	for (long child_index = parent_category->first_child_index; child_index != NONE; )
	{
		s_network_event_category *child_category = DATUM_GET(network_event_globals.categories, child_index, s_network_event_category);

		if (strncmp_debug(child_category->name, category_names[0], sizeof(child_category->name)) == 0)
		{
			category_index = child_index;
			break;
		}

		child_index = child_category->sibling_index;
	}

	if (category_index == NONE && create_if_missing)
	{
		category_index = datum_new(network_event_globals.categories);
		if (category_index != NONE)
		{
			s_network_event_category *category = DATUM_GET(network_event_globals.categories, category_index, s_network_event_category);

			csstrnzcpy(category->name, category_names[0], sizeof(category->name));
			category->current_display_level = parent_category->current_display_level;
			category->current_log_level = parent_category->current_log_level;
			category->depth = parent_category->depth + 1;
			category->parent_index = parent_category_index;
			category->first_child_index = NONE;
			category->sibling_index = parent_category->first_child_index;
			parent_category->first_child_index = category_index;
		}
		else
		{
			error(
				_error_silent,
				"### ERROR network_event_find_category_recursive: ran out of categories creating '%s'",
				category_names[0]);
		}
	}

	if (category_index != NONE && category_count > 1)
	{
		category_index = network_event_find_category_recursive(category_index, create_if_missing, category_count - 1, &category_names[1]);
	}

	return category_index;
}

static void network_event_recalculate_minimum_level(void)
{
	match_assert(
		THIS_FILE,
		778,
		network_event_globals.current_minimum_category_level>=0 && network_event_globals.current_minimum_category_level<k_network_event_level_count);

	network_event_globals.current_minimum_level = network_event_globals.current_minimum_category_level;
	network_event_globals.current_minimum_level = MIN(network_event_globals.current_minimum_level, network_event_globals.current_display_level);
	network_event_globals.current_minimum_level = MIN(network_event_globals.current_minimum_level, network_event_globals.current_log_level);
	network_event_globals.current_minimum_level = MIN(network_event_globals.current_minimum_level, network_event_globals.current_data_mine_level);
}

static void network_event_recalculate_minimum_category_level(void)
{
	network_event_globals.current_minimum_category_level = _network_event_level_critical;

	c_data_iterator<s_network_event_category> iterator;
	iterator.begin(network_event_globals.categories);
	while (iterator.next())
	{
		s_network_event_category *category = iterator.get_datum();

		if (category->current_display_level != NONE)
		{
			match_assert(
				THIS_FILE,
				803,
				category->current_display_level>=0 && category->current_display_level<k_network_event_level_count);
			network_event_globals.current_minimum_category_level = MIN(network_event_globals.current_minimum_category_level, category->current_display_level);
		}

		if (category->current_log_level != NONE)
		{
			match_assert(
				THIS_FILE,
				809,
				category->current_log_level>=0 && category->current_log_level<k_network_event_level_count);
			network_event_globals.current_minimum_category_level = MIN(network_event_globals.current_minimum_category_level, category->current_log_level);
		}
	}
}
