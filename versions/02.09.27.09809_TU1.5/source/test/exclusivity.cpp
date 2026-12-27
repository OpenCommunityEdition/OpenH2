/* ---------- headers */

#include "cseries/cseries.h"
#include "main/console.h"
#include "test/exclusivity.h"

#include <xtl.h>

/* ---------- constants */

#define EXCLUSIVE_CONTENT_DRIVE_ROOT "x:\\"

/* ---------- globals */

static bool g_exclusivity_force_never_available;
static bool g_exclusivity_force_always_available;
static bool g_exclusivity_force_validation_success;
static bool g_exclusivity_force_validation_fail;

/* ---------- public code */

bool exclusivity_is_available(void)
{
	bool available = false;

	if (GetFileAttributesA(EXCLUSIVE_CONTENT_DRIVE_ROOT) != NONE)
	{
		available = true;
	}

	if (g_exclusivity_force_never_available)
	{
		available = false;
	}

	if (g_exclusivity_force_always_available)
	{
		available = true;
	}

	return available;
}

bool exclusivity_is_level_path(char const *path)
{
	bool valid = strncmp(EXCLUSIVE_CONTENT_DRIVE_ROOT, path, strlen(EXCLUSIVE_CONTENT_DRIVE_ROOT)) == 0;

	if (g_exclusivity_force_validation_fail)
	{
		valid = false;
	}

	if (g_exclusivity_force_validation_success)
	{
		valid = true;
	}

	return valid;
}

void exclusivity_test_force_never_available(bool setting)
{
	g_exclusivity_force_never_available = setting;
}

void exclusivity_test_force_always_available(bool setting)
{
	g_exclusivity_force_always_available = setting;
}

void exclusivity_test_force_validation_success(bool setting)
{
	g_exclusivity_force_validation_success = setting;
}

void exclusivity_test_force_validation_fail(bool setting)
{
	g_exclusivity_force_validation_fail = setting;
}

void exclusivity_test_is_available(void)
{
	console_printf("exclusive content drive visible: %s", exclusivity_is_available() ? "true" : "false");
}
