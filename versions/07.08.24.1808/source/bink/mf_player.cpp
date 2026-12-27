/* ---------- headers */

/* first: cseries.h replaces memset and memcmp, which the inline functions of the Windows headers use */
#include "bink/mf_player.h"

#include "cseries/cseries.h"

/* ---------- constants */

#define THIS_FILE "..\\bink\\mf_player.cpp"

/* ---------- prototypes */

LPCWSTR EventName(MediaEventType meType);

/* ---------- public code */

HRESULT mf_player::Create(HWND hVideo, HWND hEvent, mf_player **ppPlayer)
{
	HRESULT hr = S_OK;

	TRACE((L"mf_player::Create"));

	match_assert(THIS_FILE, 36, hVideo != NULL);
	match_assert(THIS_FILE, 37, hEvent != NULL);

	mf_player *pPlayer = new mf_player(hVideo, hEvent, hr);

	if (pPlayer == NULL)
	{
		return E_OUTOFMEMORY;
	}

	hr = pPlayer->Initialize();

	if (SUCCEEDED(hr))
	{
		*ppPlayer = pPlayer;
		(*ppPlayer)->AddRef();
	}
	else
	{
		delete pPlayer;
	}

	return hr;
}

HRESULT mf_player::Initialize()
{
	HRESULT hr = S_OK;

	m_hCloseEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
	if (m_hCloseEvent == NULL)
	{
		hr = HRESULT_FROM_WIN32(GetLastError());
		if (FAILED(hr))
		{
			return hr;
		}
	}

	hr = MFStartup(MF_VERSION, MFSTARTUP_FULL);
	LOG_IF_FAILED(L"MFStartup", hr);

	return hr;
}

mf_player::mf_player(HWND hVideo, HWND hEvent, HRESULT &hr) :
	m_nRefCount(0),
	m_pSession(NULL),
	m_pSource(NULL),
	m_pVideoDisplay(NULL),
	m_hwndVideo(hVideo),
	m_hwndEvent(hEvent),
	m_state(Ready),
	m_hCloseEvent(NULL)
{
}

mf_player::~mf_player()
{
	match_assert(THIS_FILE, 121, m_pSession == NULL);
}

HRESULT mf_player::GetParameters(DWORD *flags, DWORD *queue)
{
	return E_NOTIMPL;
}

ULONG mf_player::AddRef()
{
	return InterlockedIncrement(&m_nRefCount);
}

ULONG mf_player::Release()
{
	ULONG uCount = InterlockedDecrement(&m_nRefCount);

	if (uCount == 0)
	{
		delete this;
	}

	return uCount;
}

HRESULT mf_player::QueryInterface(REFIID iid, void **ppv)
{
	if (!ppv)
	{
		return E_POINTER;
	}

	if (IsEqualGUID(iid, IID_IUnknown))
	{
		*ppv = static_cast<IUnknown *>(this);
	}
	else if (IsEqualGUID(iid, IID_IMFAsyncCallback))
	{
		*ppv = static_cast<IMFAsyncCallback *>(this);
	}
	else
	{
		return E_NOINTERFACE;
	}

	AddRef();

	return S_OK;
}

HRESULT mf_player::OpenURL(WCHAR const *sURL)
{
	TRACE((L"mf_player::OpenURL"));
	TRACE((L"URL = %s", sURL));

	HRESULT hr = S_OK;
	IMFTopology *pTopology = NULL;

	hr = CreateSession();
	if (FAILED(hr))
	{
		goto done;
	}

	hr = CreateMediaSource(sURL);
	if (FAILED(hr))
	{
		goto done;
	}

	hr = CreateTopologyFromSource(&pTopology);
	if (FAILED(hr))
	{
		goto done;
	}

	hr = m_pSession->SetTopology(0, pTopology);
	CHECK_HR(hr, L"IMFMediaSession::SetTopology");

done:
	if (SUCCEEDED(hr))
	{
		/* The topology is resolved while we go on: the session tells when it is ready. */
		m_state = OpenPending;
	}
	else
	{
		NotifyError(hr);
		m_state = Ready;
	}

	SAFE_RELEASE(pTopology);

	return hr;
}

