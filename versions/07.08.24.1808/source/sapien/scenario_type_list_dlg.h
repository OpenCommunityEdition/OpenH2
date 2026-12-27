#ifndef __SCENARIO_TYPE_LIST_DLG_H__
#define __SCENARIO_TYPE_LIST_DLG_H__
#pragma once

/* ---------- headers */

#include "creatures/creature_definitions.h"
#include "decorators/decorators.h"
#include "effects/decal_definitions.h"
#include "devices/device_controls.h"
#include "devices/device_machines.h"
#include "items/equipment.h"
#include "objects/crate_definitions.h"
#include "objects/scenery_definitions.h"
#include "architect/h2alang/h2alang.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/type_list_dlg.h"
#include "sapien/type_list_interface.h"
#include "main/main_game.h"
#include "scenario/scenario.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define SCENARIO_TYPE_LIST_DLG_H "e:\\h2v\\main\\source\\h2sapien\\scenario_type_list_dlg.h"

/* The numbers of the resources. */
enum
{
	_scenario_type_list_dialog = 20005,

	_scenario_type_list_classes = 1017,
	_scenario_type_list_frame = 1018,
};

/* An old kind of tag that is only left in the palette of the scenario. */
#define DETAIL_OBJECT_COLLECTION_DEFINITION_TAG 'dobc'

enum
{
	k_scenario_type_list_count = 15,
};

/* ---------- types */

/* The dialog with all palettes of the scenario: a page for each, of which it shows the one chosen in the combo box. */
class CScenarioTypeListDlg : public CDialogImpl<CScenarioTypeListDlg>, public CMessageFilter, public type_list_interface
{
public:
	enum
	{
		IDD = _scenario_type_list_dialog
	};

	CScenarioTypeListDlg() :
		initialized(false),
		active_palette(NONE)
	{
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		return ::IsDialogMessage(m_hWnd, pMsg);
	}

	BEGIN_MSG_MAP(CScenarioTypeListDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
		COMMAND_HANDLER(_scenario_type_list_classes, CBN_SELCHANGE, OnTypeClassChanged)
		MESSAGE_HANDLER(WM_MOVING, OnMoving)
		MESSAGE_HANDLER(WM_MOVE, OnMove)
	match_end_msg_map(SCENARIO_TYPE_LIST_DLG_H, 68)

	/* Works out where the lists are on the screen, but does nothing with it. */
	LRESULT OnMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		if (initialized)
		{
			CRect client;

			GetWindowRect(&client);

			CRect marker;

			client.top += list_offset;
			GetClientRect(&marker);
			ClientToScreen(&marker);
			marker.top = client.top;
			client = marker;
		}

		return TRUE;
	}

