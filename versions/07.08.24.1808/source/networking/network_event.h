#ifndef __NETWORK_EVENT_H__
#define __NETWORK_EVENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_network_event_level
{
	_network_event_level_verbose = 0,
	_network_event_level_status,
	_network_event_level_message,
	_network_event_level_warning,
	_network_event_level_error,
	_network_event_level_critical,
	k_network_event_level_count,
	_network_event_level_none = NONE
};

/* ---------- macros */

/* Logs an event when its level is enabled: NETWORK_EVENT(_network_event_level_error, ("transport: error %ld", error)); nothing is left of it in the tools of 2007. */
#ifdef TAG_BUILD
#define NETWORK_EVENT(level, format_and_arguments) {}
#else
#define NETWORK_EVENT(level, format_and_arguments) \
{ \
	static c_network_event event; \
	if (event.query(level)) \
	{ \
		event.generate format_and_arguments; \
	} \
}
#endif

/* ---------- forward declarations */

struct s_data_array;

/* ---------- types */

class c_network_event
{
public:
	c_network_event(void);
	bool query(e_network_event_level event_level);
	void generate(char *format, ...);

private:
	e_network_event_level m_event_level;
	bool m_category_initialized;
	long m_event_category_index;
};

struct s_network_event_globals
{
	bool initialized;
	bool enabled;
	long current_display_level;
	long current_log_level;
	long current_data_mine_level;
	long current_minimum_level;
	long current_minimum_category_level;
	s_data_array *categories;
};

/* ---------- prototypes */

void network_event_initialize(void);
void network_event_update(void);
void network_event_dispose(void);
void network_event_set_display_level_by_name(char const *event_name, long display_level);
void network_event_set_log_level_by_name(char const *event_name, long log_level);
void network_event_dump_categories(char const *event_name);
bool network_event_level_query(e_network_event_level event_level);

/* ---------- globals */

extern char const *k_network_event_level_names[k_network_event_level_count];
extern s_network_event_globals network_event_globals;

#endif // __NETWORK_EVENT_H__
