#pragma once
typedef char *va_list;
extern "C" void __va_start(va_list *, ...);
#define va_start(a, b) __va_start(&(a), b)
#define va_end(a) ((a) = 0)
