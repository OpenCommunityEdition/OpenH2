/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_process.h"

/* ---------- public code */

c_user_interface_process::c_user_interface_process(e_screen_id owner_screen_id, e_user_interface_process_id process_id) :
	m_owner_screen_id(owner_screen_id),
	m_process_id(process_id)
{
}

void c_user_interface_process::update()
{
}
