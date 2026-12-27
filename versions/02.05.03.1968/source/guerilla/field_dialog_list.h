#ifndef __FIELD_DIALOG_LIST_H__
#define __FIELD_DIALOG_LIST_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- globals */

/* the dialog of each field type, NULL: none */
extern CRuntimeClass* field_dialogs[NUMBER_OF_TAG_FIELD_TYPES];
extern const char* field_dialog_names[NUMBER_OF_TAG_FIELD_TYPES];

#endif // __FIELD_DIALOG_LIST_H__
