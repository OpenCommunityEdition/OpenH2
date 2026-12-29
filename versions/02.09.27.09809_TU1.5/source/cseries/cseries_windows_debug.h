#ifndef __CSERIES_WINDOWS_DEBUG_H__
#define __CSERIES_WINDOWS_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#ifndef OPENH2_NATIVE
/* port: desktop callers do not use an Xbox exception context. */
#include <xtl.h>
#endif

/* ---------- constants */

/* Asserts and minidump_now raise this to get at the registers. It is not an error of the processor. */
#define STACK_DUMP_EXCEPTION_CODE 'stk'

enum
{
	k_exception_information_parameter_count = 2
};

/* ---------- types */

#ifdef OPENH2_NATIVE
/* port: keep the kernel record opaque outside the Xbox implementation. */
struct s_exception_information;
struct _EXCEPTION_POINTERS;
#else
struct s_exception_information
{
	bool ready;
	CONTEXT context;
	unsigned long ExceptionCode;
	unsigned long ExceptionFlags;
	void *ExceptionAddress;
	unsigned long NumberParameters;
	unsigned long ExceptionInformation[k_exception_information_parameter_count];
};
#endif

/* ---------- prototypes */

void build_exception_information(_EXCEPTION_POINTERS *source, s_exception_information *exception_information);
void cache_exception_information(_EXCEPTION_POINTERS *exception_information);
s_exception_information *get_cached_exception_information(void);
bool has_cached_exception(void);
int __stdcall generic_exception_filter(unsigned long not_used_exception_code, _EXCEPTION_POINTERS *input_exception_information);
long exceptions_update(void);

/* ---------- globals */

extern char const *k_screenshot_file;
extern unsigned long g_exception_time;
extern s_exception_information g_exception_information;

#endif // __CSERIES_WINDOWS_DEBUG_H__
