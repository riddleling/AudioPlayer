#include "MainComponent.h"

#if JUCE_MAC
 #include "MacWindowHelpers.h"
#endif


MainComponent::MainComponent()
    : thumbnailCache (10),
      waveformDisplay (formatManager, thumbnailCache)
{
    // 註冊支援的音訊格式 (WAV, MP3, etc.)
    formatManager.registerBasicFormats();

    addAndMakeVisible (openButton);
    openButton.setButtonText ("Open");
    openButton.addListener (this);

    addAndMakeVisible (playButton);
    playButton.setButtonText ("Play");
    playButton.addListener (this);
    
    // 上一首 / 下一首
    addAndMakeVisible (prevButton);
    prevButton.setButtonText ("Prev");
    prevButton.addListener (this);

    addAndMakeVisible (nextButton);
    nextButton.setButtonText ("Next");
    nextButton.addListener (this);

    // 時間軸 slider：0~1 代表 0%~100% 播放位置
    addAndMakeVisible (positionSlider);
    positionSlider.setRange (0.0, 1.0, 0.0);
    positionSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    positionSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    positionSlider.addListener (this);

    addAndMakeVisible (waveformDisplay);
    addAndMakeVisible (spectrumDisplay);

    addAndMakeVisible (currentTimeLabel);
    currentTimeLabel.setText ("0:00", juce::dontSendNotification);
    currentTimeLabel.setJustificationType (juce::Justification::centredLeft);

    addAndMakeVisible (totalTimeLabel);
    totalTimeLabel.setText ("0:00", juce::dontSendNotification);
    totalTimeLabel.setJustificationType (juce::Justification::centredRight);

    addAndMakeVisible (loopButton);
    loopButton.setButtonText ("Repeat All");
    loopButton.addListener (this);

    addAndMakeVisible (abRepeatButton);
    abRepeatButton.setButtonText ("A-B");
    abRepeatButton.addListener (this);

    addAndMakeVisible (setAButton);
    setAButton.setButtonText ("Set A");
    setAButton.addListener (this);

    addAndMakeVisible (setBButton);
    setBButton.setButtonText ("Set B");
    setBButton.addListener (this);
    
    addAndMakeVisible (clearABButton);
    clearABButton.setButtonText ("Reset A-B");
    clearABButton.addListener (this);

    // EQ sliders
    auto setupGainSlider = [this](juce::Slider& s, const juce::String& name)
    {
        addAndMakeVisible (s);
        s.setRange (-12.0, 12.0, 0.1);        // -12dB ~ +12dB
        s.setValue (0.0);
        s.setTextValueSuffix (" dB");
        s.setSliderStyle (juce::Slider::Rotary);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 20);
        s.addListener (this);
        s.setName (name);
    };

    setupGainSlider (lowGainSlider,  "Low");
    setupGainSlider (midGainSlider,  "Mid");
    setupGainSlider (highGainSlider, "High");
    
    // ===== L / M / H 標籤 =====
    addAndMakeVisible (lowLabel);
    lowLabel.setText ("L", juce::dontSendNotification);
    lowLabel.setJustificationType (juce::Justification::centred);

    addAndMakeVisible (midLabel);
    midLabel.setText ("M", juce::dontSendNotification);
    midLabel.setJustificationType (juce::Justification::centred);

    addAndMakeVisible (highLabel);
    highLabel.setText ("H", juce::dontSendNotification);
    highLabel.setJustificationType (juce::Justification::centred);
    
    addAndMakeVisible (fileListBox);
    fileListBox.setRowHeight (20);
    fileListBox.setColour (juce::ListBox::outlineColourId, juce::Colours::darkgrey);
    fileListBox.setColour (juce::ListBox::backgroundColourId, juce::Colours::black);
    
    // 設定 Spectrum Theme：
    spectrumDisplay.setTheme (SpectrumDisplay::Theme::AppleVibrant2);

    setSize (910, 500);

    // 設定 audio device
    setAudioChannels (0, 2); // 0 inputs, 2 outputs
    startTimerHz (20);       // 20Hz -> 每 50ms 更新 UI
    updatePlayButtonText();
    
    #if JUCE_ANDROID
    juce::Desktop::getInstance().setKioskModeComponent (getTopLevelComponent(), true);
    #endif
    
    #if JUCE_ANDROID || JUCE_IOS
    juce::Desktop::setScreenSaverEnabled (false);
    #endif
    
    #if JUCE_MAC
     // MPRemoteCommandCenter → 對應到你的播放邏輯
     remoteCommands.onPlay = [this]
     {
         if (! isPlaying())
             togglePlayPause();
     };

     remoteCommands.onPause = [this]
     {
         if (isPlaying())
             togglePlayPause();
     };

     remoteCommands.onTogglePlayPause = [this]
     {
         togglePlayPause();
     };

     remoteCommands.onNext = [this]
     {
         playNextInPlaylist();      // 你原本的「下一首」
     };

     remoteCommands.onPrev = [this]
     {
         playPreviousInPlaylist();  // 你原本的「上一首」
     };

     remoteCommands.start();
    #endif

    //#if JUCE_WINDOWS
    //WindowsMediaKeys::getInstance().setCallbacks (
    //    // Play / Pause
    //    [this]
    //    {
    //        // 確保在 MessageThread 執行（callAsync 裡再包一次也沒關係）
    //        togglePlayPause();
    //    },
    //    // Next
    //    [this]
    //    {
    //        playNextInPlaylist();
    //    },
    //    // Prev
    //    [this]
    //    {
    //        playPreviousInPlaylist();
    //    });
    //WindowsMediaKeys::getInstance().install();
    //#endif

    #if JUCE_ANDROID
    ensureAndroidFilePermissions();
    #endif
}

