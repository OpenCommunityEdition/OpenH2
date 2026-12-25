#ifndef __MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT_H__
#define __MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_dashboard_launch
{
	_dashboard_launch_main_menu = 0,
	_dashboard_launch_memory,
	_dashboard_launch_network_configuration,
	_dashboard_launch_new_account,
	_dashboard_launch_account_management,
	_dashboard_launch_online_menu,
	k_dashboard_launch_count
};

/* ---------- prototypes */

bool xbox_demos_available(void);
void xbox_demos_launch(void);
bool xbox_content_downloader_available(void);
void xbox_content_download_launch(void);
void xbox_dashboard_launch(e_dashboard_launch reason);
void xbox_dashboard_launch_with_parameters(e_dashboard_launch reason, dword parameter1, dword parameter2, dword parameter3);

#endif // __MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT_H__
