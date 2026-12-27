#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_event.cpp"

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

void network_event_generate(e_network_event_level event_level, long event_category_index, char const *format, char *arguments);
void network_event_dump_categories_recursive(long category_index);
void network_event_set_properties_recursive(long category_index, long display_level, long log_level, bool set_siblings);
void network_event_describe_category(long category_index, char *buffer, long buffer_length);
long network_event_category_from_name(char const *event_name, bool create_if_missing);
long network_event_find_category_recursive(long parent_category_index, bool create_if_missing, long category_count, char const category_names[][k_network_event_category_name_maximum_length]);
void network_event_recalculate_minimum_level(void);
void network_event_recalculate_minimum_category_level(void);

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
	match_assert(THIS_FILE, 294, event_name);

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

/* ---------- private code */

void network_event_dump_categories_recursive(long category_index)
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

void network_event_set_properties_recursive(long category_index, long display_level, long log_level, bool set_siblings)
{
	while (category_index != NONE)
	{
		s_network_event_category *category = DATUM_GET(network_event_globals.categories, category_index, s_network_event_category);

		if (display_level != NONE)
		{
			match_assert(THIS_FILE, 522, display_level>=0 && display_level<k_network_event_level_count);
			category->current_display_level = display_level;
		}

		if (log_level != NONE)
		{
			match_assert(THIS_FILE, 528, log_level>=0 && log_level<k_network_event_level_count);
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

void network_event_describe_category(long category_index, char *buffer, long buffer_length)
{
	long category_indices[k_network_event_category_maximum_depth];
	long category_count = 0;

	match_assert(THIS_FILE, 560, buffer_length>0);
	match_assert(THIS_FILE, 561, buffer);

	while (category_index != NONE)
	{
		s_network_event_category *category = DATUM_GET(network_event_globals.categories, category_index, s_network_event_category);

		if (category->depth == 0)
		{
			match_assert(THIS_FILE, 571, category->parent_index==NONE);
			break;
		}

		match_assert(THIS_FILE, 576, category_count<k_network_event_category_maximum_depth);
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

long network_event_find_category_recursive(long parent_category_index, bool create_if_missing, long category_count, char const category_names[][k_network_event_category_name_maximum_length])
{
	s_network_event_category *parent_category = DATUM_GET(network_event_globals.categories, parent_category_index, s_network_event_category);
	long category_index = NONE;

	match_assert(THIS_FILE, 741, category_count>0);
	match_assert(THIS_FILE, 742, strnlen(category_names[0], NUMBEROF(category_names[0]))>0);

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
