#ifndef __ATL_STAND_IN_H__
#define __ATL_STAND_IN_H__
#pragma once

/*
Not a file of 2003, and not Microsoft's: our own replacement for the few things that wtl/atlmisc.h and the object file of
cseries/file_change_watch.cpp need from ATL 7.0 (atlbase.h), which is not open source and not part of this repository.

The original included ATL's own header: the strings of its parser for registry scripts ("ForceRemove", "NoRemove", "Val"...)
are in the executable. That header defines an object with a constructor and a destructor in every file that includes it, and
the linker drops it where nothing uses it. Of it only the numbers are left that it took from the initializers of
math/real_math.h: they start at _$E4 instead of _$E1. The name _AtlWinModule is an assumption, by the later ATL 7.1.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include <new>
#include <string.h>

/* ---------- macros */

#define ATLASSERT(expression) ((void)0)
#define ATLTRY(statement) try { statement; } catch (...) {}

/* ---------- types */

namespace ATL
{

class CAtlWinModule
{
public:
	CAtlWinModule()
	{
		InitializeCriticalSection(&m_critical_section);
	}

	~CAtlWinModule()
	{
		DeleteCriticalSection(&m_critical_section);
	}

private:
	CRITICAL_SECTION m_critical_section;
};

/* ---------- globals */

__declspec(selectany) CAtlWinModule _AtlWinModule;

}

#endif // __ATL_STAND_IN_H__
