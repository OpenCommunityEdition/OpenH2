#ifndef __SCENARIO_ENVIRONMENT_OBJECT_HELPERS_H__
#define __SCENARIO_ENVIRONMENT_OBJECT_HELPERS_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_scenario_environment_object_editing_synchronize_objects_bit = 0,
	_scenario_environment_object_editing_change_object_type_bit,
	NUMBER_OF_SCENARIO_ENVIRONMENT_OBJECT_EDITING_FLAGS
};

/* ---------- forward declarations */

class bit_vector;
class property_view_interface;
class scenario_object_collection_helper;
class scoped_tag_reference;

struct s_scenario_object;
struct scenario_environment_object;
struct structure_environment_object;

template<typename t_type>
class scenario_block_interface;

/* ---------- prototypes */

s_scenario_object *get_scenario_object_from_environment_object(scenario_environment_object const *environment_object);
structure_environment_object *get_structure_object_from_environment_object(scenario_environment_object const *environment_object);

void clean_orphaned_environment_objects(void);
void create_environment_objects(void);

bool can_change_object_type(scenario_block_interface<scenario_environment_object> const &environment_objects, bit_vector const &selection, scoped_tag_reference *model, tag_reference *object_definition_reference);
unsigned long valid_enviroment_object_flags(property_view_interface *property_view);
bool on_scenario_environment_object_flags_update(unsigned long flags, long bit_index, bool value, property_view_interface *property_view);

/* ---------- globals */

extern boost::shared_ptr<scenario_object_collection_helper> scenario_environment_object_helper;

extern flags_definition scenario_environment_object_editing_flags_definition;
extern unsigned long global_scenario_environment_object_editing_flags;

#endif // __SCENARIO_ENVIRONMENT_OBJECT_HELPERS_H__
