#pragma once

namespace StoryTrailSettings
{
    constexpr float MarkerSpacingPixels = 64.f;
    constexpr float LookAheadPixels = 80.f;
    constexpr float RejoinDistance = 6.f, DestinationDistance = 4.f;
    constexpr float BypassWidth = 12.f, PlacementSearchRadius = 12.f;
    constexpr float LongJourneyDistance = 16.f, RefreshSeconds = 3.f;
    constexpr int LandmarkEvery = 8, BaggageEvery = 24;
    constexpr int StopsPerLeg = 2, StopPathAttempts = 5;
    constexpr float StopVisitRange = 5.f, StopMinimumJourney = 24.f, StopExtraDistance = 150.f;
}
