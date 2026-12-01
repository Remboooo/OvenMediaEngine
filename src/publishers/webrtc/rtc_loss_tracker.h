//==============================================================================
//
//  OvenMediaEngine
//
//  Copyright (c) 2026 OvenMediaLabs. All rights reserved.
//
//==============================================================================
#pragma once

#include <cstdint>
#include <deque>

// Video packet loss as the bandwidth estimator reads it, per frame of transport-wide feedback.
//
// GetSmoothedLoss(): an EMA of the per-frame loss ratio that starts at 0 (a clean path) and stays there until a
// packet is lost. It used to take a frame's whole ratio as its first value whenever it was exactly 0.0, which it
// is from the session start and every rung switch until something is lost: on a clean LAN the first stray lost
// packet then read as that frame's ratio (one of 9 packets: 11%), over the immediate-downgrade threshold, so
// the viewer was switched down for one packet, and back up once the path looked clean again.
//
// GetRecentLostPackets(): packets lost in the frames of the last kWindowMs. The immediate downgrade on heavy
// loss requires at least kMinLostForImmediate of them: one lost packet in a small frame is not heavy loss.
class RtcLossTracker
{
public:
	static constexpr double kAlpha = 0.8;
	static constexpr int64_t kWindowMs = 1000;
	static constexpr int kMinLostForImmediate = 2;

	void Reset()
	{
		_ema = 0.0;
		_window.clear();
		_window_lost = 0;
	}

	// One frame's feedback: lost of total video packets, sent at now_ms. Returns the smoothed loss.
	double Update(int lost, int total, int64_t now_ms)
	{
		if (total <= 0)
		{
			return _ema;
		}

		const double current = static_cast<double>(lost) / static_cast<double>(total);
		_ema = (kAlpha * _ema) + ((1.0 - kAlpha) * current);

		_window.push_back({now_ms, lost});
		_window_lost += lost;
		while (_window.empty() == false && now_ms - _window.front().ms > kWindowMs)
		{
			_window_lost -= _window.front().lost;
			_window.pop_front();
		}

		return _ema;
	}

	double GetSmoothedLoss() const
	{
		return _ema;
	}

	int GetRecentLostPackets() const
	{
		return _window_lost;
	}

	// Heavy loss that should downgrade at once, without waiting for over-use to persist
	bool IsHeavy(double threshold) const
	{
		return _ema > threshold && _window_lost >= kMinLostForImmediate;
	}

private:
	struct Entry
	{
		int64_t ms;
		int lost;
	};

	double _ema = 0.0;
	std::deque<Entry> _window;
	int _window_lost = 0;
};
