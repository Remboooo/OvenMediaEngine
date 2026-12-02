//==============================================================================
//
//  OvenMediaEngine
//
//  Copyright (c) 2026 OvenMediaLabs. All rights reserved.
//
//==============================================================================
#include <base/info/track_stats.h>
#include <gtest/gtest.h>

TEST(TrackStatsBitrateSmoothed, FirstMeasurementSeeds)
{
	TrackStats stats;
	EXPECT_EQ(stats.GetBitrateSmoothed(), 0);
	stats.SetBitrateByMeasured(10000000);
	EXPECT_EQ(stats.GetBitrateSmoothed(), 10000000);
}

// The production source: 10 Mbps on average, single seconds from 4 to 17 Mbps. The latest measurement dips
// under a 6 Mbps transcode; the smoothed one stays near 10.
TEST(TrackStatsBitrateSmoothed, BurstySourceStaysNearItsAverage)
{
	const int32_t seconds[] = {10000000, 14200000, 7600000, 8800000, 14000000, 4100000, 9000000, 17000000, 8600000,
							   6400000, 9000000, 4500000, 14300000, 14300000, 6000000, 7300000, 13000000, 4100000};
	TrackStats stats;
	int32_t min_measured = INT32_MAX;
	int32_t min_smoothed = INT32_MAX;
	for (int round = 0; round < 5; round++)
	{
		for (auto bps : seconds)
		{
			stats.SetBitrateByMeasured(bps);
			min_measured = std::min(min_measured, stats.GetBitrateByMeasured());
			min_smoothed = std::min(min_smoothed, stats.GetBitrateSmoothed());
		}
	}
	EXPECT_LT(min_measured, 6000000);
	EXPECT_GT(min_smoothed, 8000000);
}

// A real change of rate still shows within tens of seconds
TEST(TrackStatsBitrateSmoothed, FollowsARealChange)
{
	TrackStats stats;
	stats.SetBitrateByMeasured(10000000);
	for (int i = 0; i < 30; i++)
	{
		stats.SetBitrateByMeasured(3000000);
	}
	EXPECT_LT(stats.GetBitrateSmoothed(), 3400000);
}

// The recorded production source without its filler data: ~10 Mbps, then a 40 s quiet scene at ~4.8 Mbps.
// The smoothed bitrate falls under a 6 Mbps transcode there; the peak stays well above it.
TEST(TrackStatsBitratePeak, QuietSceneKeepsThePeak)
{
	TrackStats stats;
	for (int i = 0; i < 110; i++)
	{
		stats.SetBitrateByMeasured((i % 4 == 0) ? 14000000 : 9000000);
	}
	int32_t min_peak = INT32_MAX;
	for (int i = 0; i < 40; i++)
	{
		stats.SetBitrateByMeasured(4800000);
		min_peak = std::min(min_peak, stats.GetBitratePeak());
	}
	EXPECT_LT(stats.GetBitrateSmoothed(), 6000000);
	EXPECT_GT(min_peak, 9000000);
}

// A source that really drops for good is followed down: half-way after ~10 minutes
TEST(TrackStatsBitratePeak, DecaysWithAHalfLifeOfTenMinutes)
{
	TrackStats stats;
	for (int i = 0; i < 30; i++)
	{
		stats.SetBitrateByMeasured(10000000);
	}
	for (int i = 0; i < TrackStats::kBitratePeakHalfLifeWindows; i++)
	{
		stats.SetBitrateByMeasured(1000000);
	}
	EXPECT_NEAR(stats.GetBitratePeak(), 5000000, 100000);
	for (int i = 0; i < 3 * TrackStats::kBitratePeakHalfLifeWindows; i++)
	{
		stats.SetBitrateByMeasured(1000000);
	}
	EXPECT_LT(stats.GetBitratePeak(), 1700000);
}

// A rise shows at once (through the smoothing)
TEST(TrackStatsBitratePeak, RisesWithTheSmoothedBitrate)
{
	TrackStats stats;
	stats.SetBitrateByMeasured(2000000);
	for (int i = 0; i < 30; i++)
	{
		stats.SetBitrateByMeasured(8000000);
	}
	EXPECT_EQ(stats.GetBitratePeak(), stats.GetBitrateSmoothed());
	EXPECT_GT(stats.GetBitratePeak(), 7700000);	// 8 - 6 * 0.9^30 = 7.75 Mbps
}
