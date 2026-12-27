/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "main/console.h"
#include "memory/array.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "source_control/source_control.h"
#include "tag_files/files.h"

#include <windows.h>
#include <atlbase.h>
#include <atlcom.h>
#include <atlstr.h>
#include <process.h>
#include <shlwapi.h>

#include "source_control/sdapi.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "\\halo2\\source\\source_control\\source_control_source_depot.cpp"

enum
{
	k_disconnect_delay_milliseconds = 1000
};

static char const *k_sdv_filename = "bin\\sdv.com";
static char const *k_sdapi_filename = "bin\\sdapi.dll";

static GUID const k_sdapi_class_id = {0x27a2571d, 0xdda1, 0x4f58, {0xb9, 0x60, 0xde, 0x10, 0x23, 0x34, 0x4c, 0x1c}};

/* ---------- prototypes */

/* cseries_windows.cpp */
void *get_library_procedure(char const *library_name, char const *procedure_name);

static void CALLBACK source_depot_timer_proc(HWND window, UINT message, UINT_PTR idEvent, DWORD time);
static void source_depot_file_from_vars(ISDVars *vars, s_source_control_file *file);
static void source_depot_path_from_vars(ISDVars *vars, s_source_control_path *path);

/* ---------- globals */

static long g_source_depot_lock_count = 0;
static UINT_PTR g_last_timer_id = 0;
static bool g_source_depot_offline = false;
static bool g_source_depot_silent = false;
static CComQIPtr<ISDClientApi> g_sdapi;
static CAtlString g_source_depot_error;

/* ---------- classes */

/* what a command writes and asks */
class c_source_depot_user :
	public ISDClientUser,
	public ISDInputUser,
	public ISDActionUser,
	public CComObjectRootEx<CComMultiThreadModel>
{
public:
	BEGIN_COM_MAP(c_source_depot_user)
		COM_INTERFACE_ENTRY(ISDClientUser)
		COM_INTERFACE_ENTRY(ISDInputUser)
		COM_INTERFACE_ENTRY(ISDActionUser)
	END_COM_MAP()

	STDMETHOD(OutputText)(char const *text, int length)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(OutputBinary)(unsigned char const *data, int size)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(OutputInfo)(int indent, char const *text)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(OutputWarning)(int indent, char const *text, BOOL empty)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(OutputError)(char const *text)
	{
		g_source_depot_error += text;

		return S_OK;
	}

	STDMETHOD(OutputStat)(ISDVars *vars)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(Finished)(void)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(InputData)(VARIANT *input)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(Prompt)(char const *text, VARIANT *response, BOOL password)
	{
		return E_FAIL;
	}

	STDMETHOD(PromptYesNo)(char const *text)
	{
		return shell_ask_user(text, "Source Depot", _shell_query_yes_no) == _shell_user_yes ? S_OK : S_FALSE;
	}

	STDMETHOD(ErrorPause)(char const *text)
	{
		shell_ask_user(text, "Source Depot", _shell_query_message);

		return S_OK;
	}

	STDMETHOD(Diff)(char const *program, char const *left_path, char const *right_path, DWORD flags, char const *paginator, char const *text)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(EditForm)(char const *program, char const *path)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(EditFile)(char const *program, char const *path, char const *text)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(Merge)(char const *program, char const *base_path, char const *left_path, char const *right_path, char const *result_path, char const *text)
	{
		return E_NOTIMPL;
	}
};

/* "dirs": the directories of a directory */
class c_source_depot_directories_user : public c_source_depot_user
{
public:
	c_source_depot_directories_user() :
		m_directories(NULL)
	{
	}

	void set_directories(array_template<s_source_control_path> *directories)
	{
		m_directories = directories;
	}

	STDMETHOD(OutputStat)(ISDVars *vars)
	{
		if (m_directories)
		{
			long index = m_directories->new_element_index();

			source_depot_path_from_vars(vars, m_directories->get_element(index));
		}

		return S_OK;
	}

	array_template<s_source_control_path> *m_directories;
};