HRESULT mf_player::Play()
{
	TRACE((L"mf_player::Play"));

	if (m_pSession == NULL || m_pSource == NULL)
	{
		return E_UNEXPECTED;
	}

	HRESULT hr = StartPlayback();

	if (SUCCEEDED(hr))
	{
		m_state = StartPending;
	}
	else
	{
		NotifyError(hr);
	}

	return hr;
}

HRESULT mf_player::Pause()
{
	TRACE((L"mf_player::Pause"));

	if (m_state != Started)
	{
		return E_FAIL;
	}

	if (m_pSession == NULL || m_pSource == NULL)
	{
		return E_UNEXPECTED;
	}

	HRESULT hr = m_pSession->Pause();
	LOG_IF_FAILED(L"IMFMediaSession::Pause", hr);

	if (SUCCEEDED(hr))
	{
		m_state = PausePending;
	}
	else
	{
		NotifyError(hr);
	}

	return hr;
}

HRESULT mf_player::ShutDown()
{
	TRACE((L"mf_player::ShutDown"));

	HRESULT hr = CloseSession();

	MFShutdown();
	CloseHandle(m_hCloseEvent);

	return hr;
}

HRESULT mf_player::Repaint()
{
	HRESULT hr = S_OK;

	if (m_pVideoDisplay)
	{
		hr = m_pVideoDisplay->RepaintVideo();
	}

	return hr;
}

HRESULT mf_player::ResizeVideo(WORD width, WORD height)
{
	HRESULT hr = S_OK;

	if (m_pVideoDisplay)
	{
		MFVideoNormalizedRect nRect = { 0.0f, 0.0f, 1.0f, 1.0f };
		RECT rcDest = { 0, 0, width, height };

		hr = m_pVideoDisplay->SetVideoPosition(&nRect, &rcDest);
	}

	return hr;
}

HRESULT mf_player::Invoke(IMFAsyncResult *pResult)
{
	HRESULT hr = S_OK;
	IMFMediaEvent *pEvent = NULL;
	MediaEventType meType = MEUnknown;
	HRESULT hrStatus = S_OK;
	MF_TOPOSTATUS TopoStatus = MF_TOPOSTATUS_INVALID;

	if (m_pSession == NULL)
	{
		return S_OK;
	}

	hr = m_pSession->EndGetEvent(pResult, &pEvent);
	CHECK_HR(hr, L"IMediaEventGenerator::EndGetEvent");

	hr = pEvent->GetType(&meType);
	CHECK_HR(hr, L"IMFMediaEvent::GetType");

	hr = pEvent->GetStatus(&hrStatus);
	CHECK_HR(hr, L"IMFMediaEvent::GetStatus");

	TRACE((L"Media event: %s", EventName(meType)));

	if (SUCCEEDED(hrStatus))
	{
		switch (meType)
		{
		case MESessionTopologyStatus:
			hr = pEvent->GetUINT32(MF_EVENT_TOPOLOGY_STATUS, (UINT32 *)&TopoStatus);
			if (SUCCEEDED(hr))
			{
				switch (TopoStatus)
				{
				case MF_TOPOSTATUS_READY:
					hr = OnTopologyReady(pEvent);
					break;
				}
			}
			break;

		case MESessionStarted:
			hr = OnSessionStarted(pEvent);
			break;

		case MESessionPaused:
			hr = OnSessionPaused(pEvent);
			break;

		case MESessionClosed:
			hr = OnSessionClosed(pEvent);
			break;

		case MEEndOfPresentation:
			hr = OnPresentationEnded(pEvent);
			break;
		}
	}
	else
	{
		NotifyError(hrStatus);
	}

done:
	/* no event comes after this one */
	if (meType != MESessionClosed)
	{
		hr = m_pSession->BeginGetEvent(this, NULL);
		LOG_IF_FAILED(L"IMFMediaSession::BeginGetEvent", hr);
	}

	SAFE_RELEASE(pEvent);

	return hr;
}

HRESULT mf_player::OnTopologyReady(IMFMediaEvent *pEvent)
{
	TRACE((L"mf_player::OnTopologyReady"));

	/* fails when there is no video, only sound */
	MFGetService(m_pSession, MR_VIDEO_RENDER_SERVICE, __uuidof(IMFVideoDisplayControl), (void **)&m_pVideoDisplay);

	m_state = OpenComplete;

	return S_OK;
}

