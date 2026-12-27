/* ---------- headers */

#include "stdafx.h"
#include "guerilla/number_text_validators.h"

#include "cseries/cseries.h"
#include "guerilla/fixed_map.h"
#include "tag_files/tag_groups.h"

#include <errno.h>
#include <limits>

/* ---------- types */

template<typename t_integer>
class CIntegerTextValidator : public CTextValidator
{
public:
	virtual bool IsValidText(CString text)
	{
		char* end;

		errno = 0;
		long value = strtol(text, &end, 0);
		return errno != ERANGE && end && !*end && value >= (std::numeric_limits<t_integer>::min)() && value <= (std::numeric_limits<t_integer>::max)();
	}
};

class CRealTextValidator : public CTextValidator
{
public:
	virtual bool IsValidText(CString text)
	{
		char* end;

		strtod(text, &end);
		return (end && !*end) || text == ".";
	}
};

class CRealFractionTextValidator : public CTextValidator
{
public:
	virtual bool IsValidText(CString text)
	{
		char* end;
		real value = (real)strtod(text, &end);

		return (0.0f <= value && value <= 1.0f && end && !*end) || text == ".";
	}
};

template<int k_maximum_length>
class CTagStringTextValidator : public CTextValidator
{
public:
	virtual bool IsValidText(CString text)
	{
		return text.GetLength() <= k_maximum_length;
	}
};

class CTagTextValidator : public CTextValidator
{
public:
	virtual bool IsValidText(CString text)
	{
		return text.GetLength() <= sizeof(unsigned long);
	}
};

/* ---------- globals */

static CIntegerTextValidator<long> long_integer_validator;
static CIntegerTextValidator<short> short_integer_validator;
static CIntegerTextValidator<char> char_integer_validator;
static CRealTextValidator real_validator;
static CRealFractionTextValidator real_fraction_validator;
static CTagStringTextValidator<31> string_validator;
static CTagStringTextValidator<255> long_string_validator;
static CTagStringTextValidator<127> string_id_validator;
static CTagStringTextValidator<27> old_string_id_validator;
static CTagTextValidator tag_validator;

static fixed_map<long, CTextValidator*>::value_type field_to_validator_map_values[] =
{
	{ _field_string, &string_validator },
	{ _field_long_string, &long_string_validator },
	{ _field_string_id, &string_id_validator },
	{ _field_old_string_id, &old_string_id_validator },
	{ _field_char_integer, &char_integer_validator },
	{ _field_short_integer, &short_integer_validator },
	{ _field_long_integer, &long_integer_validator },
	{ _field_angle, &real_validator },
	{ _field_tag, &tag_validator },
	{ _field_real, &real_validator },
	{ _field_real_fraction, &real_fraction_validator },
	{ NONE, NULL }
};

fixed_map<long, CTextValidator*> field_to_validator_map(field_to_validator_map_values, NULL, NONE);

/* ---------- code */

CTextValidator* get_text_validator(long field_type)
{
	return field_to_validator_map.get(field_type);
}
