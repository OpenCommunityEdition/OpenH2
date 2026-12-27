#pragma once
#include <stddef.h>
typedef long LONG, HRESULT;
typedef unsigned long ULONG, DWORD, COLORREF;
typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int UINT;
typedef size_t DWORD_PTR, ULONG_PTR;
typedef ptrdiff_t LONG_PTR;
typedef void *HANDLE, *LPVOID;
typedef const void *LPCVOID;
typedef wchar_t WCHAR, *LPWSTR;
typedef const wchar_t *LPCWSTR;
typedef char CHAR, *LPSTR;
typedef const char *LPCSTR;
typedef struct HINSTANCE__ *HINSTANCE, *HMODULE;
typedef struct HWND__ *HWND;
typedef struct HDC__ *HDC;
typedef struct tagPOINT { LONG x, y; } POINT;
typedef struct tagRECT { LONG left, top, right, bottom; } RECT;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef union _LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; __int64 QuadPart; } LARGE_INTEGER;
#define MAX_PATH 260
#define TRUE 1
#define FALSE 0
#define CP_UTF8 65001
#define WINAPI __stdcall
#define CALLBACK __stdcall
#define INVALID_HANDLE_VALUE ((HANDLE)(ptrdiff_t)-1)
#define SUCCEEDED(result) ((HRESULT)(result) >= 0)
#define FAILED(result) ((HRESULT)(result) < 0)
extern "C" {
__declspec(dllimport) HMODULE WINAPI LoadLibraryW(LPCWSTR);
__declspec(dllimport) BOOL WINAPI FreeLibrary(HMODULE);
__declspec(dllimport) int WINAPI LoadStringW(HINSTANCE,UINT,LPWSTR,int);
__declspec(dllimport) int WINAPI MultiByteToWideChar(UINT,DWORD,LPCSTR,int,LPWSTR,int);
__declspec(dllimport) int WINAPI WideCharToMultiByte(UINT,DWORD,LPCWSTR,int,LPSTR,int,LPCSTR,BOOL *);
__declspec(dllimport) void WINAPI Sleep(DWORD);
__declspec(dllimport) DWORD WINAPI GetTickCount();
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *);
__declspec(dllimport) BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *);
__declspec(dllimport) int WINAPI MessageBoxW(HWND,LPCWSTR,LPCWSTR,UINT);
__declspec(dllimport) void WINAPI OutputDebugStringA(LPCSTR);
}

typedef int INT;
typedef unsigned int UINT32;
typedef long LONG32;
typedef float FLOAT;
typedef struct HMONITOR__ *HMONITOR;
typedef struct _GUID { DWORD Data1; WORD Data2, Data3; BYTE Data4[8]; } GUID, *LPGUID;
typedef const GUID &REFGUID, &REFIID;
typedef struct _LUID { DWORD LowPart; LONG HighPart; } LUID;
struct PALETTEENTRY;
struct RGNDATA;
#define STDMETHOD(name) virtual HRESULT __stdcall name
#define STDMETHOD_(type,name) virtual type __stdcall name
struct IUnknown
{
    STDMETHOD(QueryInterface)(REFIID, void **) = 0;
    STDMETHOD_(ULONG, AddRef)() = 0;
    STDMETHOD_(ULONG, Release)() = 0;
};
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define PAGE_READWRITE 4
#define VK_TAB 9
#define VK_RETURN 13
#define VK_SHIFT 16
#define VK_CONTROL 17
#define VK_ESCAPE 27
#define VK_SPACE 32
#define FILE_SHARE_READ 1
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 0x80
struct _OVERLAPPED;
struct _SECURITY_ATTRIBUTES;
extern "C" {
__declspec(dllimport) BOOL WINAPI SwitchToThread();
__declspec(dllimport) BOOL WINAPI IsIconic(HWND);
__declspec(dllimport) LPVOID WINAPI VirtualAlloc(LPVOID, size_t, DWORD, DWORD);
__declspec(dllimport) BOOL WINAPI VirtualFree(LPVOID, size_t, DWORD);
__declspec(dllimport) HANDLE WINAPI CreateFileA(LPCSTR, DWORD, DWORD, _SECURITY_ATTRIBUTES *, DWORD, DWORD, HANDLE);
__declspec(dllimport) BOOL WINAPI ReadFile(HANDLE, LPVOID, DWORD, DWORD *, _OVERLAPPED *);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
}
#define CP_ACP 0
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define ERROR_FILE_NOT_FOUND 2
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define INFINITE 0xffffffffUL
typedef unsigned __int64 ULONGLONG;
typedef struct HICON__ *HICON, *HCURSOR;
extern "C" {
__declspec(dllimport) DWORD WINAPI GetFileAttributesW(LPCWSTR);
__declspec(dllimport) DWORD WINAPI GetLastError();
__declspec(dllimport) DWORD WINAPI WaitForSingleObject(HANDLE, DWORD);
__declspec(dllimport) HCURSOR WINAPI SetCursor(HCURSOR);
}
struct SYSTEMTIME
{
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
};
extern "C" __declspec(dllimport) void WINAPI GetLocalTime(SYSTEMTIME *);
#define ERROR_SUCCESS 0L
#define ERROR_NO_MORE_FILES 18L
#define ERROR_INSUFFICIENT_BUFFER 122L
#define ERROR_IO_INCOMPLETE 996L
#define ERROR_IO_PENDING 997L
#define HRESULT_FROM_WIN32(x) ((HRESULT)(x) <= 0 ? (HRESULT)(x) : (HRESULT)(((x) & 0xffff) | 0x80070000))
#define E_PENDING ((HRESULT)0x8000000AL)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define MAKELONG(low, high) ((LONG)((WORD)(low) | ((DWORD)(WORD)(high) << 16)))
