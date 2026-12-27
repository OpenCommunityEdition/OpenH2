#ifndef __REMOTE_COMMAND_H__
#define __REMOTE_COMMAND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;

/* ---------- prototypes */

void remote_flag_new(char const *name, char const *description, real_point3d const *position);
bool remote_sound_command(long sound_command, void *command_data, long command_length);
void remote_command_process(void);
void remote_command_initialize(void);
void remote_command_dispose(void);
void remote_camera_force_update(void);

#endif // __REMOTE_COMMAND_H__