	LRESULT OnMoving(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CRect rect;

		GetClientRect(&rect);
		rect.top += list_offset;

		return TRUE;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CRect rect;

		if (!editor_get_registry_data(L"type_list_rect", &rect))
		{
			CenterWindow(GetParent());
			GetWindowRect(&rect);
		}
		else
		{
			MoveWindow(&rect);
		}

		SetWindowText(c_string_resource(4699).c_str());

		/* The pages go between the frame and the button. */
		CRect marker;
		CStatic marker_ctrl(GetDlgItem(_scenario_type_list_frame));
		CButton button(GetDlgItem(IDOK));

		GetClientRect(&rect);
		marker_ctrl.GetWindowRect(&marker);
		ScreenToClient(&marker);
		list_offset = marker.top - rect.top;
		rect.top = marker.top;
		button.GetWindowRect(&marker);
		ScreenToClient(&marker);
		rect.bottom = marker.top;

		CMessageLoop *message_loop = _Module.GetMessageLoop();

		message_loop->AddMessageFilter(this);

		struct
		{
			tag_block *palette;
			unsigned long group_tag;

			/* the text in the combo box */
			long name;
		} init_list[k_scenario_type_list_count] =
		{
			{ &global_scenario_get()->scenery_palette, SCENERY_DEFINITION_TAG, 4683 },
			{ &global_scenario_get()->crate_palette, CRATE_DEFINITION_TAG, 4684 },
			{ &global_scenario_get()->creature_palette, CREATURE_DEFINITION_TAG, 4685 },
			{ &global_scenario_get()->vehicle_palette, VEHICLE_DEFINITION_TAG, 4686 },
			{ &global_scenario_get()->biped_palette, BIPED_DEFINITION_TAG, 4687 },
			{ &global_scenario_get()->equipment_palette, EQUIPMENT_DEFINITION_TAG, 4688 },
			{ &global_scenario_get()->weapon_palette, WEAPON_DEFINITION_TAG, 4689 },
			{ &global_scenario_get()->machine_palette, MACHINE_DEFINITION_TAG, 4690 },
			{ &global_scenario_get()->control_palette, CONTROL_DEFINITION_TAG, 4691 },
			{ &global_scenario_get()->sound_scenery_palette, SOUND_SCENERY_DEFINITION_TAG, 4692 },
			{ &global_scenario_get()->light_fixture_palette, LIGHT_FIXTURE_DEFINITION_TAG, 4693 },
			{ &global_scenario_get()->detail_object_collection_palette, DETAIL_OBJECT_COLLECTION_DEFINITION_TAG, 4694 },
			{ &global_scenario_get()->decal_palette, DECAL_DEFINITION_TAG, 4695 },
			{ &global_scenario_get()->lights_palette, LIGHT_DEFINITION_TAG, 4696 },
			{ &global_scenario_get()->decorator_palette, DECORATOR_SET_DEFINITION_TAG, 4697 },
		};

		CComboBox type_list(GetDlgItem(_scenario_type_list_classes));
		long i;
		long active_type = NONE;

		type_list.ResetContent();

		for (i = 0; i < NUMBEROF(init_list); i++)
		{
			type_list.AddString(c_string_resource(init_list[i].name).c_str());

			if (init_list[i].group_tag == active_palette)
			{
				match_warn("e:\\h2v\\main\\source\\h2sapien\\scenario_type_list_dlg.h", 183, active_type==NONE);
				type_list.SetCurSel(i);
				active_type = i;
			}

			type_lists[i].initialize(*init_list[i].palette, tag_group_get(init_list[i].group_tag)->name, init_list[i].group_tag, IDD_TYPE_LIST_EMBEDDED);
			type_lists[i].Create(*this, 0);
			type_lists[i].MoveWindow(&rect);
			type_lists[i].ShowWindow(i == active_type ? SW_SHOW : SW_HIDE);
		}

		if (active_type == NONE)
		{
			type_list.SetCurSel(0);
			type_lists[0].ShowWindow(SW_SHOW);
		}

		/* Room for the list that drops down. */
		int item_height = type_list.GetItemHeight(0);
		CRect local_rect;

		type_list.GetWindowRect(&local_rect);
		ScreenToClient(&local_rect);
		local_rect.bottom = local_rect.top + item_height * k_scenario_type_list_count * 2;
		type_list.MoveWindow(&local_rect);

		initialized = true;

		return TRUE;
	}

	LRESULT OnTypeClassChanged(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		CComboBox type_list(GetDlgItem(_scenario_type_list_classes));
		int selected_index = type_list.GetCurSel();

		for (int i = 0; i < NUMBEROF(type_lists); i++)
		{
			type_lists[i].ShowWindow(i == selected_index ? SW_SHOW : SW_HIDE);
		}

		return TRUE;
	}

	LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		CRect rect;

		GetWindowRect(&rect);
		editor_set_registry_data(L"type_list_rect", rect);

		for (int i = 0; i < NUMBEROF(type_lists); i++)
		{
			type_lists[i].OnCloseCmd(wNotifyCode, wID, hWndCtl, bHandled);
			type_lists[i].DestroyWindow();
		}

		_Module.GetMessageLoop()->RemoveMessageFilter(this);
		DestroyWindow();

		if (main_game_globals.game_loaded_status == _game_loaded_status_map_loaded)
		{
			global_editor_facade->reset_views(true);
		}

		return 0;
	}

	virtual void set_active_palette(unsigned long group_tag)
	{
		active_palette = group_tag;
	}

private:
	CTypeListDlg type_lists[k_scenario_type_list_count];
	long list_offset;
	unsigned long active_palette;
	bool initialized;
};

#endif // __SCENARIO_TYPE_LIST_DLG_H__
