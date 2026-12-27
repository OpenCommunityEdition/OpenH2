#ifndef __NUMBER_TEXT_VALIDATORS_H__
#define __NUMBER_TEXT_VALIDATORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

class CTextValidator
{
public:
	virtual ~CTextValidator()
	{
	}

	virtual bool IsValidText(CString text) = 0;
};

class CRealTextValidator : public CTextValidator
{
public:
	virtual bool IsValidText(CString text)
	{
		char* end;

		strtod(text, &end);
		return (end && !*end) || text == "." || text == "-" || text == "-.";
	}
};

class CRealFractionTextValidator : public CTextValidator
{
public:
	virtual bool IsValidText(CString text)
	{
		char* end;
		real value = (real)strtod(text, &end);

		return (0.0f <= value && value <= 1.0f && end && !*end) || text == "." || text == "-" || text == "-.";
	}
};

/* ---------- prototypes */

CTextValidator* get_text_validator(long field_type);

#endif // __NUMBER_TEXT_VALIDATORS_H__
