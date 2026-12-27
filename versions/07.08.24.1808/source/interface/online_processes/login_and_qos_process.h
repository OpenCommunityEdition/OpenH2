#ifndef __LOGIN_AND_QOS_PROCESS_H__
#define __LOGIN_AND_QOS_PROCESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void login_and_qos_process_reset();
bool login_and_qos_process_update_function(long task_index, bool *completed_successfully);

/* ---------- globals */

extern bool g_display_qos_results;

#endif // __LOGIN_AND_QOS_PROCESS_H__
