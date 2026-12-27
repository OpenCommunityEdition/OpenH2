// sapien's project builds the files that it shares with guerilla with its own stdafx.h: WTL and the CString of ATL, no MFC
#ifdef SAPIEN_BUILD
#include "sapien/stdafx.h"
#endif

#ifndef __STDAFX_H__
#define __STDAFX_H__
#pragma once

/* ---------- constants */

#define VC_EXTRALEAN

// the iterators of the standard library check their ranges, but do not register with their containers
#define _HAS_ITERATOR_DEBUGGING 0

#define WINVER 0x0500
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#define _WIN32_WINDOWS 0x0410
#define _WIN32_IE 0x0500

// as in cseries.h, but MFC includes the standard library first: the checks of its containers end with an empty loop
#define __analysis_assume(expression) do { } while (0)

/* ---------- headers */

// new.h first: its placement new is not declared throw(), and that shows in the code of the containers
#include <new.h>
#include <new>
#include <iosfwd>
#include <afxwin.h>
#include <afxext.h>
#include <afxdisp.h>
#include <afxdtctl.h>
#include <afxcmn.h>
#include <afxtempl.h>
#include <atlbase.h>
#include <atlcom.h>
#include <xdebug>

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- macros */

// the Platform SDK of 2007 cuts off the bits above the part, ours does not
#undef HIWORD
#undef HIBYTE
#define HIWORD(value) ((WORD)((((DWORD_PTR)(value)) >> 16) & 0xffff))
#define HIBYTE(value) ((BYTE)((((DWORD_PTR)(value)) >> 8) & 0xff))

// MFC's ASSERT and DEBUG_NEW with the line of the original
#define match_afx_assert(file, line, expression) ((void)((expression) || !::AfxAssertFailedLine(file, line) || (AfxDebugBreak(), 0)))
#define match_debug_new(line) new(THIS_FILE, line)

#endif // __STDAFX_H__

#ifdef SAPIEN_BUILD
#define match_debug_new(line) new
#endif
