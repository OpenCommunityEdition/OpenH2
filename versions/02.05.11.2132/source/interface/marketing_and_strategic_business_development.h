#ifndef __MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT_H__
#define __MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_dashboard_launch_reason
{
	_dashboard_launch_main_menu = 0,
	_dashboard_launch_error,
	_dashboard_launch_memory,
	_dashboard_launch_settings,
	_dashboard_launch_music,
	_dashboard_launch_network_configuration,
	_dashboard_launch_new_account,
	_dashboard_launch_account_management,
	_dashboard_launch_online_menu,
	k_number_of_dashboard_launch_reasons
};

/* ---------- prototypes */

#ifdef _XBOX
bool xbox_demos_available(void);
void xbox_demos_launch(void);
void xbox_dashboard_launch(e_dashboard_launch_reason reason);
#else
#define xbox_demos_available() false
#define xbox_demos_launch()
#define xbox_dashboard_launch(reason)
#endif

#endif // __MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT_H__