MainComponent::~MainComponent()
{
    #if JUCE_MAC
    remoteCommands.stop();
    #endif
    
    #if JUCE_WINDOWS
    //WindowsMediaKeys::getInstance().uninstall();
    winSMTC.shutdown();
    #endif
    
    shutdownAudio();
}

//==============================================================================
// AudioAppComponent
//==============================================================================

void MainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    DBG ("prepareToPlay: samplesPerBlockExpected = " + juce::String (samplesPerBlockExpected)
         + ", sampleRate = " + juce::String (sampleRate));
    
    if (sampleRate <= 0.0)
    {
        jassertfalse;
        return;
    }
    
    transportSource.prepareToPlay (samplesPerBlockExpected, sampleRate);

    sampleRateForEq = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlockExpected;

    int numOutputChannels = 2; // 預設

    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        numOutputChannels =
            device->getActiveOutputChannels().countNumberOfSetBits();
    }

    spec.numChannels = (juce::uint32) numOutputChannels;

    eqChain.reset();
    eqChain.prepare (spec);

    updateEqFilters(); // 準備好之後先給一次係數

    spectrumDisplay.setSampleRate (sampleRate);
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    if (readerSource == nullptr)
    {
        bufferToFill.clearActiveBufferRegion();
        return;
    }

    // 先從 transportSource 把音訊拉出來
    transportSource.getNextAudioBlock (bufferToFill);

    auto* buffer = bufferToFill.buffer;
    if (buffer == nullptr || bufferToFill.numSamples <= 0)
        return;

    // 丟進 EQ
    juce::dsp::AudioBlock<float> block (*buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    eqChain.process (context);
    
    // 把左聲道（或平均）丟到 SpectrumDisplay
    const int numChannels = buffer->getNumChannels();
    const int numSamples  = bufferToFill.numSamples;
    const int startSample = bufferToFill.startSample;

    if (numChannels > 0)
    {
        auto* left  = buffer->getReadPointer (0);
        auto* right = (numChannels > 1 ? buffer->getReadPointer (1) : nullptr);

        for (int i = 0; i < numSamples; ++i)
        {
            float sample = left[startSample + i];

            // 如果有右聲道，就做 L+R 平均
            if (right != nullptr)
                sample = 0.5f * (sample + right[startSample + i]);

            spectrumDisplay.pushNextSample (sample);
        }
    }
}

void MainComponent::releaseResources()
{
    transportSource.releaseResources();
    eqChain.reset();
}

//==============================================================================
// Layout
//==============================================================================

