#ifndef __STL_HEADERS_H__
#define __STL_HEADERS_H__
#pragma once

/* The common precompiled header of the game with the standard library in front, for the files where that can be seen: the compiler sorts the
   functions of a file and the inline functions of a precompiled header by the amount of code in front of them. See docs/vista_2007.md. */

/* ---------- headers */

#include <string>
#include <vector>
#include <map>
#include <set>
#include <list>
#include <deque>
#include <iostream>
#include <algorithm>
#include <functional>

#include "cseries/headers.h"

#endif // __STL_HEADERS_H__
