/* ---------- headers */

#include "stdafx.h"
#include <new>
#include "sapien/create_tool_handler.h"
#include "sapien/editor.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "shell/shell_xbox.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\create_tool_handler.cpp"

#define IDD_CREATE_TOOL_OPTIONS 228

#define IDC_TRANSLATE_NUDGE 1030
#define IDC_ANGULAR_NUDGE 1031
#define IDC_MAXIMUM_NUDGE_SLOPE_ANGLE 1032
#define IDC_CENTER_POSITION 1033
#define IDC_TRANSLATION 1034
#define IDC_ROTATION 1035
#define IDC_DRAW_TRANSPARENT_GEOMETRY 1036
#define IDC_SNAP_TO_NORMAL 1037
#define IDC_GRAVITY 1038
#define IDC_CUSTOM 1039
#define IDC_RANDOM_YAW 1040
#define IDC_RANDOM_PITCH 1041
#define IDC_RANDOM_ROLL 1042
#define IDC_ONLY_DRAW_SELECTED_OBJECTS 1044
#define IDC_LOCK_SELECTION 1047
#define IDC_LOCAL_AXES 1048
#define IDC_DONT_DRAW_OBJECTS 1049
#define IDC_DRAW_OBJECTS_NOT_CREATED_AUTOMATICALLY 1050
#define IDC_SNAP_TO_MARKERS 1085

/* DDX_CHECK for a bool instead of an int */
#define DDX_CHECK_BOOL(nID, var) \
	if (nCtlID == (UINT)-1 || nCtlID == nID) \
	{ \
		int blah = var; \
		DDX_Check(nID, blah, bSaveAndValidate); \
		if (bSaveAndValidate) \
		{ \
			var = blah != 0; \
		} \
	}

/* ---------- globals */

extern DWORD main_thread_id;

/* ---------- types */

class COptionsDlg :
	public CDialogImpl<COptionsDlg>,
	public CUpdateUI<COptionsDlg>,
	public CMessageFilter,
	public CIdleHandler,
	public CWinDataExchange<COptionsDlg>
{
public:
	enum
	{
		IDD = IDD_CREATE_TOOL_OPTIONS
	};

	virtual BOOL PreTranslateMessage(MSG *pMsg);
	virtual BOOL OnIdle();

	~COptionsDlg()
	{
		Detach();
	}

	BEGIN_UPDATE_UI_MAP(COptionsDlg)
	END_UPDATE_UI_MAP()

	BOOL DoDataExchange(BOOL bSaveAndValidate = FALSE, UINT nCtlID = (UINT)-1);

	void OnDataExchangeError(UINT nCtrlID, BOOL bSave)
	{
	}

	void OnDataValidateError(UINT nCtrlID, BOOL bSave, _XData &data)
	{
	}

	BEGIN_MSG_MAP(COptionsDlg)
		m_hWnd = hWnd;
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		COMMAND_CODE_HANDLER(EN_CHANGE, OnCommand)
		COMMAND_CODE_HANDLER(BN_CLICKED, OnCommand)
	match_end_msg_map(THIS_FILE, 64)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CMessageLoop *message_loop = _Module.GetMessageLoop(main_thread_id);

		message_loop->AddMessageFilter(this);
		message_loop->AddIdleHandler(this);
		UIAddChildWindowContainer(m_hWnd);
		DoDataExchange(FALSE);

		return TRUE;
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CMessageLoop *message_loop = _Module.GetMessageLoop();

		message_loop->RemoveMessageFilter(this);
		message_loop->RemoveIdleHandler(this);

		return 0;
	}

	LRESULT OnCommand(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (wID == IDC_SNAP_TO_NORMAL)
		{
			::SendMessage(window_globals.hWndPresentTarget, WM_COMMAND, MAKEWPARAM(wID, wNotifyCode), (LPARAM)hWndCtl);
		}

		DoDataExchange(TRUE, wID);

		return 0;
	}

private:
	/* nothing uses these two; their names, and the type of the first, are guesses */
	long m_unknown_44;
	CPoint m_point;
};

/* ---------- prototypes */

void editor_set_option_dialog(int dialog_id, CMessageMap *message_map);

