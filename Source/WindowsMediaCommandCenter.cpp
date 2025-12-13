/*
  ==============================================================================

    WindowsMediaCommandCenter.cpp
    Created: 7 Dec 2025 12:59:28am
    Author:  Riddle Ling

  ==============================================================================
*/

#include "WindowsMediaCommandCenter.h"

#if JUCE_WINDOWS

#include <algorithm> // for std::max

using namespace winrt;

// 幫 WinRT 命名空間取簡短別名，避免和別的 Windows* 名稱衝突
namespace wmf = winrt::Windows::Media;
namespace wf = winrt::Windows::Foundation;

struct WindowsMediaCommandCenter::Impl
{
    Callbacks callbacks;

    wmf::SystemMediaTransportControls smtc{ nullptr };
    winrt::event_token buttonToken{};
    bool initialised = false;

    Impl()
    {
        
    }

    ~Impl()
    {
        shutdown();
    }

    void initialise(HWND hwnd, const Callbacks& cb)
    {
        callbacks = cb;

        if (hwnd == nullptr)
            return;

        if (!initialised || !smtc)
        {
            // 透過 C++/WinRT 取得 interop factory
            winrt::com_ptr<ISystemMediaTransportControlsInterop> interop =
                winrt::get_activation_factory<wmf::SystemMediaTransportControls,
                ISystemMediaTransportControlsInterop>();

            wmf::SystemMediaTransportControls smtcLocal{ nullptr };

            // GetForWindow: 把 Win32 HWND 綁到 SMTC 實例
            winrt::check_hresult(
                interop->GetForWindow(hwnd,
                    winrt::guid_of<wmf::SystemMediaTransportControls>(),
                    winrt::put_abi(smtcLocal)));

            smtc = smtcLocal;

            // 啟用 SMTC + 按鈕（不再用 PlayPauseToggle，那個在舊 SDK 裡沒有）
            smtc.IsEnabled(true);
            smtc.IsPlayEnabled(true);
            smtc.IsPauseEnabled(true);
            smtc.IsNextEnabled(callbacks.onNext != nullptr);
            smtc.IsPreviousEnabled(callbacks.onPrevious != nullptr);

            // 訂閱 ButtonPressed 事件
            buttonToken = smtc.ButtonPressed({ this, &Impl::onButtonPressed });

            initialised = true;
        }
        else
        {
            // 已 initialised，只更新哪些按鈕啟用
            smtc.IsNextEnabled(callbacks.onNext != nullptr);
            smtc.IsPreviousEnabled(callbacks.onPrevious != nullptr);
        }
    }

    void shutdown()
    {
        if (!initialised)
            return;

        if (smtc != nullptr)
        {
            smtc.ButtonPressed(buttonToken);
            smtc.IsEnabled(false);
            smtc = nullptr;
        }

        initialised = false;
    }

    void onButtonPressed(wmf::SystemMediaTransportControls const&,
        wmf::SystemMediaTransportControlsButtonPressedEventArgs const& args)
    {
        auto button = args.Button();

        auto postToMessageThread = [](const std::function<void()>& fn)
            {
                if (!fn)
                    return;

                juce::MessageManager::callAsync([fn] { fn(); });
            };

        switch (button)
        {
        case wmf::SystemMediaTransportControlsButton::Play:
            if (callbacks.onPlay)
                postToMessageThread(callbacks.onPlay);
            else
                postToMessageThread(callbacks.onTogglePlayPause);
            break;

        case wmf::SystemMediaTransportControlsButton::Pause:
            if (callbacks.onPause)
                postToMessageThread(callbacks.onPause);
            else
                postToMessageThread(callbacks.onTogglePlayPause);
            break;

        case wmf::SystemMediaTransportControlsButton::Next:
            postToMessageThread(callbacks.onNext);
            break;

        case wmf::SystemMediaTransportControlsButton::Previous:
            postToMessageThread(callbacks.onPrevious);
            break;

        default:
            // 其他像 Stop / FastForward / Rewind 先忽略
            break;
        }
    }

