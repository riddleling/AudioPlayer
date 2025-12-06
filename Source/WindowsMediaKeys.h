/*
  ==============================================================================

    WindowsMediaKeys.h
    Created: 6 Dec 2025 12:57:44pm
    Author:  Riddle Ling

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#if JUCE_WINDOWS

#include <functional>
#include <windows.h>

class WindowsMediaKeys
{
public:
    static WindowsMediaKeys& getInstance()
    {
        static WindowsMediaKeys instance;
        return instance;
    }

    void setCallbacks (std::function<void()> onPlayPauseFn,
                       std::function<void()> onNextFn,
                       std::function<void()> onPrevFn)
    {
        onPlayPause = std::move (onPlayPauseFn);
        onNext      = std::move (onNextFn);
        onPrev      = std::move (onPrevFn);
    }

    void install();
    void uninstall();

private:
    WindowsMediaKeys() = default;
    ~WindowsMediaKeys() = default;

    WindowsMediaKeys (const WindowsMediaKeys&) = delete;
    WindowsMediaKeys& operator= (const WindowsMediaKeys&) = delete;

    static LRESULT CALLBACK lowLevelKeyboardProc (int nCode, WPARAM wParam, LPARAM lParam);

    HHOOK hook = nullptr;

    static WindowsMediaKeys* self;

    std::function<void()> onPlayPause;
    std::function<void()> onNext;
    std::function<void()> onPrev;
};

#endif // JUCE_WINDOWS

