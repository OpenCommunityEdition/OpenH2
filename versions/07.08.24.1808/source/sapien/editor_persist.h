#ifndef __EDITOR_PERSIST_H__
#define __EDITOR_PERSIST_H__
#pragma once

/* ---------- headers */

#include "sapien/utility_wrappers.h"

/* ---------- constants */

enum persist_data_type
{
	_persist_data_type_configuration, // for each map in prefs\sapien.cfg

	NUMBER_OF_EDITOR_PERSIST_TYPES
};

/* ---------- types */

class structured_resource_node;

/* something that keeps its data between two sessions of the editor */
class editor_scenario_data
{
public:
	virtual wchar_t const *get_id() = 0;
	virtual void archive(structured_resource_node &node) = 0;
	virtual void extract(structured_resource_node const &node) = 0;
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
