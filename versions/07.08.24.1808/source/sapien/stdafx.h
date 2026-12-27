#ifndef __STDAFX_H__
#define __STDAFX_H__
#pragma once

/* as in cseries.h, before the first system header */
#define __analysis_assume(expression) do { } while (0)

/* ---------- headers */

#define WINVER 0x0501
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#define _WIN32_IE 0x0501
#define _ATL_USE_DDX_FLOAT

/* CString is that of ATL, and so are CPoint, CSize and CRect */
#define _WTL_NO_CSTRING
#define _WTL_NO_WTYPES

#include <winsock2.h>
#include <ws2tcpip.h>

/* as in the Windows SDK of 2007: TVITEMEX has three more members */
#define iIntegral iIntegral; UINT uStateEx; HWND hwnd; int iExpandedImage
#include <commctrl.h>
#undef iIntegral

/* as in the Windows SDK of 2007 */
#undef HIWORD
#undef HIBYTE
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define HIBYTE(w) ((BYTE)((((DWORD_PTR)(w)) >> 8) & 0xff))
#undef HRESULT_FROM_WIN32
__inline HRESULT HRESULT_FROM_WIN32(long x)
{
	return x <= 0 ? (HRESULT)x : (HRESULT)((x & 0x0000FFFF) | (FACILITY_WIN32 << 16) | 0x80000000);
}

#include <atlbase.h>
#include <atlmem.h>
#include <atltypes.h>
#include <atlapp.h>

extern CAppModule _Module;

#include <atlstr.h>
#include <atlwin.h>
#include <atlframe.h>
#include <atlctrls.h>
#include <atlctrlw.h>
#include <atldlgs.h>
#include <atlsplit.h>
#include <atlscrl.h>
#include <atlcrack.h>
#include <atlsecurity.h>
#include <uxtheme.h>

/* The original's atlddx.h has one line more than that of WTL 7.0, and swprintf_s, in DDX_Float */
#pragma push_macro("ATLASSERT")
#pragma push_macro("ATLTRACE2")
#pragma push_macro("_stprintf")
#undef ATLASSERT
#undef ATLTRACE2
#undef _stprintf
#define match_wtl_assert(line, expression) \
	(void)((!!(expression)) || (1 != _CrtDbgReportW(_CRT_ASSERT, _CRT_WIDE(__FILE__), line, NULL, _CRT_WIDE(#expression))) || (_CrtDbgBreak(), 0))
#define ATLDDX_LINE (__LINE__ + (__LINE__ > 413))
#define ATLASSERT(expression) match_wtl_assert(ATLDDX_LINE, expression)
#define ATLTRACE2 ATL::CTraceFileAndLineInfo(__FILE__, ATLDDX_LINE)
#define _stprintf(buffer, format, precision, value) swprintf_s(buffer, sizeof(buffer) / sizeof(TCHAR), format, precision, value)
#include <atlddx.h>
#undef ATLASSERT
#undef ATLTRACE2
#undef ATLDDX_LINE
#undef _stprintf
#pragma pop_macro("ATLASSERT")
#pragma pop_macro("ATLTRACE2")
#pragma pop_macro("_stprintf")

/* <xdebug>, but no container: <stdexcept> is not in the precompiled header of the original.
What stood in the original's stdafx.h is known only in part. The order of the inline functions in the objects shows <time.h>, boost/shared_ptr.hpp and math/real_math.h,
and that <atlmisc.h> is missing. <ws2tcpip.h>, <atlsecurity.h>, <uxtheme.h>, <assert.h> and sapien/utility_wrappers.h are not proved: they were chosen because their
number of declarations fits. With Edit and Continue the places of the temporaries depend on that number, modulo 1024, so every declaration added here moves them. */
#include <assert.h>
#include <time.h>
#include <xdebug>

#include "boost/shared_ptr.hpp"

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "math/real_math.h"
#include "sapien/utility_wrappers.h"

/* ---------- macros */

/* The original file and line are spelled out, as in match_assert: ATLASSERT and END_MSG_MAP take __FILE__ and __LINE__. */
#define match_atlassert(file, line, expression) \
	(void)((!!(expression)) || (1 != _CrtDbgReportW(_CRT_ASSERT, _CRT_WIDE(file), line, NULL, _CRT_WIDE(#expression))) || (_CrtDbgBreak(), 0))

#define match_end_msg_map(file, line) \
			break; \
		default: \
			ATL::CTraceFileAndLineInfo(file, line)(ATL::atlTraceWindowing, 0, _T("Invalid message map ID (%i)\n"), dwMsgMapID); \
			match_atlassert(file, line, FALSE); \
			break; \
		} \
		return FALSE; \
	}

/* The files of guerilla that sapien shares: no MFC, so no DEBUG_NEW. */
#define match_debug_new(line) new

#endif // __STDAFX_H__
