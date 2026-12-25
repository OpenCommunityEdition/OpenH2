#ifndef __ONLINE_ERROR_H__
#define __ONLINE_ERROR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_ui_error;

/* ---------- prototypes */

char const *online_error_get_string(dword hresult);
e_ui_error online_error_to_game_error_condition(dword error);

#endif // __ONLINE_ERROR_H__
