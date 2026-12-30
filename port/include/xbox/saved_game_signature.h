#ifndef __SAVED_GAME_SIGNATURE_H__
#define __SAVED_GAME_SIGNATURE_H__
#pragma once

#include "memory/secure_signature.h"
#include "xbox/files.h"

namespace xbox
{
/* TU passes either zero or this flag for saved games. Both desktop
   formats use the key of the installation that created the record. */
enum { XCALCSIG_FLAG_NON_ROAMABLE = 1 };
typedef s_secure_signature XCALCSIG_SIGNATURE;

HANDLE XCalculateSignatureBegin(unsigned long flags);
unsigned long XCalculateSignatureUpdate(HANDLE handle, unsigned char const *data, unsigned long size);
unsigned long XCalculateSignatureEnd(HANDLE handle, XCALCSIG_SIGNATURE *signature);
}

#endif
