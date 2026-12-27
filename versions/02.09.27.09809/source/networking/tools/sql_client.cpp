/* ---------- headers */

#include "networking/tools/sql_client.h"
#include "cseries/cseries_errors.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\tools\\sql_client.cpp"

/* ---------- prototypes */

bool sql_client_execute_non_query(s_sql_client *client, char const *sql_command);
bool sql_client_execute_select(s_sql_client *client, char const *sql_command, long *records_selected_count);
bool sql_client_open_connection(s_sql_client *client);
void sql_client_close_connection(s_sql_client *sql_client);
bool sql_client_execute_command(_CommandPtr command, _RecordsetPtr &results);
void sql_client_dispose_results(_RecordsetPtr &results);
void sql_client_report_com_error(_com_error &com_error);

/* ---------- public code */

bool sql_client_initialize(
	s_sql_client *client,
	char const *sql_server,
	char const *sql_database,
	char const *sql_login,
	char const *sql_password)
{
	match_assert(THIS_FILE, 32, client);
	match_assert(THIS_FILE, 33, sql_server);
	match_assert(THIS_FILE, 34, sql_database);
	match_assert(THIS_FILE, 35, sql_login);
	match_assert(THIS_FILE, 36, sql_password);

	bool success = SUCCEEDED(CoInitialize(NULL));
	if (!success)
	{
		error(_error_silent, "failed to initialize COM in sql_client");
	}
	else
	{
		csstrnzcpy(client->sql_server, sql_server, sizeof(client->sql_server));
		csstrnzcpy(client->sql_database, sql_database, sizeof(client->sql_database));
		csstrnzcpy(client->sql_login, sql_login, sizeof(client->sql_login));
		csstrnzcpy(client->sql_password, sql_password, sizeof(client->sql_password));
		client->sql_connection = NULL;
		success = sql_client_open_connection(client);
		if (!success)
		{
			error(_error_silent, "failed to open sql connection");
		}
		else
		{
			client->sql_connection->Errors->Clear();
			client->initialized = true;
		}
	}

	return success;
}

void sql_client_dispose(
	s_sql_client *client)
{
	match_assert(THIS_FILE, 71, client);
	match_assert(THIS_FILE, 72, client->initialized);

	sql_client_close_connection(client);
	CoUninitialize();
}

bool sql_client_insert(
	s_sql_client *client,
	char const *command)
{
	match_assert(THIS_FILE, 87, client);
	match_assert(THIS_FILE, 88, client->initialized);
	match_assert(THIS_FILE, 89, command);

	bool success = sql_client_execute_non_query(client, command);
	if (!success)
	{
		error(_error_silent, "sql client insert failed");
	}

	return success;
}

bool sql_client_update(
	s_sql_client *client,
	char const *command)
{
	match_assert(THIS_FILE, 106, client);
	match_assert(THIS_FILE, 107, client->initialized);
	match_assert(THIS_FILE, 108, command);

	bool success = sql_client_execute_non_query(client, command);
	if (!success)
	{
		error(_error_silent, "sql client update failed");
	}

	return success;
}

bool sql_client_select(
	s_sql_client *client,
	char const *command,
	long *records_selected_count)
{
	match_assert(THIS_FILE, 126, client);
	match_assert(THIS_FILE, 127, client->initialized);
	match_assert(THIS_FILE, 128, command);

	bool success = sql_client_execute_select(client, command, records_selected_count);
	if (!success)
	{
		error(_error_silent, "sql client select failed");
	}

	return success;
}

/* ---------- private code */

bool sql_client_execute_non_query(
	s_sql_client *client,
	char const *sql_command)
{
	_CommandPtr command;
	_RecordsetPtr results;

	match_assert(THIS_FILE, 180, client);
	match_assert(THIS_FILE, 181, client->initialized);
	match_assert(THIS_FILE, 182, sql_command);

	bool success = SUCCEEDED(command.CreateInstance(__uuidof(Command)));
	if (success)
	{
		command->PutRefActiveConnection(client->sql_connection);
		command->CommandText = sql_command;
		client->sql_connection->Errors->Clear();
		success = sql_client_execute_command(command, results);
		if (!success)
		{
			error(_error_silent, "failed to execute sql non query command");
		}
		else
		{
			sql_client_dispose_results(results);
		}
	}

	return success;
}

