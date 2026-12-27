#ifndef __NETWORK_WEBSTATS_H__
#define __NETWORK_WEBSTATS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_map_memory_configuration;
struct game_options;
struct s_game_results;

/* ---------- prototypes */

void network_webstats_memory_initialize(e_map_memory_configuration memory_configuration);
void network_webstats_memory_dispose(void);
bool network_webstats_submit(void const *buffer, long size, char const *content_type);
bool network_webstats_submit_campaign_level_complete_results(game_options const *options);
bool network_webstats_submit_game_results(s_game_results const *game_results);
void network_webstats_disable(bool disabled);
void network_webstats_update(void);

#endif // __NETWORK_WEBSTATS_H__
