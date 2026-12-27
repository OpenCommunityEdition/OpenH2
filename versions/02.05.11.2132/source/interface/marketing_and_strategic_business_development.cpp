/*
MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "main/console.h"
#include "main/main.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "tag_files/files.h"

#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\marketing_and_strategic_business_development.cpp"

/* ---------- prototypes */

static void clean_up_for_image_launch(void);

/* ---------- globals */

static bool check_for_demos = true;
static bool demos_available;

/* ---------- code */

bool xbox_demos_available(void)
{
	file_reference file;

	if (check_for_demos)
	{
		if (file_reference_create_from_path(&file, "d:\\XDemos\\XDemos.xbe", false) &&
			file_exists(&file))
		{
			demos_available = true;
		}

		check_for_demos = false;
	}

	return demos_available;
}

void xbox_demos_launch(void)
{
	if (xbox_demos_available())
	{
		LAUNCH_DATA launch_data = {0};

		clean_up_for_image_launch();

		DEBUG_XBOX_MEMORY_CONSUMER("XLaunchNewImage", 82);
		XLaunchNewImage("d:\\XDemos\\XDemos.xbe", &launch_data);
		XLaunchNewImage(NULL, &launch_data);
		xbox_memory_consumer_end();

		while (true)
		{
		}
	}
	else
	{
		console_printf("XDEMOS not found");
	}
}

static void clean_up_for_image_launch(void)
{
	HRESULT hr;

	main_prepare_for_xlaunch_new_image();

	DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_PersistDisplay", 42);
	hr = IDirect3DDevice8_PersistDisplay(global_d3d_device);
	xbox_memory_consumer_end();

	match_vassert(THIS_FILE, 45, SUCCEEDED(hr), "IDirect3DDevice8_PersistDisplay() failed in clean_up_for_image_launch()");
}

void xbox_dashboard_launch(e_dashboard_launch_reason reason)
{
	match_assert(THIS_FILE, 102, reason<k_number_of_dashboard_launch_reasons);

	{
		dword reason_table[k_number_of_dashboard_launch_reasons] =
		{
			XLD_LAUNCH_DASHBOARD_MAIN_MENU,
			XLD_LAUNCH_DASHBOARD_ERROR,
			XLD_LAUNCH_DASHBOARD_MEMORY,
			XLD_LAUNCH_DASHBOARD_SETTINGS,
			XLD_LAUNCH_DASHBOARD_MUSIC,
			XLD_LAUNCH_DASHBOARD_NETWORK_CONFIGURATION,
			XLD_LAUNCH_DASHBOARD_NEW_ACCOUNT_SIGNUP,
			XLD_LAUNCH_DASHBOARD_ACCOUNT_MANAGEMENT,
			XLD_LAUNCH_DASHBOARD_ONLINE_MENU
		};
		LAUNCH_DATA launch_data = {0};
		LD_LAUNCH_DASHBOARD *launch_dashboard = (LD_LAUNCH_DASHBOARD *)&launch_data;

		clean_up_for_image_launch();

		launch_dashboard->dwReason = reason_table[reason];

		DEBUG_XBOX_MEMORY_CONSUMER("XLaunchNewImage", 124);
		XLaunchNewImage(NULL, &launch_data);
		xbox_memory_consumer_end();

		while (true)
		{
		}
	}
}