/* ---------- globals */

marker_config_definition marker_config =
{
	10.0f,
	64.0f,
	10.0f,
	0.3f,
	15.0f,
	1.5f,
	0.005f,
	1.5f,
	0.4f,
	15.0f,
	true,
	true,
	true,
	false,
	false,
	false,
	true,
	70.0f,
	false,
	0.05f,
	false,
	false,
	false,
	true,
	false,
	0.2f,
	0.02f,
	10.0f,
};


COptionsDlg dlgMain;

/* ---------- code */

void create_tool_initialize(void)
{
	editor_get_registry_data(L"create_tool_config", &marker_config);
	marker_config.marker_snap_distance = 0.8f;
	marker_config.center_handle_size = 10.0f;
	marker_config.axis_length = 64.0f;
	marker_config.axis_handle_size = 10.0f;
	marker_config.unknown_C = 0.3f;
	marker_config.unknown_10 = 15.0f;
	marker_config.plane_hit_test_size = 15.0f;

	if (marker_config.surface_offset > 0.001f)
	{
		marker_config.surface_offset = 0.001f;
	}

	editor_set_option_dialog(COptionsDlg::IDD, &dlgMain);
}

void create_tool_dispose(void)
{
	editor_set_option_dialog(NONE, NULL);
	editor_set_registry_data(L"create_tool_config", marker_config);
}

/* Nothing calls this function, and nothing shows what it was for: its name and its types are guesses. */
long __stdcall create_tool_unused_procedure(long argument0, long argument1, long argument2, long argument3, long argument4)
{
	return 0;
}

BOOL COptionsDlg::PreTranslateMessage(MSG *pMsg)
{
	return IsDialogMessage(pMsg);
}

BOOL COptionsDlg::OnIdle()
{
	return FALSE;
}

inline BOOL COptionsDlg::DoDataExchange(BOOL bSaveAndValidate, UINT nCtlID)
{
	DDX_FLOAT(IDC_TRANSLATE_NUDGE, marker_config.translate_nudge)
	DDX_FLOAT(IDC_ANGULAR_NUDGE, marker_config.angular_nudge)
	DDX_CHECK_BOOL(IDC_CENTER_POSITION, marker_config.center_position)
	DDX_CHECK_BOOL(IDC_TRANSLATION, marker_config.translation)
	DDX_CHECK_BOOL(IDC_ROTATION, marker_config.rotation)
	DDX_CHECK_BOOL(IDC_CUSTOM, marker_config.custom)
	DDX_CHECK_BOOL(IDC_RANDOM_YAW, marker_config.random_yaw)
	DDX_CHECK_BOOL(IDC_RANDOM_PITCH, marker_config.random_pitch)
	DDX_CHECK_BOOL(IDC_RANDOM_ROLL, marker_config.random_roll)
	DDX_CHECK_BOOL(IDC_GRAVITY, marker_config.gravity)
	DDX_FLOAT_RANGE(IDC_MAXIMUM_NUDGE_SLOPE_ANGLE, marker_config.maximum_nudge_slope_angle, 0.0f, 90.0f)
	DDX_CHECK_BOOL(IDC_DRAW_TRANSPARENT_GEOMETRY, rasterizer_debug_options.model_transparents)
	DDX_CHECK_BOOL(IDC_LOCK_SELECTION, marker_config.lock_selection)
	DDX_CHECK_BOOL(IDC_LOCAL_AXES, marker_config.local_axes)
	DDX_CHECK_BOOL(IDC_DONT_DRAW_OBJECTS, marker_config.dont_draw_objects)
	DDX_CHECK_BOOL(IDC_ONLY_DRAW_SELECTED_OBJECTS, marker_config.only_draw_selected_objects)
	DDX_CHECK_BOOL(IDC_SNAP_TO_MARKERS, marker_config.snap_to_markers)
	DDX_CHECK_BOOL(IDC_DRAW_OBJECTS_NOT_CREATED_AUTOMATICALLY, marker_config.draw_objects_not_created_automatically)

	::EnableWindow(GetDlgItem(IDC_TRANSLATION), !marker_config.gravity);

	return TRUE;
}
