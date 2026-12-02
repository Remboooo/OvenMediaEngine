//==============================================================================
//
//  OvenMediaEngine
//
//  Copyright (c) 2026 OvenMediaLabs. All rights reserved.
//
//==============================================================================
#include <base/info/media_track.h>
#include <base/info/track_stats.h>
#include <gtest/gtest.h>

#include "rtc_playlist.h"

namespace
{
	using cmn::MediaCodecId;
	using cmn::MediaType;

	std::shared_ptr<MediaTrack> MakeTrack(MediaType type, MediaCodecId codec, int32_t conf_bitrate)
	{
		auto track = std::make_shared<MediaTrack>();
		track->SetMediaType(type);
		track->SetCodecId(codec);
		if (conf_bitrate > 0)
		{
			track->SetBitrateByConfig(conf_bitrate);
		}
		track->LinkStats(std::make_shared<TrackStats>());  // as the mediarouter does
		return track;
	}
}  // namespace

// Production ladder: a bypassed 10 Mbps source (no configured bitrate) and a 6 Mbps transcode, both with
// opus. A quiet second measured the source at 4.1 Mbps, which made the transcode the "next higher" rendition:
// viewers with plenty of capacity were "upgraded" to it, and back once the source measured high again.
TEST(RtcAbrBitrate, BypassStaysAboveTheTranscodeThroughAQuietSecond)
{
	auto bypass_video = MakeTrack(MediaType::Video, MediaCodecId::H264, 0);
	auto transcode	  = MakeTrack(MediaType::Video, MediaCodecId::H264, 6000000);
	auto opus		  = MakeTrack(MediaType::Audio, MediaCodecId::Opus, 64000);
	auto stats		  = bypass_video->GetStats();
	ASSERT_NE(stats, nullptr);

	RtcPlaylist playlist("auto", "auto", MediaCodecId::H264, MediaCodecId::Opus);
	auto bypass = std::make_shared<RtcRendition>("Bypass+opus", bypass_video, opus);
	auto t1080	= std::make_shared<RtcRendition>("1080p", transcode, opus);
	playlist.AddRendition(bypass);
	playlist.AddRendition(t1080);

	for (auto bps : {10000000, 14200000, 9000000, 17000000, 8600000, 10500000})
	{
		stats->SetBitrateByMeasured(bps);
	}
	stats->SetBitrateByMeasured(4100000);  // the quiet second
	ASSERT_LT(bypass_video->GetBitrate(), 6000000);

	EXPECT_GT(bypass->GetBitrates(), t1080->GetBitrates());
	EXPECT_EQ(playlist.GetNextHigherBitrateRendition(t1080), bypass);
	EXPECT_EQ(playlist.GetNextHigherBitrateRendition(bypass), nullptr);
	EXPECT_EQ(playlist.GetNextLowerBitrateRendition(bypass), t1080);
}

// The leftover flapping after smoothing (harness A/B, 2026-12-02): the source's quiet scene, 40 s at 4.8 Mbps
// once OME drops the encoder's filler data, took the smoothed bitrate under the 6 Mbps transcode
TEST(RtcAbrBitrate, BypassStaysAboveTheTranscodeThroughAQuietScene)
{
	auto bypass_video = MakeTrack(MediaType::Video, MediaCodecId::H264, 0);
	auto transcode	  = MakeTrack(MediaType::Video, MediaCodecId::H264, 6000000);
	auto opus		  = MakeTrack(MediaType::Audio, MediaCodecId::Opus, 64000);
	auto stats		  = bypass_video->GetStats();
	ASSERT_NE(stats, nullptr);

	RtcPlaylist playlist("auto", "auto", MediaCodecId::H264, MediaCodecId::Opus);
	auto bypass = std::make_shared<RtcRendition>("Bypass+opus", bypass_video, opus);
	auto t1080	= std::make_shared<RtcRendition>("1080p", transcode, opus);
	playlist.AddRendition(bypass);
	playlist.AddRendition(t1080);

	for (int i = 0; i < 110; i++)
	{
		stats->SetBitrateByMeasured(10000000);
	}
	for (int i = 0; i < 40; i++)
	{
		stats->SetBitrateByMeasured(4800000);
		ASSERT_EQ(playlist.GetNextHigherBitrateRendition(t1080), bypass) << "after " << i + 1 << " quiet seconds";
	}
	ASSERT_LT(stats->GetBitrateSmoothed(), 6000000);
}

// A configured bitrate is used as it is
TEST(RtcAbrBitrate, ConfiguredBitrateWins)
{
	auto video = MakeTrack(MediaType::Video, MediaCodecId::H264, 2500000);
	video->GetStats()->SetBitrateByMeasured(9000000);
	EXPECT_EQ(RtcRendition::GetAbrBitrate(video), 2500000u);
}
