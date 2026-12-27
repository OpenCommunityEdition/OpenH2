#include "mcc/vista.h"

/*
VIRTUAL_COUCH.CPP

The couch is the online session (an XSESSION) of the players of the squad, who stay together from game to game. Its host creates it and tells the others about it through the parameters of the squad session.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_guide.h"
#include "networking/couch/virtual_couch.h"
#include "networking/couch/xsession_manager.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"

#include <windows.h>

/* ---------- constants */

/* the names are ours */
enum e_virtual_couch_state
{
	_virtual_couch_state_none = 0,
	_virtual_couch_state_ending,
	_virtual_couch_state_host_creating,
	_virtual_couch_state_host_publishing,
	_virtual_couch_state_host_established,
	_virtual_couch_state_host_updating_xuids,
	_virtual_couch_state_member_creating,
	_virtual_couch_state_member_established,
	k_virtual_couch_state_count
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\couch\\virtual_couch.cpp"

/* ---------- globals */

static long g_virtual_couch_state = _virtual_couch_state_none;
static bool g_virtual_couch_xuids_valid = false;
static bool g_virtual_couch_end_requested = false;
static bool g_virtual_couch_created_by_host = false;
static c_xsession_manager g_xsession_manager;
static long g_virtual_couch_membership_update_number = NONE;

/* ---------- public code */

void virtual_couch_dispose(
	void)
{
	g_virtual_couch_end_requested = true;

	while (g_virtual_couch_state != _virtual_couch_state_none)
	{
		virtual_couch_update();
		if (g_virtual_couch_state != _virtual_couch_state_none)
		{
			Sleep(0);
		}
	}

	while (g_xsession_manager.busy())
	{
		g_xsession_manager.update();
		if (g_xsession_manager.busy())
		{
			Sleep(0);
		}
	}
}

void virtual_couch_update(
	void);