/* "fstat": the files of a directory */
class c_source_depot_files_user : public c_source_depot_user
{
public:
	c_source_depot_files_user() :
		m_files(NULL)
	{
	}

	void set_files(array_template<s_source_control_file> *files)
	{
		m_files = files;
	}

	STDMETHOD(OutputStat)(ISDVars *vars)
	{
		if (m_files)
		{
			long index = m_files->new_element_index();

			if (index != NONE)
			{
				source_depot_file_from_vars(vars, m_files->get_element(index));
			}
		}

		return S_OK;
	}

	array_template<s_source_control_file> *m_files;
};

/* "fstat": one file */
class c_source_depot_file_user : public c_source_depot_user
{
public:
	c_source_depot_file_user() :
		m_file(NULL)
	{
	}

	void set_file(s_source_control_file *file)
	{
		m_file = file;
	}

	STDMETHOD(OutputStat)(ISDVars *vars)
	{
		if (m_file)
		{
			source_depot_file_from_vars(vars, m_file);
		}

		return S_OK;
	}

	s_source_control_file *m_file;
};

/* "print": the contents of a file */
class c_source_depot_print_user : public c_source_depot_user
{
public:
	void set_output(array_template<byte> *output)
	{
		m_output = output;
	}

	STDMETHOD(OutputBinary)(unsigned char const *data, int size)
	{
		match_assert(THIS_FILE, 350, m_output);

		m_output->append(data, size);

		return S_OK;
	}

	array_template<byte> *m_output;
};

/* "submit -i": gets the description of a change */
class c_source_depot_submit_user : public c_source_depot_user
{
public:
	void set_changelist_text(CAtlString changelist_text)
	{
		m_changelist_text = changelist_text;
	}

	STDMETHOD(InputData)(VARIANT *input)
	{
		VariantChangeType(input, input, 0, VT_BSTR);
		input->bstrVal = m_changelist_text.AllocSysString();

		return S_OK;
	}

	CAtlString m_changelist_text;
};

/* connects with the depot as long as it lives; the connection is closed a little later */
class c_source_depot_lock
{
public:
	c_source_depot_lock();
	~c_source_depot_lock();

private:
	bool m_locked;
};

/* ---------- code */

void source_control_set_silent(bool silent)
{
	g_source_depot_silent = silent;
}

bool source_control_silent(void)
{
	return g_source_depot_silent;
}

static void CALLBACK source_depot_timer_proc(HWND window, UINT message, UINT_PTR idEvent, DWORD time)
{
	match_warn(THIS_FILE, 198, idEvent==g_last_timer_id);
	match_assert(THIS_FILE, 199, g_sdapi);
	match_assert(THIS_FILE, 200, g_source_depot_lock_count>0);

	if (--g_source_depot_lock_count == 0)
	{
		g_sdapi->Final();
	}

	KillTimer(NULL, g_last_timer_id);
	g_last_timer_id = 0;
}

c_source_depot_lock::c_source_depot_lock() :
	m_locked(false)
{
	if (g_sdapi)
	{
		match_assert(THIS_FILE, 218, g_source_depot_lock_count>=0);

		if (g_source_depot_lock_count == 0 && source_control_logged_on())
		{
			CComObjectStackEx<c_source_depot_user> user;
			HRESULT result = g_sdapi->Init(&user);

			g_source_depot_error.Empty();

			if (SUCCEEDED(result))
			{
				m_locked = true;
				g_source_depot_offline = false;
				++g_source_depot_lock_count;
			}
			else
			{
				char const *text = NULL;

				g_sdapi->GetErrorString(&text);

				if (text)
				{
					g_source_depot_error += text;
					g_source_depot_offline = true;
				}
			}
		}
		else
		{
			m_locked = true;
			++g_source_depot_lock_count;
		}
	}
}