bool sql_client_execute_select(
	s_sql_client *client,
	char const *sql_command,
	long *records_selected_count)
{
	_CommandPtr command;
	_RecordsetPtr results;

	match_assert(THIS_FILE, 220, client);
	match_assert(THIS_FILE, 221, client->initialized);
	match_assert(THIS_FILE, 222, sql_command);
	match_assert(THIS_FILE, 223, records_selected_count);

	*records_selected_count = 0;

	bool success = SUCCEEDED(command.CreateInstance(__uuidof(Command)));
	if (success)
	{
		success = SUCCEEDED(results.CreateInstance(__uuidof(Recordset)));
		if (success)
		{
			command->PutRefActiveConnection(client->sql_connection);
			command->CommandText = sql_command;
			client->sql_connection->Errors->Clear();
			success = sql_client_execute_command(command, results);
			if (!success)
			{
				error(_error_silent, "failed to execute sql non query command");
			}
			else
			{
				if (!results->EndOfFile)
				{
					results->MoveFirst();
					while (!results->EndOfFile)
					{
						(*records_selected_count)++;
						results->MoveNext();
					}
				}
				sql_client_dispose_results(results);
			}
		}
	}

	return success;
}

bool sql_client_open_connection(
	s_sql_client *client)
{
	bool success = false;

	match_assert(THIS_FILE, 270, client);

	try
	{
		HRESULT result = client->sql_connection.CreateInstance(__uuidof(Connection));
		if (SUCCEEDED(result))
		{
			char connection_string[512];

			csnzprintf(
				connection_string,
				sizeof(connection_string),
				"Provider=sqloledb;Data Source=%s;Initial Catalog=%s;User Id=%s;Password=%s;",
				client->sql_server,
				client->sql_database,
				client->sql_login,
				client->sql_password);
			success = SUCCEEDED(client->sql_connection->Open(connection_string, "", "", adConnectUnspecified));
		}
		else
		{
			error(_error_silent, "failed to create SQL connection");
		}
	}
	catch (_com_error &com_error)
	{
		sql_client_report_com_error(com_error);
	}

	return success;
}

void sql_client_close_connection(
	s_sql_client *sql_client)
{
	match_assert(THIS_FILE, 309, sql_client);
	match_assert(THIS_FILE, 310, sql_client->initialized);
	match_assert(THIS_FILE, 311, sql_client->sql_connection != NULL);

	try
	{
		HRESULT result = sql_client->sql_connection->Close();
		if (FAILED(result))
		{
			error(_error_silent, "failed to clise sql connection");
		}
	}
	catch (_com_error &com_error)
	{
		sql_client_report_com_error(com_error);
	}
	sql_client->sql_connection = NULL;
}

bool sql_client_execute_command(
	_CommandPtr command,
	_RecordsetPtr &results)
{
	bool success = false;

	try
	{
		results = command->Execute(NULL, NULL, adCmdText);
		if (results != NULL)
		{
			success = true;
		}
	}
	catch (_com_error &com_error)
	{
		sql_client_report_com_error(com_error);
		success = false;
	}

	return success;
}

void sql_client_dispose_results(
	_RecordsetPtr &results)
{
	if (results != NULL)
	{
		try
		{
			HRESULT result = results->Close();
			if (FAILED(result))
			{
				error(_error_silent, "failed to dispose sql results");
			}
		}
		catch (_com_error &com_error)
		{
			if (HRESULT_CODE(com_error.Error()) != adErrObjectClosed)
			{
				sql_client_report_com_error(com_error);
			}
		}
		results = NULL;
	}
}

void sql_client_report_com_error(
	_com_error &com_error)
{
	error(
		_error_silent,
		"COM error: Code= 0x%08lX (%s) Source= %s, Description= %s",
		com_error.Error(),
		com_error.ErrorMessage(),
		(char const *)com_error.Source(),
		(char const *)com_error.Description());
}
