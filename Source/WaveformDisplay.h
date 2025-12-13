/*
  ==============================================================================

    WaveformDisplay.h
    Author:  Riddle Ling

  ==============================================================================
*/

#pragma once
#include <JuceHeader.h>

class WaveformDisplay : public juce::Component,
                        private juce::ChangeListener
{
public:
    WaveformDisplay(juce::AudioFormatManager& formatManager,
                    juce::AudioThumbnailCache& cache)
        : thumbnail (512, formatManager, cache)
    {
        thumbnail.addChangeListener (this);
    }
    
    void clear()
    {
        thumbnail.clear();              // 把 audio 資料清掉

        playheadPosNorm = 0.0;
        aMarkerPosNorm  = 0.0;
        bMarkerPosNorm  = 0.0;
        showAMarker     = false;
        showBMarker     = false;

        repaint();
    }

    void loadFile (const juce::File& file)
    {
        thumbnail.clear();

        // JUCE 7 舊風格寫法：Thumbnail 會自動 delete InputSource
        thumbnail.setSource (new juce::FileInputSource (file));

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black);
        g.setColour (juce::Colours::white);

        if (thumbnail.getTotalLength() > 0.0)
        {
            // =========================================================
            // 基本參數：上下 padding & 中間間距
            // =========================================================
            const int verticalPadding = 4;  // Waveform 離元件上下邊界的距離
            const int channelGap      = 4; // 上下兩個 Waveform 中間的間距

            // 先把整個 bounds 抓出來，縮掉一點上下 padding
            auto fullBounds = getLocalBounds().reduced (0, verticalPadding);

            // 剩下的高度扣掉中間的 gap，再平均分成上下兩塊
            const int totalHeight   = fullBounds.getHeight();
            const int eachHeight    = juce::jmax (1, (totalHeight - channelGap) / 2);

            // 上半部區域
            auto topBounds = fullBounds.removeFromTop (eachHeight);

            // 中間空一段 gap（不畫東西）
            fullBounds.removeFromTop (channelGap);

            // 下半部區域
            auto bottomBounds = fullBounds;

            const double startTime = 0.0;
            const double endTime   = thumbnail.getTotalLength();
            const int numCh        = thumbnail.getNumChannels();

            // =========================================================
            // 畫上半部：Left（如果是 mono 就畫同一個）
            // =========================================================
            const int topChannel = 0;
            thumbnail.drawChannel (g,
                                   topBounds,
                                   startTime,
                                   endTime,
                                   topChannel,
                                   1.0f);

            // =========================================================
            // 畫下半部：Right（如果只有一聲道就重複畫 ch 0）
            // =========================================================
            const int bottomChannel = (numCh > 1 ? 1 : 0);
            thumbnail.drawChannel (g,
                                   bottomBounds,
                                   startTime,
                                   endTime,
                                   bottomChannel,
                                   1.0f);
            
            // =========================================================
            // 座標 / 線寬設定（避免線黏在邊界太細）
            // =========================================================
            auto boundsF = getLocalBounds().toFloat();

            const float playheadWidth = 2.0f;
            const float markerWidth   = 1.5f;

            auto adjustX = [boundsF](float x, float lineWidth) -> float
            {
                const float half = lineWidth * 0.5f;
                const float minX = boundsF.getX() + half;
                const float maxX = boundsF.getRight() - half;
                return juce::jlimit (minX, maxX, x);
            };

            // =========================================================
            // 畫 playhead（紅色）
            // =========================================================
            {
                float x = boundsF.getX() + (float) (playheadPosNorm * boundsF.getWidth());
                x = adjustX (x, playheadWidth);

                g.setColour (juce::Colours::red);
                g.drawLine (x, boundsF.getY(), x, boundsF.getBottom(), playheadWidth);
            }
            
            // =========================================================
            // 畫 A / B 標記線（如果有開啟）
            // =========================================================
            if (showAMarker)
            {
                float ax = boundsF.getX() + (float) (aMarkerPosNorm * boundsF.getWidth());
                ax = adjustX (ax, markerWidth);

                g.setColour (juce::Colours::green); // A 線：綠色
                g.drawLine (ax, boundsF.getY(), ax, boundsF.getBottom(), markerWidth);
            }

            if (showBMarker)
            {
                float bx = boundsF.getX() + (float) (bMarkerPosNorm * boundsF.getWidth());
                bx = adjustX (bx, markerWidth);

                g.setColour (juce::Colours::blue); // B 線：藍色
                g.drawLine (bx, boundsF.getY(), bx, boundsF.getBottom(), markerWidth);
            }
        }
        else
        {
            g.setFont (14.0f);
            g.drawFittedText ("No file loaded",
                              getLocalBounds(),
                              juce::Justification::centred,
                              1);
        }
    }

    // posNorm: 0.0 ~ 1.0
    void setPlayheadPosition (double posNorm)
    {
        playheadPosNorm = juce::jlimit (0.0, 1.0, posNorm);
        repaint();
    }
    
    // A 標記：0.0 ~ 1.0；shouldShow = 是否畫線
    void setAMarkerPosition (double posNorm, bool shouldShow)
    {
        aMarkerPosNorm = juce::jlimit (0.0, 1.0, posNorm);
        showAMarker    = shouldShow;
        repaint();
    }
    
    // B 標記：0.0 ~ 1.0；shouldShow = 是否畫線
    void setBMarkerPosition (double posNorm, bool shouldShow)
    {
        bMarkerPosNorm = juce::jlimit (0.0, 1.0, posNorm);
        showBMarker    = shouldShow;
        repaint();
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        repaint();
    }

    juce::AudioThumbnail thumbnail;
    double playheadPosNorm = 0.0; // 0.0~1.0
    
    // A / B 標記（0.0~1.0）
    double aMarkerPosNorm  = 0.0;
    double bMarkerPosNorm  = 0.0;
    bool   showAMarker     = false;
    bool   showBMarker     = false;
};