HRESULT mf_player::OnSessionStarted(IMFMediaEvent *pEvent)
{
	TRACE((L"mf_player::OnSessionStarted"));

	m_state = Started;

	return S_OK;
}

HRESULT mf_player::OnSessionPaused(IMFMediaEvent *pEvent)
{
	TRACE((L"mf_player::OnSessionPaused"));

	m_state = Paused;

	return S_OK;
}

HRESULT mf_player::OnSessionClosed(IMFMediaEvent *pEvent)
{
	TRACE((L"mf_player::OnSessionClosed"));

	SetEvent(m_hCloseEvent);

	return S_OK;
}

HRESULT mf_player::OnPresentationEnded(IMFMediaEvent *pEvent)
{
	TRACE((L"mf_player::OnPresentationEnded"));

	m_state = Ready;

	return S_OK;
}

HRESULT mf_player::CreateSession()
{
	HRESULT hr = CloseSession();
	if (FAILED(hr))
	{
		goto done;
	}

	hr = MFCreateMediaSession(NULL, &m_pSession);
	if (m_pSession == NULL)
	{
		hr = E_FAIL;
	}
	CHECK_HR(hr, L"MFCreateMediaSession");

	hr = m_pSession->BeginGetEvent(this, NULL);

done:
	return hr;
}

HRESULT mf_player::CloseSession()
{
	HRESULT hr = S_OK;

	SAFE_RELEASE(m_pVideoDisplay);

	if (m_pSession)
	{
		hr = m_pSession->Close();
		LOG_IF_FAILED(L"IMFMediaSession::Close", hr);

		if (SUCCEEDED(hr))
		{
			DWORD dwWaitResult = WaitForSingleObject(m_hCloseEvent, 5000);

			if (dwWaitResult == WAIT_TIMEOUT)
			{
				TRACE((L"WaitForSingleObject timed out!"));
			}
		}
	}

	if (m_pSource)
	{
		m_pSource->Shutdown();
	}

	if (m_pSession)
	{
		m_pSession->Shutdown();
	}

	SAFE_RELEASE(m_pSource);
	SAFE_RELEASE(m_pSession);

	return hr;
}

HRESULT mf_player::StartPlayback()
{
	TRACE((L"mf_player::StartPlayback"));

	match_assert(THIS_FILE, 702, m_pSession != NULL);

	HRESULT hr = S_OK;
	PROPVARIANT varStart;

	PropVariantInit(&varStart);
	varStart.vt = VT_EMPTY;

	hr = m_pSession->Start(&GUID_NULL, &varStart);
	LOG_IF_FAILED(L"IMFMediaSession::Start", hr);

	PropVariantClear(&varStart);

	return hr;
}

HRESULT mf_player::CreateMediaSource(WCHAR const *sURL)
{
	TRACE((L"mf_player::CreateMediaSource"));

	HRESULT hr = S_OK;
	IMFSourceResolver *pSourceResolver = NULL;
	IUnknown *pSource = NULL;

	hr = MFCreateSourceResolver(&pSourceResolver);
	CHECK_HR(hr, L"MFCreateSourceResolver");

	{
		MF_OBJECT_TYPE ObjectType = MF_OBJECT_INVALID;

		hr = pSourceResolver->CreateObjectFromURL(sURL, MF_RESOLUTION_MEDIASOURCE, NULL, &ObjectType, &pSource);
		CHECK_HR(hr, L"IMFSourceResolver::CreateObjectFromURL");
	}

	hr = pSource->QueryInterface(__uuidof(IMFMediaSource), (void **)&m_pSource);

done:
	SAFE_RELEASE(pSourceResolver);
	SAFE_RELEASE(pSource);

	return hr;
}

