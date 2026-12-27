#ifndef __GAME_OBJECT_COLLECTION_HELPERS_H__
#define __GAME_OBJECT_COLLECTION_HELPERS_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "sapien/scenario_object_collection_helper.h"

/* ---------- globals */

extern boost::shared_ptr<scenario_object_collection_helper> scenario_object_helper;
extern boost::shared_ptr<scenario_object_collection_helper> trigger_volume_helper;
extern boost::shared_ptr<scenario_object_collection_helper> starting_position_helper;
extern boost::shared_ptr<scenario_object_collection_helper> netgame_flag_helper;
extern boost::shared_ptr<scenario_object_collection_helper> netgame_equipment_helper;
extern boost::shared_ptr<scenario_object_collection_helper> editor_comment_helper;
extern boost::shared_ptr<scenario_object_collection_helper> static_spawn_zone_helper;
extern boost::shared_ptr<scenario_object_collection_helper> decorator_projected_decal_helper;
extern boost::shared_ptr<scenario_object_collection_helper> generic_position_helper;

#endif // __GAME_OBJECT_COLLECTION_HELPERS_H__
