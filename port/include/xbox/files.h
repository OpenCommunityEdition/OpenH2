#ifndef __XBOX_FILES_H__
#define __XBOX_FILES_H__
#pragma once

/* The general file API only writes to mounted utility files. */
namespace xbox
{
	typedef void *HANDLE;
	typedef int BOOL;

	inline HANDLE const INVALID_HANDLE_VALUE = (HANDLE)-1;

	enum : unsigned long
	{
		GENERIC_READ = 0x80000000,
		GENERIC_WRITE = 0x40000000,
		FILE_SHARE_READ = 1,
		CREATE_NEW = 1,
		CREATE_ALWAYS = 2,
		OPEN_EXISTING = 3,
		OPEN_ALWAYS = 4,
		TRUNCATE_EXISTING = 5,
		FILE_ATTRIBUTE_NORMAL = 0x80,
		FILE_ATTRIBUTE_TEMPORARY = 0x100,
		FILE_FLAG_DELETE_ON_CLOSE = 0x04000000,
		FILE_FLAG_SEQUENTIAL_SCAN = 0x08000000,
		FILE_FLAG_RANDOM_ACCESS = 0x10000000,
		FILE_FLAG_NO_BUFFERING = 0x20000000,
		FILE_BEGIN = 0,
		FILE_CURRENT = 1,
		FILE_END = 2,
		INVALID_SET_FILE_POINTER = 0xFFFFFFFF,
		INVALID_FILE_SIZE = 0xFFFFFFFF,
		ERROR_SUCCESS = 0,
		ERROR_FILE_NOT_FOUND = 2,
		ERROR_PATH_NOT_FOUND = 3,
		ERROR_ACCESS_DENIED = 5,
		ERROR_INVALID_HANDLE = 6,
		ERROR_NOT_ENOUGH_MEMORY = 8,
		ERROR_INVALID_DRIVE = 15,
		ERROR_WRITE_FAULT = 29,
		ERROR_READ_FAULT = 30,
		ERROR_SHARING_VIOLATION = 32,
		ERROR_HANDLE_EOF = 38,
		ERROR_INVALID_PARAMETER = 87,
		ERROR_INVALID_NAME = 123,
		ERROR_NEGATIVE_SEEK = 131
	};

	unsigned long GetLastError(void);
	void SetLastError(unsigned long error);
	HANDLE CreateFileA(char const *path, unsigned long access, unsigned long share_mode, void *security,
		unsigned long disposition, unsigned long flags, HANDLE template_file);
	inline auto const CreateFile = CreateFileA;
	BOOL CreateDirectoryA(char const *path, void *security);
	BOOL DeleteFileA(char const *path);
	/* TU checks for campaign data alongside the selected profile. */
	unsigned long GetFileAttributes(char const *path);
	BOOL SetEndOfFile(HANDLE handle);
	BOOL WriteFile(HANDLE handle, void const *buffer, unsigned long count, unsigned long *bytes_written, void *overlapped);
	BOOL FlushFileBuffers(HANDLE handle);
	BOOL CloseHandle(HANDLE handle);
	BOOL close_auxilary_write(HANDLE handle, bool commit);
	unsigned long GetFileSize(HANDLE handle, unsigned long *high);
	unsigned long SetFilePointer(HANDLE handle, long distance, long *high, unsigned long method);
	BOOL ReadFile(HANDLE handle, void *buffer, unsigned long count, unsigned long *bytes_read, void *overlapped);
	void close_dvd_files(void);
}

#endif