c_source_depot_lock::~c_source_depot_lock()
{
	if (m_locked)
	{
		++g_source_depot_lock_count;

		if (g_last_timer_id)
		{
			BOOL killed_timer = KillTimer(NULL, g_last_timer_id);

			match_warn(THIS_FILE, 261, killed_timer);
			source_depot_timer_proc(NULL, WM_TIMER, g_last_timer_id, GetTickCount());
		}

		match_warn(THIS_FILE, 265, g_last_timer_id==0);
		g_last_timer_id = SetTimer(NULL, 0, k_disconnect_delay_milliseconds, source_depot_timer_proc);
		match_warn(THIS_FILE, 267, g_last_timer_id!=0);
		match_assert(THIS_FILE, 269, g_sdapi);
		match_assert(THIS_FILE, 270, g_source_depot_lock_count>0);

		if (--g_source_depot_lock_count == 0)
		{
			match_vwarn(THIS_FILE, 275, false, NULL);
			g_sdapi->Final();
		}
	}
}

void source_control_initialize(void)
{
	CComPtr<IUnknown> object;
	create_sdapi_object_function create_sdapi_object = (create_sdapi_object_function)get_library_procedure(k_sdapi_filename, "CreateSDAPIObject");

	if (create_sdapi_object)
	{
		create_sdapi_object(k_sdapi_class_id, (void **)&object);
	}

	g_sdapi = object;
}

void source_control_dispose(void)
{
	if (g_last_timer_id)
	{
		BOOL killed_timer = KillTimer(NULL, g_last_timer_id);

		match_warn(THIS_FILE, 415, killed_timer);
		source_depot_timer_proc(NULL, WM_TIMER, g_last_timer_id, GetTickCount());
		g_last_timer_id = 0;
	}

	g_sdapi.Release();
}

char const *source_control_get_error(void)
{
	return g_source_depot_error;
}

void source_control_clear_error(void)
{
	g_source_depot_error.Empty();
}

bool source_control_initialized(void)
{
	return g_sdapi != NULL;
}

bool source_control_logged_on(void)
{
	return g_sdapi && !g_source_depot_offline;
}

bool source_control_connect(bool connect)
{
	g_source_depot_offline = !connect;

	c_source_depot_lock lock;

	return !connect || (!g_source_depot_offline && g_source_depot_lock_count > 0);
}

void source_control_reconnect(void)
{
	source_control_connect(true);
}

static void source_depot_flags_from_vars(ISDVars *vars, unsigned long *flags)
{
	char const *have_revision;
	char const *value;

	if (vars->GetVar("haveRev", &have_revision, NULL, NULL) == S_OK)
	{
		SET_FLAG(*flags, _source_control_file_different_bit, vars->GetVar("headRev", &value, NULL, NULL) == S_OK && csstricmp(have_revision, value));
	}

	SET_FLAG(*flags, _source_control_file_checked_out_by_others_bit, vars->GetVar("otherOpen", &value, NULL, NULL) == S_OK);

	HRESULT result = vars->GetVar("action", &value, NULL, NULL);

	SET_FLAG(*flags, _source_control_file_checked_out_bit, result == S_OK);

	if (result == S_OK && !csstricmp(value, "add"))
	{
		*flags &= ~FLAG(_source_control_file_controlled_bit);
	}
	else
	{
		*flags |= FLAG(_source_control_file_controlled_bit);
	}
}

static void source_depot_file_from_vars(ISDVars *vars, s_source_control_file *file)
{
	char const *value;

	vars->GetVar("clientFile", &value, NULL, NULL);
	csstrnzcpy(file->name, value, sizeof(file->name));
	PathStripPath(file->name);
	csstrnlwr(file->name, sizeof(file->name));
	source_depot_flags_from_vars(vars, &file->flags);
}

static void source_depot_path_from_vars(ISDVars *vars, s_source_control_path *path)
{
	char const *value;

	vars->GetVar("dir", &value, NULL, NULL);
	csstrnzcpy(path->path, value, sizeof(path->path));
	PathStripPath(path->path);
	csstrnlwr(path->path, sizeof(path->path));
}

static void source_depot_depot_path_from_vars(ISDVars *vars, CAtlString *depot_path)
{
	char const *value;

	vars->GetVar("depotFile", &value, NULL, NULL);
	*depot_path = value;
}

