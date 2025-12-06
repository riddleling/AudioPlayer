/*
  ==============================================================================

    WindowsMediaKeys.cpp
    Created: 6 Dec 2025 12:58:16pm
    Author:  Riddle Ling

  ==============================================================================
*/

#include "WindowsMediaKeys.h"

#if JUCE_WINDOWS

#include <juce_events/juce_events.h> // 為了 MessageManager::callAsync

WindowsMediaKeys* WindowsMediaKeys::self = nullptr;

void WindowsMediaKeys::install()
{
    if (hook != nullptr)
        return;

    self = this;

    hook = SetWindowsHookExW (WH_KEYBOARD_LL,
                              lowLevelKeyboardProc,
                              GetModuleHandleW (nullptr),
                              0);
}

void WindowsMediaKeys::uninstall()
{
    if (hook != nullptr)
    {
        UnhookWindowsHookEx (hook);
        hook = nullptr;
    }

    self = nullptr;
}

LRESULT CALLBACK WindowsMediaKeys::lowLevelKeyboardProc (int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && self != nullptr)
    {
        const auto* kb = reinterpret_cast<KBDLLHOOKSTRUCT*> (lParam);

        // 只在鍵「按下」時處理
        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)
        {
            switch (kb->vkCode)
            {
                case VK_MEDIA_PLAY_PAUSE:
                    if (self->onPlayPause)
                    {
                        juce::MessageManager::callAsync ([cb = self->onPlayPause] { cb(); });
                    }
                    break;

                case VK_MEDIA_NEXT_TRACK:
                    if (self->onNext)
                    {
                        juce::MessageManager::callAsync ([cb = self->onNext] { cb(); });
                    }
                    break;

                case VK_MEDIA_PREV_TRACK:
                    if (self->onPrev)
                    {
                        juce::MessageManager::callAsync ([cb = self->onPrev] { cb(); });
                    }
                    break;

                default:
                    break;
            }
        }
    }

    // 回傳給下一個 hook / 系統，讓別的程式也可以收到（不想讓別人收到就 return 1）
    return CallNextHookEx (self ? self->hook : nullptr, nCode, wParam, lParam);
}

#endif // JUCE_WINDOWS
