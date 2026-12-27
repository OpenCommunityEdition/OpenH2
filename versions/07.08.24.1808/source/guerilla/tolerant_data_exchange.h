#ifndef __TOLERANT_DATA_EXCHANGE_H__
#define __TOLERANT_DATA_EXCHANGE_H__
#pragma once

/* ---------- prototypes */

// like the functions of MFC, but text that is no number becomes zero instead of a message box
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, BYTE& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, unsigned short& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, short& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, int& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, unsigned int& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, long& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, unsigned long& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, float& value);
void AFXAPI TolerantDDX_Text(CDataExchange* pDX, int nIDC, double& value);

#endif // __TOLERANT_DATA_EXCHANGE_H__
