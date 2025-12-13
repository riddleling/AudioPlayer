/*
  ==============================================================================

    MacRemoteCommandCenter.h
    Created: 5 Dec 2025 8:32:42pm
    Author:  Riddle Ling

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>


#if JUCE_MAC

#include <functional>


void juceNowPlayingSetTrackInfo (const juce::String& title,
                                 const juce::String& artist,
                                 double durationSeconds);

void juceNowPlayingUpdatePlayback (double positionSeconds,
                                   bool isPlaying);

void juceNowPlayingReset();


class MacRemoteCommandCenter
{
public:
    MacRemoteCommandCenter();
    ~MacRemoteCommandCenter();

    void start();   // 啟用 MPRemoteCommandCenter
    void stop();    // 停用（通常在解構時呼叫）

    // 外面（MainComponent）掛上來的 callback
    std::function<void()> onPlay;
    std::function<void()> onPause;
    std::function<void()> onTogglePlayPause;
    std::function<void()> onNext;
    std::function<void()> onPrev;

private:
    struct Impl;
    Impl* impl = nullptr;
};

#endif // JUCE_MAC

