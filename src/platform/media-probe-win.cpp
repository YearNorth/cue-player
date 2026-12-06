// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "platform/media-probe.hpp"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>

namespace cueplayer::probe {

qint64 durationMs(const QString &path)
{
	// COM and Media Foundation for this thread and this call only.
	const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) {
		if (SUCCEEDED(com))
			CoUninitialize();
		return -1;
	}
	qint64 result = -1;
	IMFSourceReader *reader = nullptr;
	if (SUCCEEDED(MFCreateSourceReaderFromURL(reinterpret_cast<LPCWSTR>(path.utf16()), nullptr, &reader))) {
		PROPVARIANT value;
		PropVariantInit(&value);
		if (SUCCEEDED(reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &value))) {
			ULONGLONG units = 0; // 100 ns.
			if (SUCCEEDED(PropVariantToUInt64(value, &units)) && units > 0)
				result = qint64(units / 10000);
		}
		PropVariantClear(&value);
		reader->Release();
	}
	MFShutdown();
	if (SUCCEEDED(com))
		CoUninitialize();
	return result;
}

} // namespace cueplayer::probe