/* "where": the path of a file in the depot */
class c_source_depot_where_user : public c_source_depot_user
{
public:
	c_source_depot_where_user() :
		m_depot_path(NULL)
	{
	}

	void set_depot_path(CAtlString *depot_path)
	{
		m_depot_path = depot_path;
	}

	STDMETHOD(OutputStat)(ISDVars *vars)
	{
		if (m_depot_path)
		{
			source_depot_depot_path_from_vars(vars, m_depot_path);
		}

		return S_OK;
	}

	CAtlString *m_depot_path;
};

/* the name is a guess. That the interface is asked for through a function which tests it shows in the registers of source_depot_build_changelist_text */
static inline ISDClientApi *source_depot_get_api(void)
{
	if (g_sdapi)
	{
		return g_sdapi;
	}

	return NULL;
}

/* the text of a new change with the files that are opened */
static CAtlString source_depot_build_changelist_text(array_template<s_source_control_path> const &in_local_paths, array_template<unsigned long> const &in_item_flags)
{
	char const *client;
	char const *user_name;

	match_assert(THIS_FILE, 884, in_local_paths.size()==in_item_flags.size());

	g_sdapi->GetClient(&client);
	g_sdapi->GetUser(&user_name);

	CAtlString changelist_text;

	changelist_text.Format("# A Source Depot Change Specification.\nChange:\tnew\n\nClient:\t%s\n\nUser:\t%s\n\nDescription:\n\t<enter description here>\n\nFiles:\n", client, user_name);

	for (long index = 0, count = in_local_paths.size(); index < count; ++index)
	{
		unsigned long flags = in_item_flags.element(index);

		if (TEST_FLAG(flags, _source_control_file_checked_out_bit) || !TEST_FLAG(flags, _source_control_file_controlled_bit))
		{
			CAtlString depot_path;
			CComObjectStackEx<c_source_depot_where_user> user;

			user.set_depot_path(&depot_path);
			source_depot_get_api()->SetArg(in_local_paths.element(index).path);

			if (SUCCEEDED(source_depot_get_api()->Run("where", &user, TRUE)))
			{
				char const *action = TEST_FLAG(flags, _source_control_file_controlled_bit) ? "edit" : "add";

				changelist_text += "\t" + depot_path + "\t# " + action + "\n";
			}
		}
	}

	return changelist_text;
}

/* lets the user edit the text of a change; false if the user deletes it */
static bool source_depot_edit_changelist_text(CAtlString *in_out_changelist_text)
{
	bool success = false;

	if (source_control_logged_on())
	{
		c_source_depot_lock lock;
		char const *editor;
		unsigned long error_code;

		match_assert(THIS_FILE, 946, in_out_changelist_text);

		{
			CComQIPtr<ISDClientUtilities> utilities(g_sdapi);
			CComPtr<ISDVars> settings;
			HRESULT hr = utilities->QuerySettings("SDFORMEDITOR", FALSE, &settings);

			settings->GetVarX("value", 0, &editor, NULL, NULL);
			match_warn(THIS_FILE, 957, SUCCEEDED(hr));
		}

		s_file_reference file;

		if (file_reference_create_temporary(&file))
		{
			if (file_open(&file, FLAG(_permission_write_bit), &error_code))
			{
				file_write(&file, in_out_changelist_text->GetLength(), static_cast<char const *>(*in_out_changelist_text));

				if (file_close(&file))
				{
					char path[256];
					unsigned long size;

					file_reference_get_fullpath(&file, path);
					_spawnl(_P_WAIT, editor, editor, path, NULL);

					if (file_get_size(&file, &size) && size)
					{
						success = file_read_into_buffer(&file, in_out_changelist_text->GetBuffer(size + 1), size);
						in_out_changelist_text->ReleaseBuffer(size);
					}
					else
					{
						in_out_changelist_text->Empty();
					}
				}

				file_delete(&file);
			}
		}
	}

	return success;
}