    void setIsPlaying(bool isPlaying)
    {
        if (!initialised || !smtc)
            return;

        smtc.PlaybackStatus(isPlaying
            ? wmf::MediaPlaybackStatus::Playing
            : wmf::MediaPlaybackStatus::Paused);
    }

    void setTimeline(double positionSeconds, double durationSeconds)
    {
        if (!initialised || !smtc)
            return;

        wmf::SystemMediaTransportControlsTimelineProperties props;

        const auto secToTicks = [](double sec) -> int64_t
            {
                // TimeSpan 單位為 100ns
                return static_cast<int64_t> (sec * 10'000'000.0);
            };

        wf::TimeSpan start{ 0 };
        wf::TimeSpan minSeek{ 0 };

        const double safeDuration = (durationSeconds > 0.0 ? durationSeconds : 0.0);
        const double safePosition = (positionSeconds > 0.0 ? positionSeconds : 0.0);

        wf::TimeSpan maxSeek{ secToTicks(safeDuration) };
        wf::TimeSpan position{ secToTicks(safePosition) };

        props.StartTime(start);
        props.MinSeekTime(minSeek);
        props.MaxSeekTime(maxSeek);
        props.Position(position);

        smtc.UpdateTimelineProperties(props);
    }

    void setNowPlaying(const juce::String& title,
        const juce::String& artist,
        const juce::String& album)
    {
        if (!initialised || !smtc)
            return;

        auto updater = smtc.DisplayUpdater();
        updater.Type(wmf::MediaPlaybackType::Music);

        auto music = updater.MusicProperties();
        music.Title(toH(title));
        music.Artist(toH(artist));
        music.AlbumArtist(toH(artist));
        music.AlbumTitle(toH(album));

        // 之後如果要支援封面，可以在這裡設定 Thumbnail

        updater.Update();
    }
    
    void resetNowPlaying()
    {
        if (!initialised || !smtc)
            return;

        // 把顯示資訊清掉，並設為 Stopped
        auto updater = smtc.DisplayUpdater();
        updater.ClearAll();  // 清除標題/封面等
        updater.Update();

        smtc.PlaybackStatus(wmf::MediaPlaybackStatus::Stopped);

        // 時間軸也歸零
        wmf::SystemMediaTransportControlsTimelineProperties props;
        wf::TimeSpan zero{ 0 };
        props.StartTime(zero);
        props.MinSeekTime(zero);
        props.MaxSeekTime(zero);
        props.Position(zero);
        smtc.UpdateTimelineProperties(props);
    }

    static winrt::hstring toH(const juce::String& s)
    {
        return winrt::hstring{ (const wchar_t*)s.toWideCharPointer() };
    }
};

// ============ 對外包裝 ============

WindowsMediaCommandCenter::WindowsMediaCommandCenter()
    : impl(std::make_unique<Impl>())
{
}

WindowsMediaCommandCenter::~WindowsMediaCommandCenter() = default;

void WindowsMediaCommandCenter::initialise(HWND hwnd, const Callbacks& callbacks)
{
    impl->initialise(hwnd, callbacks);
}

void WindowsMediaCommandCenter::shutdown()
{
    impl->shutdown();
}

void WindowsMediaCommandCenter::setIsPlaying(bool isPlaying)
{
    impl->setIsPlaying(isPlaying);
}

void WindowsMediaCommandCenter::setTimeline(double positionSeconds, double durationSeconds)
{
    impl->setTimeline(positionSeconds, durationSeconds);
}

void WindowsMediaCommandCenter::setNowPlaying(const juce::String& title,
    const juce::String& artist,
    const juce::String& album)
{
    impl->setNowPlaying(title, artist, album);
}

void WindowsMediaCommandCenter::resetNowPlaying()
{
    impl->resetNowPlaying();
}

#endif // JUCE_WINDOWS

