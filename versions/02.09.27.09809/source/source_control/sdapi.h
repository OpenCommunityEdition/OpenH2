#ifndef __SDAPI_H__
#define __SDAPI_H__
#pragma once

/* The part of the interface of Source Depot's sdapi.dll that the programs use.
   The order and the size of the methods are certain, most of their names are not. */

/* ---------- headers */

#include <windows.h>
#include <ole2.h>

/* ---------- types */

/* named values, which a command returns for each file */
struct __declspec(novtable) ISDVars : public IUnknown
{
	STDMETHOD(GetVar)(char const *name, char const **value, int *length, BOOL *text) = 0;
	STDMETHOD(GetVarX)(char const *name, int index, char const **value, int *length, BOOL *text) = 0;
};

/* gets the output of a command */
struct __declspec(uuid("1d0087d5-c8eb-42a0-afc8-dfa8b453a9b9")) __declspec(novtable) ISDClientUser : public IUnknown
{
	STDMETHOD(OutputText)(char const *text, int length) = 0;
	STDMETHOD(OutputBinary)(unsigned char const *data, int size) = 0;
	STDMETHOD(OutputInfo)(int indent, char const *text) = 0;
	STDMETHOD(OutputWarning)(int indent, char const *text, BOOL empty) = 0;
	STDMETHOD(OutputError)(char const *text) = 0;
	STDMETHOD(OutputStat)(ISDVars *vars) = 0;
	STDMETHOD(Finished)(void) = 0;
};

/* answers the questions of a command */
struct __declspec(uuid("3696bcc4-fdeb-49f9-9ced-12f4338c2669")) __declspec(novtable) ISDInputUser : public IUnknown
{
	STDMETHOD(InputData)(VARIANT *input) = 0;
	STDMETHOD(Prompt)(char const *text, VARIANT *response, BOOL password) = 0;
	STDMETHOD(PromptYesNo)(char const *text) = 0;
	STDMETHOD(ErrorPause)(char const *text) = 0;
};

/* shows and edits files for a command */
struct __declspec(uuid("21d212a9-c2b9-4441-b9a3-dfba59821bcc")) __declspec(novtable) ISDActionUser : public IUnknown
{
	STDMETHOD(Diff)(char const *program, char const *left_path, char const *right_path, DWORD flags, char const *paginator, char const *text) = 0;
	STDMETHOD(EditForm)(char const *program, char const *path) = 0;
	STDMETHOD(EditFile)(char const *program, char const *path, char const *text) = 0;
	STDMETHOD(Merge)(char const *program, char const *base_path, char const *left_path, char const *right_path, char const *result_path, char const *text) = 0;
};

struct __declspec(uuid("a81bb025-1174-4bc7-930e-c3158cf87237")) __declspec(novtable) ISDClientApi : public IUnknown
{
	STDMETHOD(Init)(ISDClientUser *user) = 0;
	STDMETHOD(SetProtocol)(char const *variable, char const *value) = 0;
	STDMETHOD(SetArg)(char const *argument) = 0;
	STDMETHOD(SetArgv)(int count, char const **arguments) = 0;
	STDMETHOD(Run)(char const *function, ISDClientUser *user, BOOL structured) = 0;
	STDMETHOD(Final)(void) = 0;
	STDMETHOD(Dropped)(void) = 0;
	STDMETHOD(GetErrorString)(char const **text) = 0;
	STDMETHOD(unknown_2C)(void) = 0;
	STDMETHOD(unknown_30)(void) = 0;
	STDMETHOD(unknown_34)(void) = 0;
	STDMETHOD(unknown_38)(void) = 0;
	STDMETHOD(unknown_3C)(void) = 0;
	STDMETHOD(unknown_40)(void) = 0;
	STDMETHOD(unknown_44)(void) = 0;
	STDMETHOD(unknown_48)(void) = 0;
	STDMETHOD(unknown_4C)(void) = 0;
	STDMETHOD(unknown_50)(void) = 0;
	STDMETHOD(unknown_54)(void) = 0;
	STDMETHOD(unknown_58)(void) = 0;
	STDMETHOD(unknown_5C)(void) = 0;
	STDMETHOD(GetUser)(char const **user) = 0;
	STDMETHOD(unknown_64)(void) = 0;
	STDMETHOD(GetClient)(char const **client) = 0;
};

struct __declspec(uuid("efc0f46d-c483-4a70-a7ee-a261d9592ed2")) __declspec(novtable) ISDClientUtilities : public IUnknown
{
	STDMETHOD(unknown_0C)(void) = 0;
	STDMETHOD(unknown_10)(void) = 0;
	STDMETHOD(unknown_14)(void) = 0;
	STDMETHOD(unknown_18)(void) = 0;
	STDMETHOD(unknown_1C)(void) = 0;
	STDMETHOD(QuerySettings)(char const *name, BOOL all, ISDVars **vars) = 0;
};

typedef HRESULT (STDAPICALLTYPE *create_sdapi_object_function)(REFCLSID class_id, void **object);

#endif // __SDAPI_H__
