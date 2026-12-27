#ifndef __XGRAPHICS_WIN32_H__
#define __XGRAPHICS_WIN32_H__
#pragma once

/* The Windows library of the Xbox SDK, xgraphics.lib. The SDK's own header needs the Direct3D of the Xbox, which can not be used together with that of Windows. */

/* ---------- constants */

/* D3DFORMATs of the Xbox */
enum
{
	_xbox_d3dfmt_dxt1 = 0x0C,
	_xbox_d3dfmt_dxt3 = 0x0E,
	_xbox_d3dfmt_dxt5 = 0x0F,
	_xbox_d3dfmt_lin_a8r8g8b8 = 0x12
};

/* ---------- prototypes */

extern "C" long __stdcall XGCompressRect(void *destination, long destination_format, unsigned long destination_pitch, unsigned long width, unsigned long height, void *source, long source_format, unsigned long source_pitch, real alpha_reference, unsigned long flags);

#endif // __XGRAPHICS_WIN32_H__
