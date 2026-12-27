/*
WEB_EVENTS.CPP

What the two script functions that report a cheater to the web still do in the game for the PC: nothing. The name of the file is ours.
*/

/* ---------- headers */

#define STATIC_WCHAR_STRING_FROM_CHAR

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "text/unicode.h"

/* ---------- prototypes */

void test_web_event_local_cheater(void);
void test_web_event_remote_cheater(char const *gamertag);

/* ---------- code */

void test_web_event_local_cheater(void)
{
	wchar_t description[512] = { 0 };
}

void test_web_event_remote_cheater(char const *gamertag)
{
	c_static_wchar_string<512> name(gamertag);
}
