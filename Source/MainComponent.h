#pragma once
#include <JuceHeader.h>
#include "WaveformDisplay.h"
#include "SpectrumDisplay.h"

#if JUCE_MAC
 #include "MacRemoteCommandCenter.h"
#endif

#if JUCE_WINDOWS
 #include "WindowsMediaKeys.h"
 #include "WindowsMediaCommandCenter.h"
#endif


struct FileNameComparator
{
    int compareElements (const juce::File& a, const juce::File& b) const
    {
        return a.getFileName().toLowerCase()
             .compare (b.getFileName().toLowerCase());
    }
};

struct NaturalFileNameComparator
{
    static bool isDigit (juce::juce_wchar c)
    {
        return c >= '0' && c <= '9';
    }

    int compareElements (const juce::File& a, const juce::File& b) const
    {
        juce::String s1 = a.getFileName().toLowerCase();
        juce::String s2 = b.getFileName().toLowerCase();

        int i = 0, j = 0;

        while (i < s1.length() && j < s2.length())
        {
            juce::juce_wchar c1 = s1[i];
            juce::juce_wchar c2 = s2[j];

            // 數字片段比較
            if (isDigit(c1) && isDigit(c2))
            {
                // 擷取整段數字
                int start1 = i;
                while (i < s1.length() && isDigit(s1[i])) i++;

                int start2 = j;
                while (j < s2.length() && isDigit(s2[j])) j++;

                juce::String num1Str = s1.substring(start1, i);
                juce::String num2Str = s2.substring(start2, j);

                int num1 = num1Str.getIntValue();
                int num2 = num2Str.getIntValue();

                if (num1 != num2)
                    return num1 - num2;

                // 如果數字相同但位數不同：
                // 例如 "001.mp3" vs "1.mp3"，短的排前
                if (num1Str.length() != num2Str.length())
                    return num1Str.length() - num2Str.length();

                continue;
            }

            // 字母的比較
            if (c1 != c2)
                return c1 - c2;

            i++;
            j++;
        }

        // 比較長度（短的排前）
        return s1.length() - s2.length();
    }
};


class MainComponent : public juce::AudioAppComponent,
                      private juce::Button::Listener,
                      private juce::Slider::Listener,
                      private juce::Timer,
                      public juce::ListBoxModel
{
public:
    MainComponent();
    ~MainComponent() override;

    // AudioAppComponent
    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    // Component
    void resized() override;
    void parentHierarchyChanged() override;

    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int rowNumber,
                           juce::Graphics& g,
                           int width, int height,
                           bool rowIsSelected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    // 工具函式
    static juce::String secondsToTimeString (double seconds);
    
    // 新增這兩個函式（給 playButton 和 remote command 共用）
    void togglePlayPause();
    bool isPlaying() const;

private:
    #if JUCE_MAC
    MacRemoteCommandCenter remoteCommands;
    #endif
    
    #if JUCE_WINDOWS
    WindowsMediaCommandCenter winSMTC;
    #endif
    
    // 內部 helper
    void updatePlayButtonText();
    void ensureAndroidFilePermissions();
    void updateEqFilters();
    void playPreviousInPlaylist();
    void playFileAtIndex (int index);
    void playNextInPlaylist();
    void loadFolder (const juce::File& folder);
    void loadFile (const juce::File& file);
    void updateWindowTitleForFolder (const juce::File& folder);

    // Listeners
    void buttonClicked (juce::Button* button) override;
    void sliderValueChanged (juce::Slider* slider) override;
    void sliderDragStarted (juce::Slider* slider) override;
    void sliderDragEnded (juce::Slider* slider) override;

    // Timer
    void timerCallback() override;

    // ==== EQ 類型定義 ====
    using Filter       = juce::dsp::IIR::Filter<float>;
    using Coefficients = juce::dsp::IIR::Coefficients<float>;
    using FilterBand   = juce::dsp::ProcessorDuplicator<Filter, Coefficients>;

    //=========================================================================

    juce::TextButton openButton, playButton, prevButton, nextButton;
    juce::Slider positionSlider;
    bool isDraggingSlider = false;

    juce::AudioFormatManager formatManager;
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    juce::AudioTransportSource transportSource;

    juce::AudioThumbnailCache thumbnailCache;
    WaveformDisplay waveformDisplay;
    SpectrumDisplay spectrumDisplay;

    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Label currentTimeLabel;
    juce::Label totalTimeLabel;

    juce::ToggleButton loopButton;
    juce::ToggleButton abRepeatButton;
    juce::TextButton  setAButton;
    juce::TextButton  setBButton;

    double loopPointA = 0.0;
    double loopPointB = 0.0;

    // ==== 3-band EQ Chain ====
    juce::dsp::ProcessorChain<
        FilterBand, // Low
        FilterBand, // Mid
        FilterBand  // High
    > eqChain;

    double sampleRateForEq = 44100.0;

    // ==== 3 個 EQ Slider ====
    juce::Slider lowGainSlider;
    juce::Slider midGainSlider;
    juce::Slider highGainSlider;
    
    // EQ 標籤
    juce::Label lowLabel;
    juce::Label midLabel;
    juce::Label highLabel;
    
    // 播放清單
    juce::ListBox fileListBox { "Files", this };
    juce::Array<juce::File> audioFiles;
    int currentFileIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
