#ifndef __MODEL_BULK_IMPORT_DIALOG_H__
#define __MODEL_BULK_IMPORT_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

/* the button that imports everything that a model refers to */
class c_model_bulk_import_dialog : public field_dialog
{
	DECLARE_DYNCREATE(c_model_bulk_import_dialog)

public:
	enum
	{
		IDD = IDD_MODEL_BULK_IMPORT
	};

	virtual int create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnImport();

	DECLARE_MESSAGE_MAP()
};

#endif // __MODEL_BULK_IMPORT_DIALOG_H__
