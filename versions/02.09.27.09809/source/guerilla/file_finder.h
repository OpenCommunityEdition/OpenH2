#ifndef __FILE_FINDER_H__
#define __FILE_FINDER_H__
#pragma once

/* ---------- types */

class file_finder
{
public:
	file_finder(bool find_directory, CString root_directory, CString filter);
	file_finder(unsigned long const* group_tags, long group_tag_count);

	bool find();

	CString get_path() const;
	void set_relative_path(CString relative_path);
	void set_title(CString title);

private:
	static int CALLBACK SHBrowseThunk(HWND window, UINT message, LPARAM parameter, LPARAM data);
	int SHBrowseCallbackProc(HWND window, UINT message, LPARAM parameter);

	bool m_find_directory;
	bool m_initialized;
	CString m_title;
	CString m_root_directory;
	CString m_relative_path;
	CString m_filter;
	CString m_file_filter;
	CString m_path_filter;
	CString m_error_message;
};

#endif // __FILE_FINDER_H__
