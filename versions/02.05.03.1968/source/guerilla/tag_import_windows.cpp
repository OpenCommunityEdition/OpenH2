/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_import_interfaces.h"
#include "guerilla/tag_import_windows.h"

#include <vector>

/* ---------- types */

struct tag_import_command_globals_definition
{
	HWND previous_window;
	BOOL console_allocated;
};

/* ---------- globals */

tag_import_command_globals_definition tag_import_command_globals;

/* ---------- code */

void import_command_begin()
{
	tag_import_command_globals.console_allocated = AllocConsole();
	tag_import_command_globals.previous_window = NULL;

	HWND console_window = GetConsoleWindow();

	if (console_window)
	{
		tag_import_command_globals.previous_window = GetForegroundWindow();
		SetForegroundWindow(console_window);
	}
}

void import_command_end()
{
	HWND console_window = GetConsoleWindow();

	if (GetForegroundWindow() == console_window)
	{
		SetForegroundWindow(tag_import_command_globals.previous_window);
	}
	if (tag_import_command_globals.console_allocated)
	{
		FreeConsole();
		tag_import_command_globals.console_allocated = FALSE;
	}
}

bool import_command_exec(CString command, import_output_generator* output_generator)
{
	HANDLE hOutputReadTmp;
	HANDLE hOutputWrite;
	HANDLE hOutputRead;
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };

	CreatePipe(&hOutputReadTmp, &hOutputWrite, &sa, 0);
	DuplicateHandle(GetCurrentProcess(), hOutputReadTmp, GetCurrentProcess(), &hOutputRead, 0, FALSE, DUPLICATE_SAME_ACCESS);
	CloseHandle(hOutputReadTmp);

	STARTUPINFO si;

	csmemset(&si, 0, sizeof(si));
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = hOutputWrite;
	si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
	si.hStdError = hOutputWrite;

	char buf[256] = "tool ";

	strcat(buf, command);

	PROCESS_INFORMATION pi;

	CreateProcess(NULL, buf, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
	CloseHandle(hOutputWrite);

	HANDLE process = pi.hProcess;

	if (process != INVALID_HANDLE_VALUE)
	{
		SetConsoleTitle(command);

		HANDLE console_output = GetStdHandle(STD_OUTPUT_HANDLE);
		std::vector<char> output;
		char lpBuffer[256];
		DWORD nBytesRead = 0;
		DWORD nCharsWritten;

		while (WaitForSingleObject(process, 0) == WAIT_TIMEOUT)
		{
			if (ReadFile(hOutputRead, lpBuffer, sizeof(lpBuffer), &nBytesRead, NULL) && nBytesRead)
			{
				output.insert(output.end(), lpBuffer, lpBuffer + nBytesRead);
				WriteConsole(console_output, lpBuffer, nBytesRead, &nCharsWritten, NULL);
			}
		}
		while (ReadFile(hOutputRead, lpBuffer, sizeof(lpBuffer), &nBytesRead, NULL) && nBytesRead > 0)
		{
			output.insert(output.end(), lpBuffer, lpBuffer + nBytesRead);
			WriteConsole(console_output, lpBuffer, nBytesRead, &nCharsWritten, NULL);
		}
		if (output_generator && output.size())
		{
			output.push_back('\0');

			char* line = &output[0];

			do
			{
				char* line_end = strpbrk(line, "\r\n");

				if (line_end)
				{
					while (*line_end == '\r')
					{
						*line_end++ = '\0';
					}
				}
				if (!line_end || *line_end == '\n')
				{
					output_generator->add_error_message(line);
					if (line_end)
					{
						line_end++;
					}
				}
				line = line_end;
			} while (line);
		}
	}
	CloseHandle(hOutputRead);

	return true;
}