void MainComponent::resized()
{
    auto area = getLocalBounds().reduced (10);
    
    #if JUCE_IOS
    area.removeFromTop (20);
    #endif
    
    #if JUCE_ANDROID || JUCE_IOS
    area.removeFromLeft (5);
    area.removeFromRight (5);
    #endif

    // 左邊 180px 給檔案列表
    auto listArea = area.removeFromLeft (180);
    fileListBox.setBounds (listArea.reduced (0, 5));

    // 中間空白
    area.removeFromLeft (10);

    // 上方控制列
    auto topRow  = area.removeFromTop (30);
    openButton.setBounds  (topRow.removeFromLeft (80).reduced (5, 0));
    playButton.setBounds  (topRow.removeFromLeft (80).reduced (5, 0));
    prevButton.setBounds  (topRow.removeFromLeft (80).reduced (5, 0));
    nextButton.setBounds  (topRow.removeFromLeft (80).reduced (5, 0));
    loopButton.setBounds     (topRow.removeFromLeft (100).reduced (5, 0));
    abRepeatButton.setBounds (topRow.removeFromLeft (65).reduced (5, 0));
    setAButton.setBounds     (topRow.removeFromLeft (60).reduced (5, 0));
    setBButton.setBounds     (topRow.removeFromLeft (60).reduced (5, 0));
    clearABButton.setBounds  (topRow.removeFromLeft (90).reduced (5, 0));

    // 播放位置 slider
    area.removeFromTop (10);
    positionSlider.setBounds (area.removeFromTop (20));

    // 時間顯示
    auto timeRow = area.removeFromTop (20);
    currentTimeLabel.setBounds (timeRow.removeFromLeft (80));
    totalTimeLabel.setBounds   (timeRow.removeFromRight (80));

    // 中間 waveform
    float waveformHeightRatio = 0.68f;
    #if JUCE_ANDROID
    waveformHeightRatio = 0.61f;
    #endif
    auto waveformArea = area.removeFromTop (static_cast<int> (area.getHeight() * waveformHeightRatio));
    waveformDisplay.setBounds (waveformArea.reduced (0, 5));
    
    // 在 Waveform 與 EQ 中間加入 20px 間距
    //area.removeFromTop (20);

    // 下方 EQ + Spectrum
    auto bottomArea = area;
    auto eqArea     = bottomArea.removeFromLeft (bottomArea.getWidth() / 2);
    auto specArea   = bottomArea;

    // --- 把 eqArea 切成三個 column：L / M / H ---
    auto eqRow = eqArea.reduced (5);
    auto w     = eqRow.getWidth() / 3;
    
    // 先取出三個頻段各自的區塊
    auto lowArea  = eqRow.removeFromLeft (w).reduced (5);
    auto midArea  = eqRow.removeFromLeft (w).reduced (5);
    auto highArea = eqRow.reduced (5);
    
    const int labelHeight = 18;
    
    // L
    lowLabel.setBounds (lowArea.removeFromTop (labelHeight));
    lowGainSlider.setBounds (lowArea);

    // M
    midLabel.setBounds (midArea.removeFromTop (labelHeight));
    midGainSlider.setBounds (midArea);

    // H
    highLabel.setBounds (highArea.removeFromTop (labelHeight));
    highGainSlider.setBounds (highArea);

    spectrumDisplay.setBounds (specArea.reduced (10));
}

void MainComponent::parentHierarchyChanged()
{
    juce::AudioAppComponent::parentHierarchyChanged();
    
    #if JUCE_MAC
    if (auto* peer = getPeer())
    {
        juceSetWindowAppIcon (peer->getNativeHandle());
    }
    #endif

    #if JUCE_WINDOWS
    if (auto* peer = getPeer())
    {
        HWND hwnd = (HWND) peer->getNativeHandle();

        WindowsMediaCommandCenter::Callbacks cb;
        cb.onPlay = [this]
        {
            if (! isPlaying())
                togglePlayPause();
        };

        cb.onPause = [this]
        {
            if (isPlaying())
                togglePlayPause();
        };

        cb.onTogglePlayPause = [this]
        {
            togglePlayPause();
        };

        cb.onNext = [this]
        {
            playNextInPlaylist();
        };

        cb.onPrevious = [this]
        {
            playPreviousInPlaylist();
        };

        winSMTC.initialise (hwnd, cb);
    }
    #endif
}


