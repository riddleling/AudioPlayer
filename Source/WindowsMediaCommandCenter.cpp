/*
  ==============================================================================

    WindowsMediaCommandCenter.cpp
    Created: 7 Dec 2025 12:59:28am
    Author:  Riddle Ling

  ==============================================================================
*/

#include "WindowsMediaCommandCenter.h"

#if JUCE_WINDOWS

#include <roapi.h> // 如果你已經在別處 init_apartment，也可以拿掉

using namespace winrt;
using namespace Windows::Media;
using namespace Windows::Media::Playback;
using namespace Windows::Foundation;

struct WindowsMediaCommandCenter::Impl
{
    Callbacks callbacks;

    SystemMediaTransportControls smtc { nullptr };
    winrt::event_token buttonToken {};
    bool initialised = false;

    Impl()
    {
        // 嘗試初始化 WinRT apartment（如果已經初始化會丟例外，所以 try/catch 忽略）
        try
        {
            winrt::init_apartment (apartment_type::single_threaded);
        }
        catch (...)
        {
        }
    }

    ~Impl()
    {
        shutdown();
        // 一般不需要特別呼叫 uninit_apartment()，讓整個程式結束時處理即可
    }

    void initialise (HWND hwnd, const Callbacks& cb)
    {
        callbacks = cb;

        if (hwnd == nullptr)
            return;

        if (! initialised || ! smtc)
        {
            // 透過 C++/WinRT 取得 interop factory
            winrt::com_ptr<ISystemMediaTransportControlsInterop> interop =
                winrt::get_activation_factory<SystemMediaTransportControls,
                                              ISystemMediaTransportControlsInterop>();

            SystemMediaTransportControls smtcLocal { nullptr };

            // GetForWindow: 把 Win32 HWND 綁到 SMTC 實例
            winrt::check_hresult (
                interop->GetForWindow (hwnd,
                                       winrt::guid_of<SystemMediaTransportControls>(),
                                       winrt::put_abi (smtcLocal)));

            smtc = smtcLocal;

            // 啟用 SMTC + 按鈕
            smtc.IsEnabled (true);
            smtc.IsPlayEnabled (true);
            smtc.IsPauseEnabled (true);
            smtc.IsPlayPauseToggleEnabled (true);
            smtc.IsNextEnabled (callbacks.onNext != nullptr);
            smtc.IsPreviousEnabled (callbacks.onPrevious != nullptr);

            // 訂閱 ButtonPressed 事件
            buttonToken = smtc.ButtonPressed ({ this, &Impl::onButtonPressed });

            initialised = true;
        }
        else
        {
            // 已 initialised，只更新哪些按鈕啟用
            smtc.IsNextEnabled (callbacks.onNext != nullptr);
            smtc.IsPreviousEnabled (callbacks.onPrevious != nullptr);
        }
    }

    void shutdown()
    {
        if (! initialised)
            return;

        if (smtc != nullptr)
        {
            // 取消事件訂閱
            smtc.ButtonPressed (buttonToken);
            smtc.IsEnabled (false);
            smtc = nullptr;
        }

        initialised = false;
    }

    void onButtonPressed (SystemMediaTransportControls const&,
                          SystemMediaTransportControlsButtonPressedEventArgs const& args)
    {
        auto button = args.Button();

        auto postToMessageThread = [] (const std::function<void()>& fn)
        {
            if (! fn)
                return;

            juce::MessageManager::callAsync ([fn] { fn(); });
        };

        switch (button)
        {
            case SystemMediaTransportControlsButton::Play:
                if (callbacks.onPlay)
                    postToMessageThread (callbacks.onPlay);
                else
                    postToMessageThread (callbacks.onTogglePlayPause);
                break;

            case SystemMediaTransportControlsButton::Pause:
                if (callbacks.onPause)
                    postToMessageThread (callbacks.onPause);
                else
                    postToMessageThread (callbacks.onTogglePlayPause);
                break;

            case SystemMediaTransportControlsButton::PlayPauseToggle:
                postToMessageThread (callbacks.onTogglePlayPause);
                break;

            case SystemMediaTransportControlsButton::Next:
                postToMessageThread (callbacks.onNext);
                break;

            case SystemMediaTransportControlsButton::Previous:
                postToMessageThread (callbacks.onPrevious);
                break;

            default:
                break;
        }
    }

    void setIsPlaying (bool isPlaying)
    {
        if (! initialised || ! smtc)
            return;

        smtc.PlaybackStatus (isPlaying
                             ? MediaPlaybackStatus::Playing
                             : MediaPlaybackStatus::Paused);
    }

    void setTimeline (double positionSeconds, double durationSeconds)
    {
        if (! initialised || ! smtc)
            return;

        SystemMediaTransportControlsTimelineProperties props;

        const auto secToTicks = [] (double sec) -> int64_t
        {
            // TimeSpan 單位為 100ns
            return static_cast<int64_t> (sec * 10'000'000.0);
        };

        TimeSpan start      { 0 };
        TimeSpan minSeek    { 0 };
        TimeSpan maxSeek    { secToTicks (std::max (durationSeconds, 0.0)) };
        TimeSpan position   { secToTicks (std::max (positionSeconds, 0.0)) };

        props.StartTime   (start);
        props.MinSeekTime (minSeek);
        props.MaxSeekTime (maxSeek);
        props.Position    (position);

        smtc.UpdateTimelineProperties (props);
    }

    void setNowPlaying (const juce::String& title,
                        const juce::String& artist,
                        const juce::String& album)
    {
        if (! initialised || ! smtc)
            return;

        auto updater = smtc.DisplayUpdater();
        updater.Type (MediaPlaybackType::Music);

        auto music = updater.MusicProperties();
        music.Title        (toH (title));
        music.Artist       (toH (artist));
        music.AlbumArtist  (toH (artist));
        music.AlbumTitle   (toH (album));

        // 之後如果要支援封面，可以在這裡設定 Thumbnail

        updater.Update();
    }

    static winrt::hstring toH (const juce::String& s)
    {
        return winrt::hstring { (const wchar_t*) s.toWideCharPointer() };
    }
};

// ============ 對外包裝 ============

WindowsMediaCommandCenter::WindowsMediaCommandCenter()
    : impl (std::make_unique<Impl>())
{
}

WindowsMediaCommandCenter::~WindowsMediaCommandCenter() = default;

void WindowsMediaCommandCenter::initialise (HWND hwnd, const Callbacks& callbacks)
{
    impl->initialise (hwnd, callbacks);
}

void WindowsMediaCommandCenter::shutdown()
{
    impl->shutdown();
}

void WindowsMediaCommandCenter::setIsPlaying (bool isPlaying)
{
    impl->setIsPlaying (isPlaying);
}

void WindowsMediaCommandCenter::setTimeline (double positionSeconds, double durationSeconds)
{
    impl->setTimeline (positionSeconds, durationSeconds);
}

void WindowsMediaCommandCenter::setNowPlaying (const juce::String& title,
                                               const juce::String& artist,
                                               const juce::String& album)
{
    impl->setNowPlaying (title, artist, album);
}

#endif // JUCE_WINDOWS
