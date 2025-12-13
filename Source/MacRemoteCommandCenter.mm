/*
  ==============================================================================

    MacRemoteCommandCenter.mm.cpp
    Created: 5 Dec 2025 8:37:57pm
    Author:  Riddle Ling

  ==============================================================================
*/

#include "MacRemoteCommandCenter.h"

#if JUCE_MAC

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>

// 把 Obj-C 具體實作藏在 Impl 裡
struct MacRemoteCommandCenter::Impl
{
    MPRemoteCommandCenter* center = nil;

    id playToken   = nil;
    id pauseToken  = nil;
    id toggleToken = nil;
    id nextToken   = nil;
    id prevToken   = nil;
};

MacRemoteCommandCenter::MacRemoteCommandCenter()
{
    impl = new Impl();
}

MacRemoteCommandCenter::~MacRemoteCommandCenter()
{
    stop();
    delete impl;
    impl = nullptr;
}

void MacRemoteCommandCenter::start()
{
    if (impl->center != nil)
        return;

    impl->center = [MPRemoteCommandCenter sharedCommandCenter];
    MacRemoteCommandCenter* selfCpp = this;

    // Play
    impl->center.playCommand.enabled = YES;
    impl->playToken =
        [impl->center.playCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent* event)
        {
            if (selfCpp->onPlay) selfCpp->onPlay();
            return MPRemoteCommandHandlerStatusSuccess;
        }];

    // Pause
    impl->center.pauseCommand.enabled = YES;
    impl->pauseToken =
        [impl->center.pauseCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent* event)
        {
            if (selfCpp->onPause) selfCpp->onPause();
            return MPRemoteCommandHandlerStatusSuccess;
        }];

    // Toggle Play/Pause（很多鍵盤送的是這個）
    impl->center.togglePlayPauseCommand.enabled = YES;
    impl->toggleToken =
        [impl->center.togglePlayPauseCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent* event)
        {
            if (selfCpp->onTogglePlayPause)
                selfCpp->onTogglePlayPause();
            else if (selfCpp->onPlay)
                selfCpp->onPlay(); // fallback
            return MPRemoteCommandHandlerStatusSuccess;
        }];

    // Next
    impl->center.nextTrackCommand.enabled = YES;
    impl->nextToken =
        [impl->center.nextTrackCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent* event)
        {
            if (selfCpp->onNext) selfCpp->onNext();
            return MPRemoteCommandHandlerStatusSuccess;
        }];

    // Previous
    impl->center.previousTrackCommand.enabled = YES;
    impl->prevToken =
        [impl->center.previousTrackCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent* event)
        {
            if (selfCpp->onPrev) selfCpp->onPrev();
            return MPRemoteCommandHandlerStatusSuccess;
        }];
}

void MacRemoteCommandCenter::stop()
{
    if (impl->center == nil)
        return;

    MPRemoteCommandCenter* c = impl->center;

    if (impl->playToken)   [c.playCommand removeTarget:nil];
    if (impl->pauseToken)  [c.pauseCommand removeTarget:nil];
    if (impl->toggleToken) [c.togglePlayPauseCommand removeTarget:nil];
    if (impl->nextToken)   [c.nextTrackCommand removeTarget:nil];
    if (impl->prevToken)   [c.previousTrackCommand removeTarget:nil];

    impl->center    = nil;
    impl->playToken = nil;
    impl->pauseToken = nil;
    impl->toggleToken = nil;
    impl->nextToken = nil;
    impl->prevToken = nil;
}


// 1) 換歌時：設定標題 / 長度 / 封面（只做一次）
void juceNowPlayingSetTrackInfo (const juce::String& title,
                                 const juce::String& artist,
                                 double durationSeconds)
{
    @autoreleasepool
    {
        MPNowPlayingInfoCenter* center = [MPNowPlayingInfoCenter defaultCenter];
        if (center == nil)
            return;

        NSMutableDictionary* info = [NSMutableDictionary dictionary];

        if (title.isNotEmpty())
            info[MPMediaItemPropertyTitle]
                = [NSString stringWithUTF8String: title.toRawUTF8()];

        if (artist.isNotEmpty())
            info[MPMediaItemPropertyArtist]
                = [NSString stringWithUTF8String: artist.toRawUTF8()];

        info[MPMediaItemPropertyPlaybackDuration] = @(durationSeconds);

        // === artwork：永遠用 App Icon，不讀任何檔案 ===
        NSImage* nsImage = [NSApp applicationIconImage];

        if (nsImage != nil)
        {
            MPMediaItemArtwork* artwork =
            [[[MPMediaItemArtwork alloc] initWithBoundsSize: nsImage.size
                                                            requestHandler:^NSImage* (CGSize size)
                             {
                                 return nsImage;
                             }] autorelease];

            info[MPMediaItemPropertyArtwork] = artwork;
        }

        // 初始狀態：位置 0、暫停
        info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = @(0.0);
        info[MPNowPlayingInfoPropertyPlaybackRate]        = @(0.0);

        center.nowPlayingInfo = info;
        center.playbackState  = MPNowPlayingPlaybackStatePaused;
    }
}

// 2) 播放過程：只更新時間 & 播放狀態（不碰封面）
void juceNowPlayingUpdatePlayback (double positionSeconds,
                                   bool isPlaying)
{
    @autoreleasepool
    {
        MPNowPlayingInfoCenter* center = [MPNowPlayingInfoCenter defaultCenter];
        if (center == nil)
            return;

        NSDictionary* current = center.nowPlayingInfo;
        if (current == nil)
            return;

        NSMutableDictionary* info = [[current mutableCopy] autorelease];
        if (info == nil)
            return;

        info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = @(positionSeconds);
        info[MPNowPlayingInfoPropertyPlaybackRate]        = isPlaying ? @(1.0) : @(0.0);

        center.nowPlayingInfo = info;
        center.playbackState  = isPlaying
            ? MPNowPlayingPlaybackStatePlaying
            : MPNowPlayingPlaybackStatePaused;
    }
}

void juceNowPlayingReset()
{
    @autoreleasepool
    {
        MPNowPlayingInfoCenter* center = [MPNowPlayingInfoCenter defaultCenter];
        if (center == nil)
            return;

        // 把現在播放資訊清空
        center.nowPlayingInfo = nil;
        center.playbackState  = MPNowPlayingPlaybackStateStopped;
    }
}

#endif // JUCE_MAC
