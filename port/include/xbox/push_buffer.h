#ifndef OPENH2_XBOX_PUSH_BUFFER_H
#define OPENH2_XBOX_PUSH_BUFFER_H
#pragma once

struct D3DDevice;

/* Both TU geometry flush paths call the single-device entry points without arguments. */
void __stdcall D3DDevice_KickPushBuffer(void);
int __stdcall D3DDevice_IsBusy(void);

inline void IDirect3DDevice8_KickPushBuffer(D3DDevice *)
{
	D3DDevice_KickPushBuffer();
}

inline int IDirect3DDevice8_IsBusy(D3DDevice *)
{
	return D3DDevice_IsBusy();
}

#endif