//==============================================================================
// ListBoxModel
//==============================================================================

int MainComponent::getNumRows()
{
    return audioFiles.size();
}

void MainComponent::paintListBoxItem (int rowNumber,
                                      juce::Graphics& g,
                                      int width, int height,
                                      bool rowIsSelected)
{
    if (rowIsSelected)
        g.fillAll (juce::Colours::darkgrey);
    else
        g.fillAll (juce::Colours::black);

    if (juce::isPositiveAndBelow (rowNumber, audioFiles.size()))
    {
        auto fileName = audioFiles[rowNumber].getFileName();

        g.setColour (juce::Colours::white);
        g.setFont (14.0f);
        g.drawText (fileName,
                    4, 0, width - 8, height,
                    juce::Justification::centredLeft,
                    true);
    }
}

void MainComponent::selectedRowsChanged (int lastRowSelected)
{
    if (juce::isPositiveAndBelow (lastRowSelected, audioFiles.size()))
        playFileAtIndex (lastRowSelected);
}

//==============================================================================
// 工具函式
//==============================================================================

juce::String MainComponent::secondsToTimeString (double seconds)
{
    if (seconds < 0.0)
        seconds = 0.0;

    int totalSeconds = (int) std::floor (seconds + 0.5);
    int mins = totalSeconds / 60;
    int secs = totalSeconds % 60;

    return juce::String (mins) + ":" + juce::String (secs).paddedLeft ('0', 2);
}

//==============================================================================
// Private helpers
//==============================================================================

void MainComponent::updatePlayButtonText()
{
    if (transportSource.isPlaying())
        playButton.setButtonText ("Pause");
    else
        playButton.setButtonText ("Play");
}

void MainComponent::ensureAndroidFilePermissions()
{
   #if JUCE_ANDROID
    using Perm = juce::RuntimePermissions;

    if (! Perm::isGranted (Perm::readExternalStorage))
    {
        Perm::request (Perm::readExternalStorage,
                       [] (bool granted)
                       {
                           if (! granted)
                               DBG ("[perm] readExternalStorage NOT granted!");
                           else
                               DBG ("[perm] readExternalStorage granted.");
                       });
    }
   #endif
}

void MainComponent::updateEqFilters()
{
    if (sampleRateForEq <= 0.0)
        return;

    auto& lowBand  = eqChain.get<0>();
    auto& midBand  = eqChain.get<1>();
    auto& highBand = eqChain.get<2>();

    const float lowGainDb  = (float) lowGainSlider.getValue();
    const float midGainDb  = (float) midGainSlider.getValue();
    const float highGainDb = (float) highGainSlider.getValue();

    const float lowGainLin  = juce::Decibels::decibelsToGain (lowGainDb);
    const float midGainLin  = juce::Decibels::decibelsToGain (midGainDb);
    const float highGainLin = juce::Decibels::decibelsToGain (highGainDb);

    const float lowFreq  = 200.0f;
    const float midFreq  = 1000.0f;
    const float highFreq = 6000.0f;
    const float q        = 0.707f;

    *lowBand.state  = *Coefficients::makeLowShelf   (sampleRateForEq, lowFreq,  q, lowGainLin);
    *midBand.state  = *Coefficients::makePeakFilter (sampleRateForEq, midFreq,  q, midGainLin);
    *highBand.state = *Coefficients::makeHighShelf  (sampleRateForEq, highFreq, q, highGainLin);
}

void MainComponent::playPreviousInPlaylist()
{
    if (audioFiles.isEmpty())
        return;

    int prevIndex = currentFileIndex - 1;

    if (prevIndex < 0)
    {
        if (loopButton.getToggleState())
            prevIndex = audioFiles.size() - 1;
        else
            return;
    }

    playFileAtIndex (prevIndex);
}

void MainComponent::playFileAtIndex (int index)
{
    if (! juce::isPositiveAndBelow (index, audioFiles.size()))
        return;

    currentFileIndex = index;

    fileListBox.selectRow (currentFileIndex);

    loadFile (audioFiles[currentFileIndex]);

    transportSource.setPosition (0.0);
    transportSource.start();
    updatePlayButtonText();
}

