/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/ansi_string.h"
#include "guerilla/string_conversion.h"
#include "guerilla/tag_dependencies.h"
#include "zlib/zlib.h"

/* ---------- code */

/* An object of its own in 2007, away from tag_dependencies.cpp in guerilla and sapien. The name of this file is a guess. */

c_tag_description::c_tag_description(unsigned long group_tag, CAtlStringW name) :
	name(c_converted_string(name))
{
	this->group_tag = group_tag;
	name_checksum = adler32(0, (Bytef const*)c_ansi_string(name).c_str(), name.GetLength());
}

c_tag_description::c_tag_description(unsigned long group_tag, CAtlStringA name) :
	name(c_converted_string(name))
{
	this->group_tag = group_tag;
	name_checksum = adler32(0, (Bytef const*)static_cast<char const*>(name), name.GetLength());
}
