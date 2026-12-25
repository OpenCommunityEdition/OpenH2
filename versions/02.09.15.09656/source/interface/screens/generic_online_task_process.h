#ifndef __GENERIC_ONLINE_TASK_PROCESS_H__
#define __GENERIC_ONLINE_TASK_PROCESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_screen_xbox_live_task_progress_dialog;

/* ---------- prototypes */

void online_generic_task_update_fuction_reload_online_menu_data_on_success(c_screen_xbox_live_task_progress_dialog *dialog);
void online_generic_task_update_function(c_screen_xbox_live_task_progress_dialog *dialog);
void online_generic_task_update_function_no_error_report_on_failure(c_screen_xbox_live_task_progress_dialog *dialog);
void online_generic_task_update_fuction_update_online_menu_data_on_success(c_screen_xbox_live_task_progress_dialog *dialog);

#endif // __GENERIC_ONLINE_TASK_PROCESS_H__
