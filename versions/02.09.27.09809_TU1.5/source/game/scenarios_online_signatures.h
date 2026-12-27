#ifndef __SCENARIOS_ONLINE_SIGNATURES_H__
#define __SCENARIOS_ONLINE_SIGNATURES_H__
#pragma once

/* ---------- headers */

#include "input/controllers.h"

/* ---------- prototypes */

bool scenarios_online_signatures_start_download(e_controller_index controller_index);
bool scenarios_online_signatures_downloading(void);
bool scenarios_online_signatures_ready(void);
void scenarios_online_signatures_clear_ready_flag(void);

#endif // __SCENARIOS_ONLINE_SIGNATURES_H__
