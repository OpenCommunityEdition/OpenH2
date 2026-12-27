/* the file and the names are those of September 2004; in the game for Windows the functions are empty */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/tools/remote_command.h"

/* ---------- code */

void remote_command_initialize(void)
{
}

void remote_command_dispose(void)
{
}

bool remote_command_connected(void)
{
	return false;
}

bool remote_command_send(long command_type, void const *command_structure, long payload_size, void const *payload)
{
	return false;
}

void remote_command_process(void)
{
}

void remote_flag_new(char const *name, char const *description, real_point3d const *position)
{
}

void remote_camera_force_update(void)
{
}
