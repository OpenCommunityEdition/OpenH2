#ifndef __SQL_CLIENT_H__
#define __SQL_CLIENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/tools/ado.h"

/* ---------- types */

struct s_sql_client
{
	char sql_server[128];
	char sql_database[128];
	char sql_login[128];
	char sql_password[128];
	_ConnectionPtr sql_connection;
	bool initialized;
};

/* ---------- prototypes */

bool sql_client_initialize(s_sql_client *client, char const *sql_server, char const *sql_database, char const *sql_login, char const *sql_password);
void sql_client_dispose(s_sql_client *client);
bool sql_client_insert(s_sql_client *client, char const *command);
bool sql_client_update(s_sql_client *client, char const *command);
bool sql_client_select(s_sql_client *client, char const *command, long *records_selected_count);

#endif // __SQL_CLIENT_H__
