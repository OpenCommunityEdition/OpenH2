#ifndef __SIMULATION_PRIORITY_H__
#define __SIMULATION_PRIORITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_replication_outgoing_event;
class c_simulation_event_definition;
struct s_entity_update_data;
struct s_simulation_entity;
struct s_simulation_view_telemetry_data;

/* ---------- prototypes */

real simulation_calculate_entity_creation_priority(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, real *out_relevance);
real simulation_calculate_entity_update_priority(s_simulation_entity const *entity, s_entity_update_data const *update_data, real *out_relevance, long *out_update_period);
real simulation_calculate_event_priority(c_simulation_event_definition *event_definition, c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
real simulation_get_event_zero_relevance_distance(c_simulation_event_definition *event_definition);

#endif // __SIMULATION_PRIORITY_H__
