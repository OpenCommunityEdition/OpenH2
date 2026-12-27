/*
ERROR_DIALOG_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/error_dialog_channel.h"
#include "math/real_math.h"

/* ---------- public code */

c_error_dialog_channel::c_error_dialog_channel()
{
	csmemset(m_errors, 0, sizeof(m_errors));
}

void c_error_dialog_channel::initialize()
{
	csmemset(m_errors, 0, sizeof(m_errors));
	c_user_interface_channel::initialize();
}

void c_error_dialog_channel::initialize_for_new_map()
{
	c_user_interface_channel::initialize_for_new_map();
}

void c_error_dialog_channel::dispose_from_old_map()
{
	c_user_interface_channel::dispose_from_old_map();
}