void MainComponent::playNextInPlaylist()
{
    if (audioFiles.isEmpty())
        return;

    int nextIndex = currentFileIndex + 1;

    if (nextIndex >= audioFiles.size())
    {
        if (loopButton.getToggleState())
        {
            nextIndex = 0;
        }
        else
        {
            transportSource.stop();
            updatePlayButtonText();
            return;
        }
    }

    playFileAtIndex (nextIndex);
}

void MainComponent::loadFolder (const juce::File& folder)
{
    // 先把目前正在播放的東西全部停掉、清掉
    transportSource.stop();
    transportSource.setSource (nullptr);
    readerSource.reset();
    updatePlayButtonText();
    
    // UI 狀態也一起歸零
    positionSlider.setValue (0.0, juce::dontSendNotification);
    currentTimeLabel.setText ("0:00", juce::dontSendNotification);
    totalTimeLabel.setText   ("0:00", juce::dontSendNotification);
    
    // 清掉 Waveform & Spectrum
    waveformDisplay.clear();
    spectrumDisplay.clear();
    
    // A-B 狀態也順便清掉
    loopPointA = -1.0;
    loopPointB = -1.0;
    abRepeatButton.setToggleState (false, juce::dontSendNotification);
    updateABMarkersOnWaveform();
    
   #if JUCE_MAC
    // 告訴系統：現在沒有曲目在播放
    juceNowPlayingReset();
   #endif
    
   #if JUCE_WINDOWS
    winSMTC.resetNowPlaying();
   #endif
    
    // 再來處理新的資料夾內容
    audioFiles.clear();
    currentFileIndex = -1;

    if (! folder.isDirectory())
        return;
    
    // 這裡更新視窗 title
    updateWindowTitleForFolder (folder);

    juce::Array<juce::File> files;
    folder.findChildFiles (files, juce::File::findFiles, false);

    for (auto& f : files)
    {
        auto ext = f.getFileExtension().toLowerCase();

        if (ext == ".wav" || ext == ".mp3" || ext == ".aiff" || ext == ".flac")
            audioFiles.add (f);
    }

    //FileNameComparator comp;
    NaturalFileNameComparator comp;  //自然排序
    audioFiles.sort (comp);
    
    fileListBox.updateContent();
    fileListBox.repaint();

    if (audioFiles.size() > 0)
        playFileAtIndex (0);
    else
        currentFileIndex = -1;
}

void MainComponent::updateWindowTitleForFolder (const juce::File& folder)
{
   #if JUCE_MAC || JUCE_WINDOWS
    // 取得 App 名稱（來自 JUCEApplication）
    juce::String appName = "AudioPlayer";

    if (auto* app = juce::JUCEApplication::getInstance())
        appName = app->getApplicationName();

    auto folderName = folder.getFileName();

    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->setName (appName + " - " + folderName);
   #endif
}

void MainComponent::updateABMarkersOnWaveform()
{
    const double duration = transportSource.getLengthInSeconds();

    if (duration <= 0.0)
    {
        waveformDisplay.setAMarkerPosition (0.0, false);
        waveformDisplay.setBMarkerPosition (0.0, false);
        return;
    }

    const bool abOn = abRepeatButton.getToggleState();

    // A 線顯示條件：A 在 [0, duration] 且有勾 A-B
    bool showA = abOn
                 && (loopPointA >= 0.0)
                 && (loopPointA <= duration);

    // B 線顯示條件：B > A 且 B 在範圍內且有勾 A-B
    bool showB = abOn
                 && (loopPointB >= 0.0)
                 && (loopPointB > loopPointA)
                 && (loopPointB <= duration);

    if (showA)
        waveformDisplay.setAMarkerPosition (loopPointA / duration, true);
    else
        waveformDisplay.setAMarkerPosition (0.0, false);

    if (showB)
        waveformDisplay.setBMarkerPosition (loopPointB / duration, true);
    else
        waveformDisplay.setBMarkerPosition (0.0, false);
}

