// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "platform/media-probe.hpp"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

namespace cueplayer::probe {

namespace {

// Media Foundation is loaded when first needed, not imported: Windows "N" editions have it only with
// the Media Feature Pack, and an import missing would keep OBS from loading the plugin at all.
// Without it the length comes from the deck once the cue is loaded.
struct MediaFoundation {
	using Startup = HRESULT(WINAPI *)(ULONG, DWORD);
	using Shutdown = HRESULT(WINAPI *)();
	using CreateReader = HRESULT(WINAPI *)(LPCWSTR, IMFAttributes *, IMFSourceReader **);
	Startup startup = nullptr;
	Shutdown shutdown = nullptr;
	CreateReader createReader = nullptr;

	MediaFoundation()
	{
		HMODULE plat = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
		HMODULE readwrite = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
		if (!plat || !readwrite)
			return;
		startup = reinterpret_cast<Startup>(GetProcAddress(plat, "MFStartup"));
		shutdown = reinterpret_cast<Shutdown>(GetProcAddress(plat, "MFShutdown"));
		createReader = reinterpret_cast<CreateReader>(GetProcAddress(readwrite, "MFCreateSourceReaderFromURL"));
	}
	bool ok() const { return startup && shutdown && createReader; }
};

const MediaFoundation &mediaFoundation()
{
	static const MediaFoundation mf; // Thread-safe, once.
	return mf;
}

} // namespace

qint64 durationMs(const QString &path)
{
	const MediaFoundation &mf = mediaFoundation();
	if (!mf.ok())
		return -1;
	// COM and Media Foundation for this thread and this call only.
	const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (FAILED(mf.startup(MF_VERSION, MFSTARTUP_LITE))) {
		if (SUCCEEDED(com))
			CoUninitialize();
		return -1;
	}
	qint64 result = -1;
	IMFSourceReader *reader = nullptr;
	if (SUCCEEDED(mf.createReader(reinterpret_cast<LPCWSTR>(path.utf16()), nullptr, &reader))) {
		PROPVARIANT value;
		PropVariantInit(&value);
		if (SUCCEEDED(reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &value)) &&
		    value.vt == VT_UI8 && value.uhVal.QuadPart > 0)
			result = qint64(value.uhVal.QuadPart / 10000); // 100 ns.
		PropVariantClear(&value);
		reader->Release();
	}
	mf.shutdown();
	if (SUCCEEDED(com))
		CoUninitialize();
	return result;
}

} // namespace cueplayer::probe
