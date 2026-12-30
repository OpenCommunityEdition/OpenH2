#ifndef OPENH2_XBOX_SHELL_STORAGE_H
#define OPENH2_XBOX_SHELL_STORAGE_H
#pragma once

/* The mount owns the open files until the last worker has stopped. */
bool shell_platform_mount(void);
void shell_platform_unmount(void);

#endif
