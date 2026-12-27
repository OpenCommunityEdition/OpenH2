#ifndef __NETWORK_DEBUG_DUMP_H__
#define __NETWORK_DEBUG_DUMP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

byte netdebug_initialize(char *title_string, char *build_identifier_string, char *system_identifier_string);
void netdebug_dispose(void);
void netdebug_report_string(char *custom_directory, char *identifier, void (*completion_routine)(void *), void *args, char *format, ...);
void netdebug_upload_file(char const *custom_directory, char const *path, void (*completion_routine)(void *), void *args);
void netdebug_submit_sql_query(char *catalog_name, char *sql_query_text, void (*completion_routine)(void *), void *args);

#endif // __NETWORK_DEBUG_DUMP_H__
