#ifndef __FIELD_CUSTOM_DIALOG_H__
#define __FIELD_CUSTOM_DIALOG_H__
#pragma once

/* ---------- types */

class field_information;

class field_custom_dialog
{
public:
	static CRuntimeClass* get_custom_dialog_class(const field_information* field);
};

#endif // __FIELD_CUSTOM_DIALOG_H__
