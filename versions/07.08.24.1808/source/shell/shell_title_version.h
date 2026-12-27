#ifndef __SHELL_TITLE_VERSION_H__
#define __SHELL_TITLE_VERSION_H__
#pragma once

/* ---------- code */

/* the parts of a title version */
static unsigned long shell_title_version_get_major(unsigned long version)
{
	return version >> 28;
}

static unsigned long shell_title_version_get_minor(unsigned long version)
{
	return (version >> 24) & 0xF;
}

static unsigned long shell_title_version_get_build(unsigned long version)
{
	return (version >> 8) & 0xFFFF;
}

inline unsigned long shell_title_version_get_qfe(unsigned long version)
{
	return version & 0xFF;
}

#endif // __SHELL_TITLE_VERSION_H__