static bool source_depot_submit(CAtlString changelist_text)
{
	bool success = false;

	if (source_control_logged_on())
	{
		CComObjectStackEx<c_source_depot_submit_user> user;
		int files_offset = changelist_text.Find("\n\nFiles:\n");

		if (files_offset != NONE)
		{
			CAtlString version;

			version.Format("\n\t%s\n", shell_get_version());
			changelist_text.Insert(files_offset, version);
		}

		changelist_text.Replace("<enter description here>", "This is a default checkin description.");
		user.set_changelist_text(changelist_text);

		c_source_depot_lock lock;

		HRESULT result = g_sdapi->Run("submit -i", &user, FALSE);

		success = result == S_OK;
	}

	return success;
}

static bool source_depot_get_directories(char const *path, array_template<s_source_control_path> *directories)
{
	HRESULT result = E_FAIL;

	if (source_control_logged_on())
	{
		c_source_depot_lock lock;
		CAtlString files(path);

		files += "/*";

		CComObjectStackEx<c_source_depot_directories_user> user;

		user.set_directories(directories);
		files.Replace('\\', '/');
		g_sdapi->SetArg(files);
		result = g_sdapi->Run("dirs", &user, TRUE);
	}

	return SUCCEEDED(result);
}

static bool source_depot_get_files(char const *path, array_template<s_source_control_file> *out_files)
{
	HRESULT result = E_FAIL;

	if (source_control_logged_on())
	{
		c_source_depot_lock lock;
		CAtlString files(path);

		files += "/*";

		CComObjectStackEx<c_source_depot_files_user> user;

		user.set_files(out_files);
		files.Replace('\\', '/');
		g_sdapi->SetArg(files);
		result = g_sdapi->Run("fstat", &user, TRUE);
	}

	return SUCCEEDED(result);
}

bool source_control_get_directory_contents(char const *path, array_template<s_source_control_path> *directories, array_template<s_source_control_file> *files)
{
	bool got_directories = source_depot_get_directories(path, directories);
	bool got_files = source_depot_get_files(path, files);

	return got_directories || got_files;
}

void source_control_show_history(char const *path)
{
	CAtlString file(path);

	file.Replace('\\', '/');
	_spawnl(_P_NOWAIT, k_sdv_filename, k_sdv_filename, "filelog", static_cast<char const *>(file), NULL);
}

unsigned long source_control_get_file_flags(char const *path)
{
	unsigned long flags = 0;

	if (source_control_logged_on())
	{
		c_source_depot_lock lock;
		s_source_control_file item = {0};
		CComObjectStackEx<c_source_depot_file_user> user;

		user.set_file(&item);

		CAtlString file(path);

		file.Replace('\\', '/');
		g_sdapi->SetArg(file);

		HRESULT result = g_sdapi->Run("fstat", &user, TRUE);

		if (result == S_OK)
		{
			flags = item.flags;
		}
	}

	return flags;
}

bool source_control_read_file(char const *path, array_template<byte> *contents)
{
	HRESULT result = E_FAIL;

	if (source_control_logged_on())
	{
		CComObjectStackEx<c_source_depot_print_user> user;

		user.set_output(contents);

		c_source_depot_lock lock;
		CAtlString file(path);

		file.Replace('\\', '/');
		g_sdapi->SetArg(file);
		result = g_sdapi->Run("print", &user, FALSE);
	}

	return SUCCEEDED(result);
}

bool source_control_get_files_flags(array_template<s_source_control_path> const *paths, array_template<unsigned long> *flags)
{
	bool success = false;

	if (source_control_logged_on())
	{
		c_source_depot_lock lock;

		for (long index = 0, count = paths->size(); index < count; ++index)
		{
			*flags->get_new_element() = source_control_get_file_flags(paths->element(index).path);
		}
	}

	return success;
}

static bool source_depot_run(char const *command, char const *path)
{
	HRESULT result = E_FAIL;

	if (source_control_logged_on())
	{
		CAtlString file(path);
		CComObjectStackEx<c_source_depot_user> user;

		if (!file.IsEmpty())
		{
			file.Replace('\\', '/');
			g_sdapi->SetArg(file);
		}

		result = g_sdapi->Run(command, &user, FALSE);
	}

	return result == S_OK;
}

