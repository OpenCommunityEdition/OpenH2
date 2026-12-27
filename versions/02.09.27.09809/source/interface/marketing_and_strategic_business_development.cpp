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
#include "networking/online/online_account_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\marketing_and_strategic_business_development.cpp"

enum
{
	k_xonline_logon_state_data_size = 512
};

/* ---------- types */

/* From xonline.h, which cannot be included together with online_account_xbox.h. */
struct XONLINE_LOGON_STATE
{
	BYTE bType;
	BYTE bVersion;
	WORD cbSize;
	BYTE Data[k_xonline_logon_state_data_size];
};

struct LD_DOWNLOADER
{
	DWORD dwID;
	DWORD dwBitFilter;
	BYTE bPremiumLogonPort;
	BYTE Reserved1[3];
	DWORD Reserved2;
	XONLINE_LOGON_STATE LogonState;
	BYTE UserDefined[MAX_LAUNCH_DATA_SIZE - 16 - sizeof(XONLINE_LOGON_STATE)];
};

/* ---------- prototypes */

extern "C" HRESULT WINAPI XOnlineSaveLogonState(XONLINE_LOGON_STATE *logon_state);

static void clean_up_for_image_launch(e_dashboard_launch reason);

/* ---------- globals */

static bool check_for_demos = true;
static bool demos_available;
static bool check_for_downloader = true;
static bool downloader_available;

/* ---------- code */

bool xbox_demos_available(void)
{
	s_file_reference file;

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

		clean_up_for_image_launch(_dashboard_launch_main_menu);

		DEBUG_XBOX_MEMORY_CONSUMER("XLaunchNewImage", 96);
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

static void clean_up_for_image_launch(e_dashboard_launch reason)
{
	HRESULT hr;

	main_prepare_for_xlaunch_new_image();

	if (reason != _dashboard_launch_account_management)
	{
		online_logout();
	}

	DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_PersistDisplay", 53);
	hr = IDirect3DDevice8_PersistDisplay(global_d3d_device);
	xbox_memory_consumer_end();

	if (FAILED(hr))
	{
		error(_error_silent, "IDirect3DDevice8_PersistDisplay() failed w/ hr= #0x%08lX in clean_up_for_image_launch()", hr);
	}
}

bool xbox_content_downloader_available(void)
{
	s_file_reference file;

	if (check_for_downloader)
	{
		if (file_reference_create_from_path(&file, "d:\\Downloader.xbe", false) &&
			file_exists(&file))
		{
			downloader_available = true;
		}

		check_for_downloader = false;
	}

	return downloader_available;
}

void xbox_content_download_launch(void)
{
	if (xbox_content_downloader_available())
	{
		LD_DOWNLOADER launch_data = {0};
		XONLINE_LOGON_STATE logon_state;
		HRESULT hr;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineSaveLogonState", 143);
		hr = XOnlineSaveLogonState(&logon_state);
		xbox_memory_consumer_end();

		if (SUCCEEDED(hr))
		{
			launch_data.LogonState = logon_state;
		}

		clean_up_for_image_launch(_dashboard_launch_main_menu);

		DEBUG_XBOX_MEMORY_CONSUMER("XLaunchNewImage", 154);
		XLaunchNewImage("d:\\Downloader.xbe", (LAUNCH_DATA *)&launch_data);
		XLaunchNewImage(NULL, (LAUNCH_DATA *)&launch_data);
		xbox_memory_consumer_end();

		while (true)
		{
		}
	}
	else
	{
		console_printf("DOWNLOADER not found");
	}
}

void xbox_dashboard_launch(e_dashboard_launch reason)
{
	xbox_dashboard_launch_with_parameters(reason, 0, 0, 0);
}

void xbox_dashboard_launch_with_parameters(
	e_dashboard_launch reason,
	dword context,
	dword parameter1,
	dword parameter2)
{
	match_assert(THIS_FILE, 184, reason<k_dashboard_launch_count);

	dword reason_table[k_dashboard_launch_count] =
	{
		XLD_LAUNCH_DASHBOARD_MAIN_MENU,
		XLD_LAUNCH_DASHBOARD_MEMORY,
		XLD_LAUNCH_DASHBOARD_NETWORK_CONFIGURATION,
		XLD_LAUNCH_DASHBOARD_NEW_ACCOUNT_SIGNUP,
		XLD_LAUNCH_DASHBOARD_ACCOUNT_MANAGEMENT,
		XLD_LAUNCH_DASHBOARD_ONLINE_MENU
	};
	LD_LAUNCH_DASHBOARD launch_data = {0};

	clean_up_for_image_launch(reason);

	launch_data.dwReason = reason_table[reason];
	launch_data.dwContext = context;
	launch_data.dwParameter1 = parameter1;
	launch_data.dwParameter2 = parameter2;

	DEBUG_XBOX_MEMORY_CONSUMER("XLaunchNewImage", 213);
	XLaunchNewImage(NULL, (LAUNCH_DATA *)&launch_data);
	xbox_memory_consumer_end();

	while (true)
	{
	}
}
