#pragma once
#include <windows.h>
struct IDirectSound;
struct IDirectSoundBuffer;
typedef IDirectSound *LPDIRECTSOUND;
typedef IDirectSoundBuffer *LPDIRECTSOUNDBUFFER;
#define DSBVOLUME_MAX 0
#define DSBVOLUME_MIN (-10000)
extern "C" HRESULT WINAPI DirectSoundEnumerateA(BOOL (CALLBACK *)(LPGUID,LPCSTR,LPCSTR,LPVOID), LPVOID);