HRESULT mf_player::CreateTopologyFromSource(IMFTopology **ppTopology)
{
	TRACE((L"mf_player::CreateTopologyFromSource"));

	match_assert(THIS_FILE, 786, m_pSession != NULL);
	match_assert(THIS_FILE, 787, m_pSource != NULL);

	HRESULT hr = S_OK;
	IMFTopology *pTopology = NULL;
	IMFPresentationDescriptor *pSourcePD = NULL;
	DWORD cSourceStreams = 0;

	hr = MFCreateTopology(&pTopology);
	LOG_IF_FAILED(L"MFCreateTopology", hr);

	if (SUCCEEDED(hr))
	{
		hr = m_pSource->CreatePresentationDescriptor(&pSourcePD);
		LOG_IF_FAILED(L"IMFMediaSource::CreatePresentationDescriptor", hr);
	}

	if (SUCCEEDED(hr))
	{
		hr = pSourcePD->GetStreamDescriptorCount(&cSourceStreams);
		LOG_IF_FAILED(L"IMFPresentationDescriptor::GetStreamDescriptorCount", hr);
	}

	TRACE((L"Stream count: %d", cSourceStreams));

	if (SUCCEEDED(hr))
	{
		for (DWORD i = 0; i < cSourceStreams; i++)
		{
			hr = AddBranchToPartialTopology(pTopology, pSourcePD, i);
			if (FAILED(hr))
			{
				break;
			}
		}
	}

	if (SUCCEEDED(hr))
	{
		*ppTopology = pTopology;
		(*ppTopology)->AddRef();
	}

	SAFE_RELEASE(pTopology);
	SAFE_RELEASE(pSourcePD);

	return hr;
}

HRESULT mf_player::AddBranchToPartialTopology(IMFTopology *pTopology, IMFPresentationDescriptor *pSourcePD, DWORD iStream)
{
	TRACE((L"mf_player::AddBranchToPartialTopology"));

	match_assert(THIS_FILE, 867, pTopology != NULL);

	IMFStreamDescriptor *pSourceSD = NULL;
	IMFTopologyNode *pSourceNode = NULL;
	IMFTopologyNode *pOutputNode = NULL;
	BOOL fSelected = FALSE;
	HRESULT hr = S_OK;

	hr = pSourcePD->GetStreamDescriptorByIndex(iStream, &fSelected, &pSourceSD);
	CHECK_HR(hr, L"IMFPresentationDescriptor::GetStreamDescriptorByIndex");

	if (fSelected)
	{
		hr = CreateSourceStreamNode(pSourcePD, pSourceSD, &pSourceNode);
		if (FAILED(hr))
		{
			goto done;
		}

		hr = CreateOutputNode(pSourceSD, &pOutputNode);
		if (FAILED(hr))
		{
			goto done;
		}

		hr = pTopology->AddNode(pSourceNode);
		CHECK_HR(hr, L"IMFTopology::AddNode");

		hr = pTopology->AddNode(pOutputNode);
		CHECK_HR(hr, L"IMFTopology::AddNode");

		hr = pSourceNode->ConnectOutput(0, pOutputNode, 0);
		CHECK_HR(hr, L"IMFTopologyNode::ConnectOutput");
	}

done:
	SAFE_RELEASE(pSourceSD);
	SAFE_RELEASE(pSourceNode);
	SAFE_RELEASE(pOutputNode);

	return hr;
}

HRESULT mf_player::CreateSourceStreamNode(IMFPresentationDescriptor *pSourcePD, IMFStreamDescriptor *pSourceSD, IMFTopologyNode **ppNode)
{
	match_assert(THIS_FILE, 945, m_pSource != NULL);

	IMFTopologyNode *pNode = NULL;
	HRESULT hr = S_OK;

	hr = MFCreateTopologyNode(MF_TOPOLOGY_SOURCESTREAM_NODE, &pNode);
	CHECK_HR(hr, L"MFCreateTopologyNode");

	hr = pNode->SetUnknown(MF_TOPONODE_SOURCE, m_pSource);
	if (FAILED(hr))
	{
		goto done;
	}

	hr = pNode->SetUnknown(MF_TOPONODE_PRESENTATION_DESCRIPTOR, pSourcePD);
	if (FAILED(hr))
	{
		goto done;
	}

	hr = pNode->SetUnknown(MF_TOPONODE_STREAM_DESCRIPTOR, pSourceSD);
	if (FAILED(hr))
	{
		goto done;
	}

	*ppNode = pNode;
	(*ppNode)->AddRef();

done:
	SAFE_RELEASE(pNode);

	return hr;
}

