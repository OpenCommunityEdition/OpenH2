/* ---------- headers */

#include "cseries/cseries.h"
#include "input/haloautotest.h"
#include "input/input.h"
#include "cseries/cseries_platform.h"

/* ---------- constants */

enum
{
	_hat_mode_write = 3,
	_hat_mode_read,
	_hat_mode_loop
};

/* ---------- globals */

static struct
{
	HANDLE file;
	unsigned long mode;
} HAT_globals;

/* ---------- public code */

void HATInit(void)
{
	HATReadMain();

	if (HAT_globals.mode == _hat_mode_write)
	{
		HAT_globals.file = CreateFileA(
			"d:\\state.data",
			GENERIC_WRITE,
			0,
			NULL,
			CREATE_ALWAYS,
			FILE_FLAG_SEQUENTIAL_SCAN,
			NULL);
	}
	else if (HAT_globals.mode == _hat_mode_read || HAT_globals.mode == _hat_mode_loop)
	{
		HAT_globals.file = CreateFileA(
			"d:\\state.data",
			GENERIC_READ,
			0,
			NULL,
			OPEN_EXISTING,
			FILE_FLAG_SEQUENTIAL_SCAN,
			NULL);
	}
}

void HATCleanup(void)
{
	if (HAT_globals.file)
	{
		CloseHandle(HAT_globals.file);
	}
}

void HATReadMain(void)
{
	if (GetFileAttributesA("d:\\write.xts") != -1)
	{
		HAT_globals.mode = _hat_mode_write;
	}
	else if (GetFileAttributesA("d:\\read.xts") != -1)
	{
		HAT_globals.mode = _hat_mode_read;
	}
	else if (GetFileAttributesA("d:\\loop.xts") != -1)
	{
		HAT_globals.mode = _hat_mode_loop;
	}
}

void HATRun(gamepad_state *gamepad)
{
	switch (HAT_globals.mode)
	{
	case _hat_mode_write:
		HATRawWrite(gamepad);
		break;
	case _hat_mode_read:
		HATRawRead(gamepad);
		break;
	case _hat_mode_loop:
		HATRawLoopRead(gamepad);
		break;
	}
}

void HATRawRead(gamepad_state *gamepad)
{
	DWORD number_of_bytes_read = 0;
	ReadFile(HAT_globals.file, gamepad, sizeof(*gamepad), &number_of_bytes_read, NULL);
}

void HATRawLoopRead(gamepad_state *gamepad)
{
	DWORD number_of_bytes_read = 0;
	ReadFile(HAT_globals.file, gamepad, sizeof(*gamepad), &number_of_bytes_read, NULL);

	if (number_of_bytes_read == 0)
	{
		SetFilePointer(HAT_globals.file, 0, NULL, FILE_BEGIN);
		ReadFile(HAT_globals.file, gamepad, sizeof(*gamepad), &number_of_bytes_read, NULL);
	}
}

void HATRawWrite(gamepad_state const *gamepad)
{
	DWORD number_of_bytes_written = 0;
	WriteFile(HAT_globals.file, gamepad, sizeof(*gamepad), &number_of_bytes_written, NULL);
}
