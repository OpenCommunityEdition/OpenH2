#pragma once

// MCC retains assertions, debug allocation arguments and checked datum access.
#define DEBUG
#define ASSERTS_ENABLED

static_assert(sizeof(void *) == 8 && sizeof(long) == 4 && sizeof(wchar_t) == 2, "MCC x64 ABI");
