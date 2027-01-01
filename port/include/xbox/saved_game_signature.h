#ifndef __SAVED_GAME_SIGNATURE_H__
#define __SAVED_GAME_SIGNATURE_H__
#pragma once

#include "memory/secure_signature.h"
#include "xbox/files.h"

namespace xbox
{
enum
{
	/* TU saves pass zero or NON_ROAMABLE. Both use the installation key. */
	XCALCSIG_FLAG_NON_ROAMABLE = 1,
	/* cache_file_verification_initialize passes 4 for the map digest. */
	XCALCSIG_FLAG_DIGEST = 4
};
typedef s_secure_signature XCALCSIG_SIGNATURE;

unsigned long XCalculateSignatureGetSize(unsigned long flags);
HANDLE XCalculateSignatureBegin(unsigned long flags);
unsigned long XCalculateSignatureUpdate(HANDLE handle, unsigned char const *data, unsigned long size);
unsigned long XCalculateSignatureEnd(HANDLE handle, XCALCSIG_SIGNATURE *signature);
}

#endif
