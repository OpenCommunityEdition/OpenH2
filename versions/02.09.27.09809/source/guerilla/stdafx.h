#ifndef __STDAFX_H__
#define __STDAFX_H__
#pragma once

/* ---------- constants */

#define VC_EXTRALEAN

#define WINVER 0x0500
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0500
#define _WIN32_WINDOWS 0x0410
#define _WIN32_IE 0x0500

#define _ATL_CSTRING_EXPLICIT_CONSTRUCTORS

/* ---------- headers */

#include <afxwin.h>
#include <afxext.h>
#include <afxdisp.h>
#include <afxdtctl.h>
#include <afxcmn.h>
#include <afxtempl.h>
#include <atlbase.h>

#include "cseries/cseries.h"

#endif // __STDAFX_H__
