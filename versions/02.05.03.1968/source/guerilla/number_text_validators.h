#ifndef __NUMBER_TEXT_VALIDATORS_H__
#define __NUMBER_TEXT_VALIDATORS_H__
#pragma once

/* ---------- types */

class CTextValidator
{
public:
	virtual ~CTextValidator()
	{
	}

	virtual bool IsValidText(CString text) = 0;
};

/* ---------- prototypes */

CTextValidator* get_text_validator(long field_type);

#endif // __NUMBER_TEXT_VALIDATORS_H__
