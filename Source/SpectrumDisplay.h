#pragma once
#include <JuceHeader.h>

class SpectrumDisplay : public juce::Component,
                        private juce::Timer
{
public:
    enum class Theme
    {
        Spotify,
        Ableton,
        Rekordbox,
        ProTools,
        MicrosoftBlue,
        UbuntuOrange,
        AppleVibrant,
        AppleVibrant2,
        Base
    };
    
    SpectrumDisplay()
        : forwardFFT (fftOrder),
          window (fftSize, juce::dsp::WindowingFunction<float>::hann)
    {
        juce::zeromem (fifo,          sizeof (fifo));
        juce::zeromem (fftData,       sizeof (fftData));
        juce::zeromem (barMagnitudes, sizeof (barMagnitudes));

        startTimerHz (60); // 大約 60 FPS
    }
    
    void setTheme (Theme newTheme) noexcept { theme = newTheme; }

    // 建議在 MainComponent::prepareToPlay 裡呼叫
    void setSampleRate (double newSampleRate) noexcept
    {
        sampleRate = (newSampleRate > 0.0 ? newSampleRate : 44100.0);
    }
    
    // 清除頻譜顯示（停止播放 / 換空資料夾時可以呼叫）
    void clear() noexcept
    {
        // 把 FIFO / FFT / bar 的資料都歸零
        juce::zeromem (fifo,          sizeof (fifo));
        juce::zeromem (fftData,       sizeof (fftData));
        juce::zeromem (barMagnitudes, sizeof (barMagnitudes));

        fifoIndex          = 0;
        nextFFTBlockReady  = false;
        hasDataToDraw      = false;   // paint() 會回到 "Spectrum (log scale)" 那個字

        repaint();
    }

    // 從 audio thread 餵 sample（左聲道或 mono）
    void pushNextSample (float sample) noexcept
    {
        sample = juce::jlimit (-1.0f, 1.0f, sample);

        fifo[fifoIndex++] = sample;

        if (fifoIndex == fftSize)
        {
            fifoIndex = 0;

            if (! nextFFTBlockReady)
            {
                // 把 fifo 複製到 fftData 給 GUI thread 用
                std::copy (std::begin (fifo), std::end (fifo), fftData);
                nextFFTBlockReady = true;
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black);

        auto bounds = getLocalBounds().toFloat();
        g.setColour (juce::Colours::grey);
        g.drawRect (bounds);

        if (! hasDataToDraw)
        {
            g.setColour (juce::Colours::darkgrey);
            g.drawFittedText ("Spectrum (log scale)",
                              getLocalBounds(),
                              juce::Justification::centred,
                              1);
            return;
        }

        auto w = bounds.getWidth();
        auto h = bounds.getHeight();
        auto barWidth = w / (float) numBars;

        // 頂部留 10%，底部留 0%，中間 80% 給 bar 用
        const float topMargin    = 0.2f * h;
        const float bottomMargin = 0.0f * h;
        const float usableHeight = h - topMargin - bottomMargin;

        for (int i = 0; i < numBars; ++i)
        {
            auto magnitude = barMagnitudes[i];           // 0.0 ~ 1.0

            // 你也可以再額外縮小一點，例如 *0.9f
            auto barHeight = magnitude * usableHeight;

            auto x = bounds.getX() + i * barWidth;
            auto y = bounds.getBottom() - bottomMargin - barHeight;

            juce::Rectangle<float> bar (x, y, barWidth * 0.9f, barHeight);

            g.setColour (getBarColour (i));
            g.fillRect (bar);
        }

        // 畫 log 頻率刻度線 & 標籤：100Hz / 1k / 10k
        drawFreqTicks (g, bounds);
    }

    void resized() override
    {
        // 不用特別處理
    }

private:
    // 這裡可以改 numBars 成 32、64、80... 看你想要多少根 bar
    enum
    {
        fftOrder  = 11,              // 2^11 = 2048
        fftSize   = 1 << fftOrder,
        numBars   = 48 /*80*/               // 想改 32 根就改這裡
    };

    juce::dsp::FFT forwardFFT;
    juce::dsp::WindowingFunction<float> window;

    float fifo[fftSize];
    float fftData[2 * fftSize] {};   // real-only FFT，留 2*fftSize 比較安全
    int   fifoIndex = 0;
    std::atomic<bool> nextFFTBlockReady { false };

    float barMagnitudes[numBars];
    bool  hasDataToDraw = false;

    double sampleRate = 44100.0;
    
    Theme theme { Theme::Base };

    // GUI thread：定期檢查是否有新的 FFT block 可用
    void timerCallback() override
    {
        if (nextFFTBlockReady)
        {
            drawNextFrameOfSpectrum();
            nextFFTBlockReady = false;
            hasDataToDraw = true;
            repaint();
        }
    }

    void drawNextFrameOfSpectrum()
    {
        // 清掉 imaginary 部分
        juce::zeromem (fftData + fftSize, fftSize * sizeof (float));

        // 加窗
        window.multiplyWithWindowingTable (fftData, fftSize);

        // 做 FFT（只要 magnitude）
        forwardFFT.performFrequencyOnlyForwardTransform (fftData);

        // 把 FFT bin 用「對數頻率」分配到 numBars
        const auto mindB = -60.0f; //-100.0f;
        const auto maxdB =   0.0f;

        const double nyquist = sampleRate * 0.5;
        const double minFreq = 20.0;          // 下限 20 Hz
        const double maxFreq = juce::jmin (nyquist, 20000.0);  // 上限 20k 或 Nyquist

        for (int bar = 0; bar < numBars; ++bar)
        {
            // log-scale：在 [minFreq, maxFreq] 上均分「指數」
            const double barLowFrac  = (double) bar        / (double) numBars;
            const double barHighFrac = (double) (bar + 1)  / (double) numBars;

            const double freqLow  = minFreq * std::pow (maxFreq / minFreq, barLowFrac);
            const double freqHigh = minFreq * std::pow (maxFreq / minFreq, barHighFrac);

            // 轉成對應的 FFT bin 範圍
            auto binLow  = (int) std::floor (freqLow  * (double) fftSize / sampleRate);
            auto binHigh = (int) std::ceil  (freqHigh * (double) fftSize / sampleRate);

            binLow  = juce::jlimit (0, fftSize / 2 - 1, binLow);
            binHigh = juce::jlimit (0, fftSize / 2 - 1, binHigh);

            if (binHigh <= binLow)
                binHigh = binLow + 1;

            float maxMagnitude = 0.0f;

            for (int bin = binLow; bin < binHigh; ++bin)
                maxMagnitude = juce::jmax (maxMagnitude, fftData[bin]);

            // 轉 dB、normalize 到 0~1
            auto dB   = juce::Decibels::gainToDecibels (maxMagnitude, mindB);
            auto norm = (dB - mindB) / (maxdB - mindB);
            norm      = juce::jlimit (0.0f, 1.0f, norm);
            
            // 增加一點「動態」視覺：先做個 gamma 校正
            const float gamma = 0.6f; // < 1 會讓中低量級也看得比較明顯
            norm = std::pow (norm, gamma);

            // 簡單 smoothing：舊值 0.6 + 新值 0.4
            barMagnitudes[bar] = barMagnitudes[bar] * 0.6f + norm * 0.4f;
        }
    }

    // 畫 100 / 1k / 10k Hz 的刻度線與標籤
    void drawFreqTicks (juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        const double nyquist = sampleRate * 0.5;
        const double minFreq = 20.0;
        const double maxFreq = juce::jmin (nyquist, 20000.0);

        const double freqsToDraw[] = { 100.0, 1000.0, 10000.0 };
        const char*  labels[]      = { "100", "1k",   "10k"    };

        g.setColour (juce::Colours::darkgrey);
        g.setFont (12.0f);

        for (int i = 0; i < 3; ++i)
        {
            const double f = freqsToDraw[i];
            if (f < minFreq || f > maxFreq)
                continue;

            const float x = freqToX (f, bounds, minFreq, maxFreq);

            // 垂直線
            g.setColour (juce::Colours::darkgrey);
            g.drawLine (x, bounds.getY(), x, bounds.getBottom(), 1.0f);

            // 標籤文字
            juce::Rectangle<float> textArea (x - 20.0f,
                                             bounds.getY() + 2.0f,
                                             40.0f,
                                             14.0f);

            g.setColour (juce::Colours::lightgrey);
            g.drawFittedText (labels[i],
                              textArea.toNearestInt(),
                              juce::Justification::centred,
                              1);
        }
    }

    // 把 frequency 映射到 [bounds.x, bounds.right] 的 log 座標
    static float freqToX (double freq,
                          juce::Rectangle<float> bounds,
                          double minFreq, double maxFreq)
    {
        const double minLog = std::log (minFreq);
        const double maxLog = std::log (maxFreq);
        const double fLog   = std::log (freq);

        const double norm = (fLog - minLog) / (maxLog - minLog);
        return bounds.getX() + (float) norm * bounds.getWidth();
    }
    
    juce::Colour getBarColour (int barIndex) const noexcept
    {
        // 0.0 ~ 1.0：由左到右
        float t = (numBars <= 1 ? 0.0f
                                : (float) barIndex / (float) (numBars - 1));

        switch (theme)
        {
            // =========================================================
            // Spotify 風
            // =========================================================
            case Theme::Spotify:
            {
                juce::Colour low  = juce::Colour::fromRGB (40, 160, 110);   // 提亮 + 藍綠基底
                juce::Colour high = juce::Colour::fromRGB (90, 255, 170);   // 高亮薄荷
                return low.interpolatedWith (high, t);
            }

            // =========================================================
            // Ableton Live 風
            // =========================================================
            case Theme::Ableton:
            {
                juce::Colour low  = juce::Colour::fromRGB (35, 120, 200);   // 亮海藍
                juce::Colour high = juce::Colour::fromRGB (120, 220, 255);  // 很亮的天空青
                return low.interpolatedWith (high, t);
            }

            // =========================================================
            // Rekordbox 風：（DJ 夜店感）
            // =========================================================
            case Theme::Rekordbox:
            {
                juce::Colour low  = juce::Colour::fromRGB (80, 100, 220);   // DJ 藍紫
                juce::Colour high = juce::Colour::fromRGB (100, 255, 210);  // 帶粉的青綠
                return low.interpolatedWith (high, t);
            }

            // =========================================================
            // ProTools 風
            // =========================================================
            case Theme::ProTools:
            {
                juce::Colour low  = juce::Colour::fromRGB (120, 70, 200);   // 亮深紫
                juce::Colour high = juce::Colour::fromRGB (190, 150, 255);  // 高亮薰衣紫
                return low.interpolatedWith (high, t);
            }
            
            // =========================================================
            // Microsoft 藍（亮藍 → 淺藍）
            // =========================================================
            case Theme::MicrosoftBlue:
            {
                juce::Colour low  = juce::Colour::fromRGB (40, 120, 240);   // 微亮 Win10 藍
                juce::Colour high = juce::Colour::fromRGB (120, 190, 255);  // 清爽亮藍
                return low.interpolatedWith (high, t);
            }
            
            // =========================================================
            // Ubuntu 橘（亮橘 → 淡橘黃）
            // =========================================================
            case Theme::UbuntuOrange:
            {
                juce::Colour low  = juce::Colour::fromRGB (220, 90, 20);    // Ubuntu 深橘加亮
                juce::Colour high = juce::Colour::fromRGB (255, 180, 80);   // 橘黃亮光
                return low.interpolatedWith (high, t);
            }
            
            // =========================================================
            // Apple 繽紛（粉紫 → 螢光紫 → 螢光青）
            // =========================================================
            case Theme::AppleVibrant:
            {
                // 三段式：粉 → 紫 → 青
                juce::Colour c1 = juce::Colour::fromRGB (255, 120, 200);  // 粉紅
                juce::Colour c2 = juce::Colour::fromRGB (170, 90, 255);   // 亮紫（中段）
                juce::Colour c3 = juce::Colour::fromRGB (80, 230, 255);   // 青色亮光

                if (t < 0.5f)
                    return c1.interpolatedWith (c2, t * 2.0f);
                else
                    return c2.interpolatedWith (c3, (t - 0.5f) * 2.0f);
            }
                
            // =========================================================
            // Apple 繽紛彩虹版（六彩 → 更亮、更飽和、更活潑）
            // =========================================================
            case Theme::AppleVibrant2:
            {
                // 依照你圖片的六彩（已加亮 + 微增飽和度）
                juce::Colour c1 = juce::Colour::fromRGB (140, 230,  60);   // 綠 Green
                juce::Colour c2 = juce::Colour::fromRGB (255, 220,  60);   // 黃 Yellow
                juce::Colour c3 = juce::Colour::fromRGB (255, 150,  50);   // 橘 Orange
                juce::Colour c4 = juce::Colour::fromRGB (255,  80,  90);   // 紅 Red/Pink
                juce::Colour c5 = juce::Colour::fromRGB (210, 100, 230);   // 紫 Purple
                juce::Colour c6 = juce::Colour::fromRGB ( 80, 170, 255);   // 藍 Blue

                // 六段式插值（每段 0.2）
                if      (t < 0.2f) return c1.interpolatedWith (c2, t / 0.2f);
                else if (t < 0.4f) return c2.interpolatedWith (c3, (t - 0.2f) / 0.2f);
                else if (t < 0.6f) return c3.interpolatedWith (c4, (t - 0.4f) / 0.2f);
                else if (t < 0.8f) return c4.interpolatedWith (c5, (t - 0.6f) / 0.2f);
                else               return c5.interpolatedWith (c6, (t - 0.8f) / 0.2f);
            }
            
            case Theme::Base:
                return juce::Colours::cyan;
        }

        // 不應該到這裡，不過還是給個 fallback
        return juce::Colours::cyan;
    }
};

