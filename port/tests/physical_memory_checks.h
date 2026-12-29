#ifndef OPENH2_PHYSICAL_MEMORY_CHECKS_H
#define OPENH2_PHYSICAL_MEMORY_CHECKS_H
#pragma once

/* ---------- headers */

#include "cache/physical_memory_map.h"
#include "cseries/cseries_errors.h"
#include "xbox/physical_memory.h"
#include "xbox/physical_pages.h"

#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <errno.h>
#include <unistd.h>
#endif

/* ---------- constants */

enum
{
	k_base = 0x80061000,
	k_size = 0x30e4000,
	k_page = k_physical_memory_page_size
};

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- code */

static void check_host_read_only(byte *address)
{
#ifdef _WIN32
	MEMORY_BASIC_INFORMATION info;
	CHECK(VirtualQuery(address, &info, sizeof(info)) == sizeof(info));
	CHECK(info.State == MEM_COMMIT && info.Protect == PAGE_READONLY);
#else
	/* EFAULT alone would also accept an inaccessible page. */
	byte value = *(volatile byte *)address;
	int descriptors[2];
	CHECK(pipe(descriptors) == 0);
	CHECK(write(descriptors[1], "x", 1) == 1);
	CHECK(read(descriptors[0], address, 1) == -1 && errno == EFAULT);
	close(descriptors[0]);
	close(descriptors[1]);
	CHECK(*address == value);
#endif
}

static void check_read_only(byte *address)
{
	CHECK(XQueryMemoryProtect(address) == PAGE_READONLY);
	check_host_read_only(address);
}

#endif
