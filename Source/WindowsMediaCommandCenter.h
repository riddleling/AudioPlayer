/*
  ==============================================================================

    WindowsMediaCommandCenter.h
    Created: 7 Dec 2025 12:59:28am
    Author:  Riddle Ling

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#if JUCE_WINDOWS

#include <functional>
#include <windows.h>

// C++/WinRT
#include <winrt/base.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Media.Playback.h>
#include <winrt/Windows.Media.Core.h>
#include <winrt/Windows.Foundation.h>

// Win32 interop
#include <systemmediatransportcontrolsinterop.h>

class WindowsMediaCommandCenter
{
public:
    struct Callbacks
    {
        std::function<void()> onPlay;
        std::function<void()> onPause;
        std::function<void()> onTogglePlayPause;
        std::function<void()> onNext;
        std::function<void()> onPrevious;
    };

    WindowsMediaCommandCenter();
    ~WindowsMediaCommandCenter();

    /** 用主視窗 HWND + callbacks 初始化 SMTC
        - hwnd 必須是 top-level window（可以從 JUCE peer 拿）
        - 可重複呼叫，後面的會覆蓋前一次設定
    */
    void initialise (HWND hwnd, const Callbacks& callbacks);

    /** 解除註冊 SMTC（析構時也會自動呼叫一次） */
    void shutdown();

    /** 更新播放狀態（Playing / Paused） */
    void setIsPlaying (bool isPlaying);

    /** 更新時間軸（目前位置 / 總長度，單位：秒） */
    void setTimeline (double positionSeconds, double durationSeconds);

    /** 更新現在播放的資訊（標題 / 演出者 / 專輯） */
    void setNowPlaying (const juce::String& title,
                        const juce::String& artist,
                        const juce::String& album);
    
    /** 當播放列表變成空的時候，清除 SMTC 顯示狀態 */
    void resetNowPlaying();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

#endif // JUCE_WINDOWS
