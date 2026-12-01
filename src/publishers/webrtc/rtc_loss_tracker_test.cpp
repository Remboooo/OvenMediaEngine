//==============================================================================
//
//  OvenMediaEngine
//
//  Copyright (c) 2026 OvenMediaLabs. All rights reserved.
//
//==============================================================================
#include "rtc_loss_tracker.h"

#include <gtest/gtest.h>

namespace
{
	constexpr double kHeavy = 0.1;			 // RtcBandwidthEstimator::kHeavyLossThreshold
	constexpr double kOverUse = 0.05;		 // RtcBandwidthEstimator::kOverUseLossThreshold
	constexpr int64_t kFrameMs = 16;		 // 60 fps

	// n clean frames of `packets` packets, from *ms on
	void CleanFrames(RtcLossTracker &t, int n, int packets, int64_t *ms)
	{
		for (int i = 0; i < n; i++)
		{
			t.Update(0, packets, *ms);
			*ms += kFrameMs;
		}
	}
}

// The production case: a clean LAN, then one lost packet in a 9-packet P-frame. It read as 11% (the EMA was
// seeded with the frame's ratio), over the immediate threshold: a down-switch for one stray packet.
TEST(RtcLossTracker, OneLostPacketOnACleanPathIsNotHeavy)
{
	RtcLossTracker t;
	int64_t ms = 0;
	CleanFrames(t, 600, 9, &ms);

	const double ema = t.Update(1, 9, ms);
	EXPECT_LT(ema, kOverUse);
	EXPECT_NEAR(ema, 0.2 / 9.0, 1e-9);
	EXPECT_FALSE(t.IsHeavy(kHeavy));
	EXPECT_EQ(t.GetRecentLostPackets(), 1);
}

// Right after a switch (Reset) the first frame is no seed either
TEST(RtcLossTracker, FirstFrameAfterResetDoesNotSeed)
{
	RtcLossTracker t;
	t.Update(3, 10, 0);
	t.Reset();
	EXPECT_EQ(t.GetRecentLostPackets(), 0);
	EXPECT_NEAR(t.Update(1, 2, 0), 0.1, 1e-9);	// 50% of a 2-packet frame
	EXPECT_FALSE(t.IsHeavy(kHeavy));
}

// A one-packet frame lost entirely pushes the EMA over 10%, but it is still one packet
TEST(RtcLossTracker, OneLostPacketIsNeverHeavy)
{
	RtcLossTracker t;
	EXPECT_GT(t.Update(1, 1, 0), kHeavy);
	EXPECT_FALSE(t.IsHeavy(kHeavy));
}

// Heavy loss still downgrades quickly: 30% of every 10-packet frame is heavy within a few frames (< 100 ms)
TEST(RtcLossTracker, SustainedHeavyLossIsHeavySoon)
{
	RtcLossTracker t;
	int64_t ms = 0;
	CleanFrames(t, 100, 10, &ms);
	int frames = 0;
	while (t.IsHeavy(kHeavy) == false && frames < 60)
	{
		t.Update(3, 10, ms);
		ms += kFrameMs;
		frames++;
	}
	EXPECT_TRUE(t.IsHeavy(kHeavy));
	EXPECT_LE(frames, 3);
}

// Sustained moderate loss still reaches the 5% over-use threshold (which then has to persist 500 ms)
TEST(RtcLossTracker, SustainedModerateLossReachesOverUse)
{
	RtcLossTracker t;
	int64_t ms = 0;
	for (int i = 0; i < 30; i++)
	{
		t.Update(1, 10, ms);
		ms += kFrameMs;
	}
	EXPECT_GT(t.GetSmoothedLoss(), kOverUse);
	EXPECT_LT(t.GetSmoothedLoss(), kHeavy);
}

// Lost packets leave the window after kWindowMs
TEST(RtcLossTracker, WindowForgetsOldLosses)
{
	RtcLossTracker t;
	t.Update(1, 9, 0);
	t.Update(1, 9, 500);
	EXPECT_EQ(t.GetRecentLostPackets(), 2);
	t.Update(0, 9, 1200);
	EXPECT_EQ(t.GetRecentLostPackets(), 1);
	t.Update(0, 9, 1600);
	EXPECT_EQ(t.GetRecentLostPackets(), 0);
}

// Frames without feedback change nothing
TEST(RtcLossTracker, EmptyFrameIsIgnored)
{
	RtcLossTracker t;
	t.Update(1, 4, 0);
	const double before = t.GetSmoothedLoss();
	EXPECT_EQ(t.Update(0, 0, 10), before);
	EXPECT_EQ(t.GetRecentLostPackets(), 1);
}
