#ifndef __AI_DIALOGUE_IMPORTER_H__
#define __AI_DIALOGUE_IMPORTER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

#ifdef TAG_BUILD
void import_dialogue_globals(void);
void import_dialogue(char **arguments);
void dialogue_definition_update_vocalizations(long dialogue_index);
#endif

#endif // __AI_DIALOGUE_IMPORTER_H__
