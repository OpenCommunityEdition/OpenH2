#ifndef __HALOAUTOTEST_H__
#define __HALOAUTOTEST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct gamepad_state;

/* ---------- prototypes */

void HATInit(void);
void HATCleanup(void);
void HATReadMain(void);
void HATRun(gamepad_state *gamepad);
void HATRawRead(gamepad_state *gamepad);
void HATRawLoopRead(gamepad_state *gamepad);
void HATRawWrite(gamepad_state const *gamepad);

#endif // __HALOAUTOTEST_H__
