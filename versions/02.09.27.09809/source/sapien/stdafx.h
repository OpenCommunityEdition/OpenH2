#ifndef __STDAFX_H__
#define __STDAFX_H__
#pragma once

/* ---------- headers */

#define WINVER 0x0500
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0500
#define _WIN32_IE 0x0400
#define _ATL_USE_DDX_FLOAT

/* CString is that of ATL */
#define _WTL_NO_CSTRING

#include <winsock2.h>
#include <atlbase.h>
#include <atlmem.h>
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
#include <atlmisc.h>
#include <atlcrack.h>
#include <atlddx.h>

#include <map>
#include <vector>

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"

#endif // __STDAFX_H__
