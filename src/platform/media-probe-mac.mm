// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 YearNorth
#include "platform/media-probe.hpp"

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>

namespace cueplayer::probe {

qint64 durationMs(const QString &path)
{
	@autoreleasepool {
		NSURL *url = [NSURL fileURLWithPath:path.toNSString()];
		if (!url)
			return -1;
		AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url
							options:@{AVURLAssetPreferPreciseDurationAndTimingKey: @YES}];
		if (!asset)
			return -1;
		// Loaded synchronously: this runs on a worker thread.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
		const CMTime length = asset.duration;
#pragma clang diagnostic pop
		if (!CMTIME_IS_NUMERIC(length) || length.value <= 0)
			return -1;
		return qint64(CMTimeGetSeconds(length) * 1000.0 + 0.5);
	}
}

} // namespace cueplayer::probe
