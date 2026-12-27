#ifndef __IDLE_HANDLER_H__
#define __IDLE_HANDLER_H__
#pragma once

/* ---------- types */

// objects that work in the application's idle time, until update_idle() returns false
class idle_handler
{
public:
	virtual bool update_idle() = 0;
};

#endif // __IDLE_HANDLER_H__