void MainComponent::togglePlayPause()
{
    if (readerSource == nullptr)
        return;

    if (transportSource.isPlaying())
        transportSource.stop();
    else
        transportSource.start();

    updatePlayButtonText();
    
    #if JUCE_WINDOWS
    winSMTC.setIsPlaying (transportSource.isPlaying());
    #endif
}

bool MainComponent::isPlaying() const
{
    return transportSource.isPlaying();
}


//==============================================================================
// Button / Slider / Timer
//==============================================================================

void MainComponent::buttonClicked (juce::Button* button)
{
    if (button == &openButton)
    {
       #if JUCE_ANDROID
        // 行動裝置：選檔案
        fileChooser = std::make_unique<juce::FileChooser>(
            "Select audio files...",
            juce::File{},
            "*.wav;*.mp3;*.flac",
            true);

        fileChooser->launchAsync(
            juce::FileBrowserComponent::openMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::canSelectMultipleItems,
            [this](const juce::FileChooser& fc)
            {
                auto results = fc.getResults();
                audioFiles.clear();

                for (auto file : results)
                {
                    DBG ("[chooser result] " + file.getFullPathName());
                    audioFiles.add (file);
                }
                // 加上排序
                //FileNameComparator comp;
                NaturalFileNameComparator comp;  //自然排序
                audioFiles.sort (comp);

                fileListBox.updateContent();
                if (audioFiles.size() > 0)
                    playFileAtIndex (0);
            });
       #else
        fileChooser = std::make_unique<juce::FileChooser>(
            "Select a folder...",
            juce::File{},
            "",
            true);

        fileChooser->launchAsync(
            juce::FileBrowserComponent::openMode
            | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc)
            {
                auto folder = fc.getResult();

                if (folder.isDirectory())
                {
                    DBG ("Selected folder: " + folder.getFullPathName());
                    loadFolder (folder);
                }
            });
       #endif
    }
    else if (button == &playButton)
    {
        if (readerSource != nullptr)
        {
            togglePlayPause();
        }
    }
    else if (button == &prevButton)
    {
        playPreviousInPlaylist();
    }
    else if (button == &nextButton)
    {
        playNextInPlaylist();
    }
    else if (button == &setAButton)
    {
        loopPointA = transportSource.getCurrentPosition();
        DBG ("Set A = " + juce::String (loopPointA));
        // 立刻更新 Waveform 上的 A/B 線
        updateABMarkersOnWaveform();
    }
    else if (button == &setBButton)
    {
        if (loopPointA < 0.0)
            loopPointA = 0.0;  // 自動補 A
        
        loopPointB = transportSource.getCurrentPosition();
        DBG ("Set B = " + juce::String (loopPointB));
        // 立刻更新 Waveform 上的 A/B 線
        updateABMarkersOnWaveform();
    }
    else if (button == &abRepeatButton)
    {
        // 勾選/取消 A-B 時，更新顯示
        updateABMarkersOnWaveform();
    }
    else if (button == &clearABButton) // 清除 A/B
    {
        loopPointA = -1.0;
        loopPointB = -1.0;

        DBG ("Clear A/B markers");

        // 立刻讓 Waveform 把線清掉
        updateABMarkersOnWaveform();
    }
}

void MainComponent::sliderValueChanged (juce::Slider* slider)
{
    if (slider == &positionSlider && ! isDraggingSlider)
    {
        // 拖拉結束時才 setPosition（在 dragEnded 裡）
    }
    else if (slider == &lowGainSlider
          || slider == &midGainSlider
          || slider == &highGainSlider)
    {
        updateEqFilters();
    }
}

void MainComponent::sliderDragStarted (juce::Slider* slider)
{
    if (slider == &positionSlider)
        isDraggingSlider = true;
}

void MainComponent::sliderDragEnded (juce::Slider* slider)
{
    if (slider == &positionSlider && readerSource != nullptr)
    {
        auto duration = transportSource.getLengthInSeconds();
        auto newPos   = duration * positionSlider.getValue();
        transportSource.setPosition (newPos);
    }

    isDraggingSlider = false;
}

