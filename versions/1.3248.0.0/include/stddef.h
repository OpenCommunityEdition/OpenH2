#pragma once
typedef unsigned __int64 size_t;
typedef __int64 ptrdiff_t;
#define NULL 0
#define offsetof(t,m) ((size_t)&(((t*)0)->m))
#define _countof(a) (sizeof(a)/sizeof((a)[0]))
#define _TRUNCATE ((size_t)-1)
