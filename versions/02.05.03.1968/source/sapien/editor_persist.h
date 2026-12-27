#ifndef __EDITOR_PERSIST_H__
#define __EDITOR_PERSIST_H__
#pragma once

/* ---------- headers */

#include "sapien/utility_wrappers.h"

/* ---------- constants */

enum persist_data_type
{
	_persist_data_type_configuration, // for each map in prefs\sapien.config
	_persist_data_type_unknown1, // neither loaded nor saved
	_persist_data_type_scenario, // in the scenario tag

	NUMBER_OF_EDITOR_PERSIST_TYPES
};

/* ---------- types */

class ibit_stream
{
public:
	ibit_stream(void const *buffer, long buffer_size) :
		data((char const *)buffer),
		size(buffer_size),
		pos(0)
	{
	}

	void read(void *buffer, int buffer_size);

	void read_string(char *string)
	{
		strcpy(string, data + pos);
		pos += strlen(data + pos) + 1;
	}

	char const *data;
	long size;
	long pos;
};

class obit_stream
{
public:
	obit_stream() :
		pos(0)
	{
	}

	void write(void const *buffer, int buffer_size);

	void write_string(char const *string)
	{
		write(string, strlen(string) + 1);
	}

	dynamic_array_wrapper<byte> data;
	long pos;
};

/* something that keeps its data between two sessions of the editor */
class editor_scenario_data
{
public:
	virtual char const *get_id() = 0;
	virtual void archive(obit_stream &stream) = 0;
	virtual void extract(ibit_stream *stream) = 0; // NULL: there is no data
};

/* ---------- prototypes */

void editor_initialize_persist_data();
void editor_dispose_persist_data();
void editor_initialize_persist_data_for_new_map();
void editor_dispose_persist_data_for_new_map();
void editor_save_persist_data();
void editor_register_scenario_data(editor_scenario_data *object, persist_data_type type);
void editor_deregister_scenario_data(editor_scenario_data *object, persist_data_type type);

#endif // __EDITOR_PERSIST_H__
