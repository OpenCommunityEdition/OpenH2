/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/tag_import_interfaces.h"
#include "guerilla/tag_import_windows.h"

#include <vector>

/* ---------- types */

struct tag_import_command_globals_definition
{
	BOOL console_allocated;
};

/* ---------- globals */

tag_import_command_globals_definition tag_import_command_globals;

/* ---------- code */

void import_command_begin()
{
	tag_import_command_globals.console_allocated = AllocConsole();

	HWND console_window = GetConsoleWindow();

	if (console_window)
	{
		SetForegroundWindow(console_window);
	}
}

/* control C and the button of the console window stop only the tool */
static BOOL WINAPI import_command_console_handler(DWORD control_type)
{
	return control_type == CTRL_C_EVENT || control_type == CTRL_BREAK_EVENT || control_type == CTRL_CLOSE_EVENT;
}

void import_command_end()
{
	if (GetForegroundWindow() == GetConsoleWindow())
	{
		SetForegroundWindow(AfxGetMainWnd()->GetSafeHwnd());
	}
	if (tag_import_command_globals.console_allocated)
	{
		FreeConsole();
		tag_import_command_globals.console_allocated = FALSE;
	}
}

bool import_command_exec(CString command, bool use_release, import_output_generator* output_generator)
{
	PROCESS_INFORMATION pi;
	STARTUPINFOA si;
	HANDLE hOutputRead;
	HANDLE hOutputWrite;
	HANDLE hOutputReadTmp;
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };

	CreatePipe(&hOutputReadTmp, &hOutputWrite, &sa, 0);
	DuplicateHandle(GetCurrentProcess(), hOutputReadTmp, GetCurrentProcess(), &hOutputRead, 0, FALSE, DUPLICATE_SAME_ACCESS);
	CloseHandle(hOutputReadTmp);

	csmemset(&si, 0, sizeof(si));
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = hOutputWrite;
	si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
	si.hStdError = hOutputWrite;

	char buf[256];

	if (!use_release)
	{
		csstrnzcpy(buf, "tool ", sizeof(buf));
	}
	else
	{
		csstrnzcpy(buf, "bin\\toolrelease ", sizeof(buf));
	}

	CString root_directory;

	GetCurrentDirectory(MAX_PATH, root_directory.GetBuffer(MAX_PATH + 1));
	root_directory.ReleaseBuffer();

	csstrnzcat(buf, c_string_converter(command).get_utf8(), sizeof(buf));

	BOOL created = CreateProcessA(NULL, buf, NULL, NULL, TRUE, 0, NULL, c_string_converter(root_directory).get_utf8(), &si, &pi);

	CloseHandle(hOutputWrite);

	HANDLE process = pi.hProcess;

	if (created)
	{
		SetConsoleTitle(command);

		HANDLE console_output = GetStdHandle(STD_OUTPUT_HANDLE);
		std::vector<wchar_t> output;
		DWORD nBytesRead = 0;
		wchar_t lpBuffer[256];
		DWORD nCharsWritten;

		SetConsoleCtrlHandler(import_command_console_handler, TRUE);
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
			output.insert(output.end(), lpBuffer, lpBuffer + nBytesRead / sizeof(wchar_t));
			WriteConsole(console_output, lpBuffer, nBytesRead / sizeof(wchar_t), &nCharsWritten, NULL);
		}
		SetConsoleCtrlHandler(import_command_console_handler, FALSE);

		if (output_generator)
		{
			if (output.size())
			{
				output.push_back('\0');

				wchar_t const* line_separators = L"\r\n";
				wchar_t* line = &output[0];

				do
				{
					wchar_t* line_end = wcspbrk(line, line_separators);

					if (line_end)
					{
						while (*line_end == '\r')
						{
							*line_end = '\0';
							line_end++;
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
			else
			{
				output_generator->add_error_message(c_string_resource(528).c_str());
			}
		}

		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);
	}
	CloseHandle(hOutputRead);

	return true;
}
