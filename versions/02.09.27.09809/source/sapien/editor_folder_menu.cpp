/* ---------- headers */

#include "stdafx.h"
#include "ai/sector.h"
#include "main/console.h"
#include "main/main.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_folder_menu.h"
#include "sapien/editor_save.h"
#include "sapien/resource.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "toolbox/misc_helpers.h"

/* ---------- prototypes */

bool scenario_checkin(long scenario_index);
bool scenario_update_from_source_control(long scenario_index);

/* ---------- globals */

extern bool g_run_game_scripts;

static ACCEL g_accelerators[] =
{
	{ FALT | FVIRTKEY, 'G', ID_TOGGLE_GAME_SCRIPTS },
	{ FALT | FVIRTKEY, 'R', ID_RESET_MAP },
	{ FCONTROL | FSHIFT | FVIRTKEY, 'G', ID_GENERATE_PATHFINDING_DATA },
	{ FCONTROL | FVIRTKEY, 'U', ID_SCENARIO_CHECKIN },
	{ FCONTROL | FVIRTKEY, 'I', ID_SCENARIO_UPDATE },
	{ FALT | FVIRTKEY, VK_LEFT, ID_NAVIGATE_BACK },
	{ FALT | FVIRTKEY, VK_RIGHT, ID_NAVIGATE_FORWARD }
};

/* ---------- code */

c_manual_accelerator_handler::c_manual_accelerator_handler(HWND window) :
	m_window(window)
{
	m_accelerators = CreateAcceleratorTable(g_accelerators, NUMBEROF(g_accelerators));
	_Module.GetMessageLoop()->AddMessageFilter(this);
}

c_manual_accelerator_handler::~c_manual_accelerator_handler()
{
	DestroyAcceleratorTable(m_accelerators);
	m_accelerators = NULL;
}

BOOL c_manual_accelerator_handler::PreTranslateMessage(MSG *message)
{
	return TranslateAccelerator(m_window, m_accelerators, message) != 0;
}

BOOL c_manual_accelerator_handler::on_command(int id)
{
	BOOL handled = TRUE;

	switch (id)
	{
	case ID_SCENARIO_CHECKIN:
		scenario_checkin(global_scenario_index);
		break;
	case ID_SCENARIO_UPDATE:
		scenario_update_from_source_control(global_scenario_index);
		break;
	case ID_TOGGLE_GAME_SCRIPTS:
		g_run_game_scripts = !g_run_game_scripts;
		console_printf("game scripts %s", g_run_game_scripts ? "enabled" : "disabled");
		break;
	case ID_RESET_MAP:
		main_reset_map();
		console_printf("map_reset");
		break;
	case ID_GENERATE_PATHFINDING_DATA:
		if (global_structure_bsp_get())
		{
			void *current_ui_state;

			global_editor_facade->save_ui_state(&current_ui_state);
			global_editor_facade->dispose_from_old_map();
			if (pathfinding_data_generate(global_scenario_index, global_structure_bsp_index_get()))
			{
				console_printf("new pathfinding data generated for scenario");
				editor_set_modified(global_scenario_index, true);
			}
			global_editor_facade->initialize_for_new_map();
			global_editor_facade->restore_ui_state(&current_ui_state);
		}
		break;
	case ID_NAVIGATE_BACK:
		global_editor_facade->navigate_back();
		break;
	case ID_NAVIGATE_FORWARD:
		global_editor_facade->navigate_forward();
		break;
	case ID_XBOX_REBOOT:
		xbox_reboot_cold();
		break;
	case ID_XBOX_REBOOT_TO_GAME:
		xbox_reboot_to_tag_build();
		break;
	default:
		handled = FALSE;
		break;
	}

	return handled;
}
