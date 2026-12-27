#ifndef __SYSTEM_HEADERS_H__
#define __SYSTEM_HEADERS_H__
#pragma once

/* The system headers of the platform. The name of this file is inferred. */

/* ---------- headers */

#ifdef _XBOX
#include <xtl.h>
#else
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <mmsystem.h>
#include <d3d8.h>
#include <d3dx8.h>
#endif

#endif // __SYSTEM_HEADERS_H__
