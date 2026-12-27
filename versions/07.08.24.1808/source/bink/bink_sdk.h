#ifndef __BINK_SDK_H__
#define __BINK_SDK_H__
#pragma once

/* The part of RAD Game Tools' Bink library that bink_playback.cpp uses. */

/* ---------- constants */

#define RADLINK __stdcall
#define RADEXPLINK __stdcall
#define RADEXPFUNC extern "C"

#define BINKPRELOADALL 0x00002000L
#define BINKSNDTRACK 0x00004000L
#define BINKNOTHREADEDIO 0x08000000L

#define BINKSURFACE32 3
#define BINKSURFACE32A 5
#define BINKSURFACE4444 7
#define BINKSURFACE5551 8
#define BINKSURFACE555 9
#define BINKSURFACE565 10
#define BINKCOPYALL 0x80000000L

/* ---------- macros */

#define BinkSoundUseDirectSound(lpDS) BinkSetSoundSystem(BinkOpenDirectSound, (U32)(lpDS))

/* ---------- types */

typedef unsigned long U32;
typedef long S32;

/* The library allocates these. Only the start is declared here. */
typedef struct BINK
{
	U32 Width;
	U32 Height;
	U32 Frames;
	U32 FrameNum;
	U32 LastFrameNum;
	U32 FrameRate;
	U32 FrameRateDiv;
} BINK, *HBINK;

typedef struct BINKREALTIME
{
	U32 FrameNum;
	U32 FrameRate;
	U32 FrameRateDiv;
	U32 Frames;
	U32 FramesTime;
	U32 FramesVideoDecompTime;
	U32 FramesAudioDecompTime;
	U32 FramesReadTime;
	U32 FramesIdleReadTime;
	U32 FramesThreadReadTime;
	U32 FramesBlitTime;
	U32 ReadBufferSize;
	U32 ReadBufferUsed;
	U32 FramesDataRate;
} BINKREALTIME;

typedef struct BINKSUMMARY
{
	U32 Width;
	U32 Height;
	U32 TotalTime;
	U32 FileFrameRate;
	U32 FileFrameRateDiv;
	U32 FrameRate;
	U32 FrameRateDiv;
	U32 TotalOpenTime;
	U32 TotalFrames;
	U32 TotalPlayedFrames;
	U32 SkippedFrames;
	U32 SkippedBlits;
	U32 SoundSkips;
	U32 TotalBlitTime;
	U32 TotalReadTime;
	U32 TotalVideoDecompTime;
	U32 TotalAudioDecompTime;
	U32 TotalIdleReadTime;
	U32 TotalBackReadTime;
	U32 TotalReadSpeed;
	U32 SlowestFrameTime;
	U32 Slowest2FrameTime;
	U32 SlowestFrameNum;
	U32 Slowest2FrameNum;
	U32 AverageDataRate;
	U32 AverageFrameSize;
	U32 HighestMemAmount;
	U32 TotalIOMemory;
	U32 HighestIOUsed;
	U32 Highest1SecRate;
	U32 Highest1SecFrame;
} BINKSUMMARY;

typedef void *BINKSNDOPEN;
typedef BINKSNDOPEN (RADLINK *BINKSNDSYSOPEN)(U32 param);

typedef void *(RADLINK *BINKMEMALLOC)(unsigned int bytes);
typedef void (RADLINK *BINKMEMFREE)(void *ptr);

/* ---------- prototypes */

RADEXPFUNC HBINK RADEXPLINK BinkOpen(char const *name, U32 flags);
RADEXPFUNC void RADEXPLINK BinkClose(HBINK bnk);
RADEXPFUNC S32 RADEXPLINK BinkDoFrame(HBINK bnk);
RADEXPFUNC void RADEXPLINK BinkNextFrame(HBINK bnk);
RADEXPFUNC S32 RADEXPLINK BinkWait(HBINK bnk);
RADEXPFUNC S32 RADEXPLINK BinkCopyToBuffer(HBINK bnk, void *dest, S32 destpitch, U32 destheight, U32 destx, U32 desty, U32 flags);
RADEXPFUNC void RADEXPLINK BinkGetSummary(HBINK bnk, BINKSUMMARY *sum);
RADEXPFUNC void RADEXPLINK BinkGetRealtime(HBINK bnk, BINKREALTIME *run, U32 frames);
RADEXPFUNC void RADEXPLINK BinkSetMemory(BINKMEMALLOC a, BINKMEMFREE f);
RADEXPFUNC void RADEXPLINK BinkSetSoundTrack(U32 total_tracks, U32 *tracks);
RADEXPFUNC void RADEXPLINK BinkSetMixBins(HBINK bnk, U32 trackid, U32 *mix_bins, U32 total);
RADEXPFUNC void RADEXPLINK BinkSetMixBinVolumes(HBINK bnk, U32 trackid, U32 *vol_mix_bins, S32 *volumes, U32 total);
RADEXPFUNC S32 RADEXPLINK BinkSetSoundSystem(BINKSNDSYSOPEN open, U32 param);
RADEXPFUNC BINKSNDOPEN RADEXPLINK BinkOpenDirectSound(U32 param);

#endif // __BINK_SDK_H__
