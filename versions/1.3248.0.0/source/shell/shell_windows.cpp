#include "shell/shell_pc.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell_windows.cpp"
#define _countof NUMBEROF
#define PIN(n, floor, ceiling) ((n) < (floor) ? (floor) : MIN(n, ceiling))
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))

typedef unsigned int UINT;
typedef unsigned long DWORD;
struct FILE;

extern "C"
{
	__declspec(dllimport) HWND__ *GetConsoleWindow(void);
	__declspec(dllimport) int MessageBoxA(HWND__ *, char const *, char const *, UINT);
	__declspec(dllimport) int GetUserNameA(char *, DWORD *);
	__declspec(dllimport) int GetComputerNameA(char *, DWORD *);
	__declspec(dllimport) int IsClipboardFormatAvailable(UINT);
	__declspec(dllimport) int OpenClipboard(HWND__ *);
	__declspec(dllimport) int EmptyClipboard(void);
	__declspec(dllimport) int CloseClipboard(void);
	__declspec(dllimport) void *GetClipboardData(UINT);
	__declspec(dllimport) void *SetClipboardData(UINT, void *);
	__declspec(dllimport) void *GlobalAlloc(UINT, size_t);
	__declspec(dllimport) void *GlobalLock(void *);
	__declspec(dllimport) int GlobalUnlock(void *);
	__declspec(dllimport) DWORD GetLastError(void);
	__declspec(dllimport) char *strncpy(char *, char const *, size_t);
	__declspec(dllimport) int tolower(int);
	__declspec(dllimport) char *fgets(char *, int, FILE *);
	__declspec(dllimport) FILE *__acrt_iob_func(unsigned int);
	int printf(char const *, ...);
}

#define stdin (__acrt_iob_func(0))

enum
{
	MB_OK = 0,
	MB_YESNOCANCEL = 3,
	MB_YESNO = 4,
	MB_TASKMODAL = 0x2000,
	IDOK = 1,
	IDCANCEL = 2,
	IDYES = 6,
	IDNO = 7,
	CF_TEXT = 1,
	GMEM_MOVEABLE = 2
};

enum e_shell_user_query
{
	_shell_query_yes_no = 0,
	_shell_query_yes_no_cancel,
	_shell_query_message,
	k_number_of_shell_user_queries
};

enum e_shell_user_choice
{
	_shell_user_cancel = 0,
	_shell_user_no,
	_shell_user_yes,
	_shell_user_ok,
	k_number_of_shell_user_choices
};

bool shell_has_console_window(void)
{
	return GetConsoleWindow() != NULL;
}

bool shell_check_version(void)
{
	bool valid = true;

	return valid;
}

e_shell_user_choice shell_ask_user(char const *message, char const *caption, e_shell_user_query query_type)
{
	e_shell_user_choice choice = _shell_user_cancel;

	match_assert(THIS_FILE, 1210, IN_RANGE(query_type, 0, k_number_of_shell_user_queries-1));

	if (!shell_has_console_window())
	{
		UINT const message_box_flags[k_number_of_shell_user_queries] = {MB_YESNO, MB_YESNOCANCEL, MB_OK};
		int result;

		match_assert(THIS_FILE, 1223, query_type>=0 && query_type < _countof(message_box_flags));
		result = MessageBoxA(NULL, message, caption, message_box_flags[query_type] | MB_TASKMODAL);

		switch (result)
		{
		case IDYES:
			choice = _shell_user_yes;
			break;
		case IDNO:
			choice = _shell_user_no;
			break;
		case IDCANCEL:
			choice = _shell_user_cancel;
			break;
		case IDOK:
			choice = _shell_user_ok;
			break;
		default:
			match_vwarn(THIS_FILE, 1246, false, NULL);
			break;
		}
	}
	else
	{
		char const *const query_strings[k_number_of_shell_user_queries] = {"(Y/N)", "(Y/N/C)", ""};

		if (FLAG(query_type) & (FLAG(_shell_query_yes_no) | FLAG(_shell_query_yes_no_cancel)))
		{
			bool done = false;

			while (!done)
			{
				char inputbuf[256];

				printf("%s %s: ", message, query_strings[query_type]);
				if (fgets(inputbuf, sizeof(inputbuf), stdin))
				{
					switch (tolower(inputbuf[0]))
					{
					case 'y':
						choice = _shell_user_yes;
						done = true;
						break;
					case 'n':
						choice = _shell_user_no;
						done = true;
						break;
					case 'c':
						if (query_type == _shell_query_yes_no_cancel)
						{
							choice = _shell_user_cancel;
							done = true;
						}
						break;
					default:
						done = false;
						break;
					}
				}
			}
		}
		else
		{
			printf("%s\n", message);
		}
	}

	return choice;
}

bool shell_get_system_identifier(char *string, long string_length)
{
	char user_name[16];
	char system_name[16];
	DWORD user_name_length = sizeof(user_name);
	DWORD system_name_length = sizeof(system_name);
	bool success = true;

	success = success && GetUserNameA(user_name, &user_name_length);
	success = success && GetComputerNameA(system_name, &system_name_length);

	if (success)
	{
		csnzprintf(string, string_length, string_length, "%s@%s", user_name, system_name);
	}

	return success;
}

bool shell_is_remote_session(void)
{
	return false;
}

bool shell_get_clipboard_text(char *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 1118, buffer);
	bool success;
	if (IsClipboardFormatAvailable(CF_TEXT))
	{
		OpenClipboard(window_globals.hWnd);
	}
	void *handle = GetClipboardData(CF_TEXT);
	if (handle)
	{
		char const *text = (char const *)GlobalLock(handle);
		if (text)
		{
			success = true;
			strncpy(buffer, text, buffer_size);
			GlobalUnlock(handle);
		}
		else
		{
			success = false;
		}
	}
	else
	{
		GetLastError();
		success = false;
	}
	CloseClipboard();
	return success;
}

bool shell_set_clipboard_text(char const *buffer, long buffer_size)
{
	bool success = true;
	if (!OpenClipboard(window_globals.hWnd))
	{
		success = false;
	}
	else if (!EmptyClipboard())
	{
		success = false;
	}

	void *handle = GlobalAlloc(GMEM_MOVEABLE, buffer_size);
	if (handle)
	{
		char *text = (char *)GlobalLock(handle);
		if (text)
		{
			csmemcpy(text, buffer, buffer_size);
			text[buffer_size - 1] = 0;
			GlobalUnlock(handle);
			SetClipboardData(CF_TEXT, handle);
		}
		else
		{
			success = false;
		}
	}
	else
	{
		GetLastError();
		success = false;
	}
	CloseClipboard();
	return success;
}