static bool source_depot_run_for_files(char const *command, array_template<s_source_control_path> const *paths)
{
	HRESULT result = E_FAIL;

	if (source_control_logged_on())
	{
		CComObjectStackEx<c_source_depot_user> user;
		c_source_depot_lock lock;

		for (long index = 0, count = paths->size(); index < count; ++index)
		{
			CAtlString file(paths->element(index).path);

			file.Replace('\\', '/');
			g_sdapi->SetArg(file);
		}

		result = g_sdapi->Run(command, &user, FALSE);
	}

	return result == S_OK;
}

bool source_control_checkout_file(char const *path)
{
	return source_depot_run("edit", path);
}

bool source_control_undo_checkout_file(char const *path)
{
	return source_depot_run("revert", path);
}

bool source_control_update_file(char const *path)
{
	return source_depot_run("sync", path);
}

bool source_control_get_latest_file(char const *path)
{
	return source_depot_run("sync -f", path);
}

bool source_control_move_file(char const *old_path, char const *new_path)
{
	char command[4096];

	return source_depot_run(csnzprintf(command, sizeof(command), "integrate -f \"%s\" \"%s\"", old_path, new_path), NULL) && source_depot_run("delete", old_path);
}

bool source_control_update_files(array_template<s_source_control_path> const *paths)
{
	return source_depot_run_for_files("sync", paths);
}

bool source_control_get_latest_files(array_template<s_source_control_path> const *paths)
{
	return source_depot_run_for_files("sync -f", paths);
}

bool source_control_checkout_files(array_template<s_source_control_path> const *paths)
{
	return source_depot_run_for_files("edit", paths);
}

bool source_control_undo_checkout_files(array_template<s_source_control_path> const *paths)
{
	return source_depot_run_for_files("revert", paths);
}

bool source_control_add_files(array_template<s_source_control_path> const *paths)
{
	return source_depot_run_for_files("add", paths);
}

static bool source_depot_checkin_files(array_template<s_source_control_path> const *paths, bool keep_checked_out)
{
	bool success = false;

	if (source_control_logged_on())
	{
		array_template<unsigned long> flags;

		source_control_get_files_flags(paths, &flags);

		for (long index = 0, count = paths->size(); index < count; ++index)
		{
			if (!(flags.element(index) & (FLAG(_source_control_file_controlled_bit) | FLAG(_source_control_file_checked_out_bit))))
			{
				source_depot_run("add", paths->element(index).path);
			}
		}

		CAtlString changelist_text = source_depot_build_changelist_text(*paths, flags);

		if ((g_source_depot_silent || source_depot_edit_changelist_text(&changelist_text)) && source_depot_submit(changelist_text))
		{
			success = true;

			if (keep_checked_out)
			{
				for (long index = 0, count = paths->size(); index < count; ++index)
				{
					unsigned long file_flags = flags.element(index);

					if (TEST_FLAG(file_flags, _source_control_file_checked_out_bit) || !TEST_FLAG(file_flags, _source_control_file_controlled_bit))
					{
						char const *path = paths->element(index).path;

						if (source_depot_run("edit", path))
						{
							console_printf("%s checked in successfully", PathFindFileName(path));
						}
					}
				}
			}
		}
		else
		{
			success = false;

			if (!changelist_text.IsEmpty() && !g_source_depot_error.IsEmpty())
			{
				shell_ask_user(g_source_depot_error, "Source Depot error", _shell_query_message);
			}
		}
	}

	return success;
}

bool source_control_checkin_files(array_template<s_source_control_path> const *paths)
{
	return source_depot_checkin_files(paths, false);
}

bool source_control_checkin_and_checkout_files(array_template<s_source_control_path> const *paths)
{
	return source_depot_checkin_files(paths, true);
}

bool source_control_checkin_file(char const *path)
{
	array_template<s_source_control_path> paths;

	csstrnzcpy(paths.get_new_element()->path, path, sizeof(s_source_control_path));

	return source_depot_checkin_files(&paths, false);
}
