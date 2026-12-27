#ifndef __DAMAGE_RESISTANCES_H__
#define __DAMAGE_RESISTANCES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct s_model_definition;

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_block_definition global_damage_info_block;
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
bool damage_resistance_build_nodes(s_model_definition const *model, tag_block *nodes);
bool damage_info_postprocess(long model_index, bool for_editing);
#endif

#endif // __DAMAGE_RESISTANCES_H__
