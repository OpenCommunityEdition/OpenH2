#ifndef __MF_PLAYER_H__
#define __MF_PLAYER_H__
#pragma once

/* Plays a movie with Media Foundation: the player of Microsoft's samples. The names of the class, of its functions and of m_pSession, m_pSource and OpenComplete are in texts of the program. */

/* ---------- headers */

#include "bink/mf_sdk.h"
#include "bink/mf_util.h"

/* ---------- constants */

enum
{
	/* to the window of the events: wparam is the HRESULT. The name is a guess. */
	WM_APP_PLAYER_ERROR = WM_APP + 12
};

/* ---------- types */

class mf_player : public IMFAsyncCallback
{
public:
	enum PlayerState
	{
		Ready = 0,
		OpenPending,
		OpenComplete,
		Started,
		PausePending,
		Paused,
		StartPending
	};

	static HRESULT Create(HWND hVideo, HWND hEvent, mf_player **ppPlayer);

	STDMETHODIMP QueryInterface(REFIID riid, void **ppv);
	STDMETHODIMP_(ULONG) AddRef();
	STDMETHODIMP_(ULONG) Release();
	STDMETHODIMP GetParameters(DWORD *flags, DWORD *queue);
	STDMETHODIMP Invoke(IMFAsyncResult *pResult);

	HRESULT OpenURL(WCHAR const *sURL);
	HRESULT Play();
	HRESULT Pause();
	HRESULT ShutDown();
	HRESULT Repaint();
	HRESULT ResizeVideo(WORD width, WORD height);

	PlayerState GetState() const
	{
		return m_state;
	}

protected:
	mf_player(HWND hVideo, HWND hEvent, HRESULT &hr);
	virtual ~mf_player();
	virtual HRESULT Initialize();

	void NotifyError(HRESULT hr)
	{
		TRACE((L"NotifyError: 0x%X", hr));
		m_state = Ready;
		PostMessageA(m_hwndEvent, WM_APP_PLAYER_ERROR, (WPARAM)hr, 0);
	}

	HRESULT CreateSession();
	HRESULT CloseSession();
	HRESULT StartPlayback();
	HRESULT CreateMediaSource(WCHAR const *sURL);
	HRESULT CreateTopologyFromSource(IMFTopology **ppTopology);
	HRESULT AddBranchToPartialTopology(IMFTopology *pTopology, IMFPresentationDescriptor *pSourcePD, DWORD iStream);
	HRESULT CreateSourceStreamNode(IMFPresentationDescriptor *pSourcePD, IMFStreamDescriptor *pSourceSD, IMFTopologyNode **ppNode);
	HRESULT CreateOutputNode(IMFStreamDescriptor *pSourceSD, IMFTopologyNode **ppNode);

	HRESULT OnTopologyReady(IMFMediaEvent *pEvent);
	HRESULT OnSessionStarted(IMFMediaEvent *pEvent);
	HRESULT OnSessionPaused(IMFMediaEvent *pEvent);
	HRESULT OnSessionClosed(IMFMediaEvent *pEvent);
	HRESULT OnPresentationEnded(IMFMediaEvent *pEvent);

	long m_nRefCount;
	IMFMediaSession *m_pSession;
	IMFMediaSource *m_pSource;
	IMFVideoDisplayControl *m_pVideoDisplay;
	HWND m_hwndVideo;
	HWND m_hwndEvent;
	PlayerState m_state;
	HANDLE m_hCloseEvent;
};

#endif // __MF_PLAYER_H__