void MainComponent::timerCallback()
{
    if (readerSource != nullptr && ! isDraggingSlider)
    {
        const double duration   = transportSource.getLengthInSeconds();
        const double currentPos = transportSource.getCurrentPosition();

        if (duration > 0.0)
        {
            const double norm = currentPos / duration;
            positionSlider.setValue (norm, juce::dontSendNotification);
            currentTimeLabel.setText (secondsToTimeString (currentPos), juce::dontSendNotification);
            totalTimeLabel.setText   (secondsToTimeString (duration),   juce::dontSendNotification);
            waveformDisplay.setPlayheadPosition (norm);
            
            // ===== 更新 A / B 線位置 =====
            updateABMarkersOnWaveform();
        }
        
        #if JUCE_MAC
        const bool playing = transportSource.isPlaying();
        juceNowPlayingUpdatePlayback (currentPos, playing);
        #endif
        
        #if JUCE_WINDOWS
        winSMTC.setTimeline (currentPos, duration);
        winSMTC.setIsPlaying (transportSource.isPlaying());
        #endif


        //==== A-B REPEAT（優先權最高）====
        const bool useAB = abRepeatButton.getToggleState()
                           && (loopPointA >= 0.0)
                           && (loopPointB > loopPointA)
                           && (loopPointB <= duration);

        if (useAB)
        {
            if (currentPos >= loopPointB)
                transportSource.setPosition (loopPointA);

            return; // A-B repeat 啟動時不跳下一首
        }

        //==== 播放清單模式 ====
        const double epsilon = 0.05; // 避免浮點數卡邊界

        if (duration > 0 && currentPos >= duration - epsilon)
        {
            int nextIndex = currentFileIndex + 1;

            if (nextIndex < audioFiles.size())
            {
                playFileAtIndex (nextIndex);
            }
            else
            {
                if (loopButton.getToggleState())
                    playFileAtIndex (0);
                else
                {
                    transportSource.stop();
                    transportSource.setPosition (0.0);  // 重點：播完清單後，把位置拉回 0
                    updatePlayButtonText();
                }
            }
        }
    }
}

//==============================================================================
// 檔案載入
//==============================================================================

void MainComponent::loadFile (const juce::File& file)
{
    DBG ("[loadFile] trying: " + juce::String (file.getFullPathName()));
    
    transportSource.stop();
    transportSource.setSource (nullptr);
    readerSource.reset();
    
    updatePlayButtonText();
    
    // Android / 一般共用：先試 InputStream
    std::unique_ptr<juce::InputStream> inputStream (file.createInputStream());

    if (inputStream == nullptr)
    {
        DBG ("[loadFile] createInputStream failed!");
        return;
    }

    DBG ("[loadFile] inputStream created, size = " + juce::String (inputStream->getTotalLength()));

    if (auto* reader = formatManager.createReaderFor (std::move (inputStream)))
    {
        DBG ("[loadFile] reader OK. sampleRate = " + juce::String (reader->sampleRate)
             + ", bitsPerSample = " + juce::String (reader->bitsPerSample)
             + ", lengthInSamples = " + juce::String ((long long) reader->lengthInSamples));

        readerSource.reset (new juce::AudioFormatReaderSource (reader, true));

        transportSource.setSource (readerSource.get(),
                                   0,
                                   nullptr,
                                   reader->sampleRate);

        waveformDisplay.loadFile (file);
        
        #if JUCE_MAC
        if (reader != nullptr)
        {
            const double duration = reader->lengthInSamples / reader->sampleRate;

            juceNowPlayingSetTrackInfo (
                file.getFileNameWithoutExtension(),    // title
                {},                                    // artist
                duration
            );
        }
        #endif
        
        #if JUCE_WINDOWS
        if (reader != nullptr)
        {
            const double duration = reader->lengthInSamples / reader->sampleRate;

            winSMTC.setNowPlaying (
                file.getFileNameWithoutExtension(), // title
                {},                                 // artist
                {}                                  // album
            );

            // 剛載入新檔案，預設位置在 0
            winSMTC.setTimeline (0.0, duration);
            winSMTC.setIsPlaying (transportSource.isPlaying());
        }
        #endif
    }
    else
    {
        DBG ("[loadFile] createReaderFor failed! Maybe format not supported?");
    }
}