HRESULT mf_player::CreateOutputNode(IMFStreamDescriptor *pSourceSD, IMFTopologyNode **ppNode)
{
	IMFTopologyNode *pNode = NULL;
	IMFMediaTypeHandler *pHandler = NULL;
	IMFActivate *pRendererActivate = NULL;
	GUID guidMajorType = GUID_NULL;
	HRESULT hr = S_OK;
	DWORD streamID = 0;

	/* only for the messages */
	pSourceSD->GetStreamIdentifier(&streamID);

	hr = pSourceSD->GetMediaTypeHandler(&pHandler);
	CHECK_HR(hr, L"IMFStreamDescriptor::GetMediaTypeHandler");

	hr = pHandler->GetMajorType(&guidMajorType);
	CHECK_HR(hr, L"IMFMediaTypeHandler::GetMajorType");

	hr = MFCreateTopologyNode(MF_TOPOLOGY_OUTPUT_NODE, &pNode);
	CHECK_HR(hr, L"MFCreateTopologyNode");

	if (IsEqualGUID(MFMediaType_Audio, guidMajorType))
	{
		TRACE((L"Stream %d: audio stream", streamID));
		hr = MFCreateAudioRendererActivate(&pRendererActivate);
		CHECK_HR(hr, L"MFCreateAudioRendererActivate");
	}
	else if (IsEqualGUID(MFMediaType_Video, guidMajorType))
	{
		TRACE((L"Stream %d: video stream", streamID));
		hr = MFCreateVideoRendererActivate(m_hwndVideo, &pRendererActivate);
		CHECK_HR(hr, L"MFCreateVideoRendererActivate");
	}
	else
	{
		TRACE((L"Stream %d: Unknown format", streamID));
		hr = E_FAIL;
	}

	if (FAILED(hr))
	{
		goto done;
	}

	hr = pNode->SetObject(pRendererActivate);
	CHECK_HR(hr, L"IMFTopologyNode::SetObject");

	*ppNode = pNode;
	(*ppNode)->AddRef();

done:
	SAFE_RELEASE(pNode);
	SAFE_RELEASE(pHandler);
	SAFE_RELEASE(pRendererActivate);

	return hr;
}

/* ---------- private code */

#define EVENT_NAME(event) case event: return L ## #event

LPCWSTR EventName(MediaEventType meType)
{
	switch (meType)
	{
	EVENT_NAME(MEError);
	EVENT_NAME(MEExtendedType);
	EVENT_NAME(MESessionTopologySet);
	EVENT_NAME(MESessionTopologiesCleared);
	EVENT_NAME(MESessionStarted);
	EVENT_NAME(MESessionPaused);
	EVENT_NAME(MESessionStopped);
	EVENT_NAME(MESessionClosed);
	EVENT_NAME(MESessionEnded);
	EVENT_NAME(MESessionRateChanged);
	EVENT_NAME(MESessionScrubSampleComplete);
	EVENT_NAME(MESessionCapabilitiesChanged);
	EVENT_NAME(MESessionTopologyStatus);
	EVENT_NAME(MESessionNotifyPresentationTime);
	EVENT_NAME(MENewPresentation);
	EVENT_NAME(MELicenseAcquisitionStart);
	EVENT_NAME(MELicenseAcquisitionCompleted);
	EVENT_NAME(MEIndividualizationStart);
	EVENT_NAME(MEIndividualizationCompleted);
	EVENT_NAME(MEEnablerProgress);
	EVENT_NAME(MEEnablerCompleted);
	EVENT_NAME(MEPolicyError);
	EVENT_NAME(MEPolicyReport);
	EVENT_NAME(MEBufferingStarted);
	EVENT_NAME(MEBufferingStopped);
	EVENT_NAME(MEConnectStart);
	EVENT_NAME(MEConnectEnd);
	EVENT_NAME(MEReconnectStart);
	EVENT_NAME(MEReconnectEnd);
	EVENT_NAME(MEAudioSessionNameChanged);
	EVENT_NAME(MEAudioSessionVolumeChanged);
	EVENT_NAME(MEAudioSessionDeviceRemoved);
	EVENT_NAME(MEAudioSessionServerShutdown);
	EVENT_NAME(MEAudioSessionGroupingParamChanged);
	EVENT_NAME(MEAudioSessionIconChanged);
	EVENT_NAME(MEPolicyChanged);
	EVENT_NAME(MEContentProtectionMessage);
	EVENT_NAME(MEPolicySet);
	default:
		return L"Unknown event type";
	}
}

#ifndef TAG_BUILD
/* Nobody calls these in the game; the names are ours. */
long __stdcall mf_player_unused0(long)
{
	return 0;
}
#endif
