/*
  ==============================================================================

    This file contains the basic startup code for a JUCE application.

  ==============================================================================
*/

#include <JuceHeader.h>
#include "MainComponent.h"

#if JUCE_WINDOWS
 #include <winrt/base.h>
#endif

// 自己定義一組 Command ID
namespace CommandIDs
{
    enum
    {
        about = 0x2000
    };
}

//==============================================================================
class AudioPlayerApplication  : public juce::JUCEApplication
{
public:
    //==============================================================================
    AudioPlayerApplication() {}

    const juce::String getApplicationName() override       { return ProjectInfo::projectName; }
    const juce::String getApplicationVersion() override    { return ProjectInfo::versionString; }
    bool moreThanOneInstanceAllowed() override             { return true; }

    //==============================================================================
    void initialise (const juce::String& commandLine) override
    {
        // This method is where you should put your application's initialisation code..
        
       #if JUCE_WINDOWS
        // 只在 Windows 上，先把主 thread 設成 STA
        try
        {
            winrt::init_apartment (winrt::apartment_type::single_threaded);
        }
        catch (...)
        {
            // 如果已經被別的程式庫用不同模式初始化，這裡可能丟例外
            // 你可以先這樣吃掉，之後如果要嚴格檢查再改
        }
       #endif

        mainWindow.reset (new MainWindow (getApplicationName()));
    }

    void shutdown() override
    {
        // Add your application's shutdown code here..

        mainWindow = nullptr; // (deletes our window)
    }

    //==============================================================================
    void systemRequestedQuit() override
    {
        // This is called when the app is being asked to quit: you can ignore this
        // request and let the app carry on running, or call quit() to allow the app to close.
        quit();
    }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        // When another instance of the app is launched while this one is running,
        // this method is invoked, and the commandLine parameter tells you what
        // the other instance's command-line arguments were.
    }

    //==============================================================================
    /*
        This class implements the desktop window that contains an instance of
        our MainComponent class.
    */
    class MainWindow    : public juce::DocumentWindow,
                          public juce::MenuBarModel,
                          public juce::ApplicationCommandTarget
    {
    public:
        MainWindow (juce::String name)
            : DocumentWindow (name,
                              juce::Desktop::getInstance().getDefaultLookAndFeel()
                                                          .findColour (juce::ResizableWindow::backgroundColourId),
                              DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);

           #if JUCE_IOS || JUCE_ANDROID
            setFullScreen (true);
           #else
            setResizable (true, true);
            centreWithSize (getWidth(), getHeight());
           #endif
            
            //=== About / Menu 相關設定 ==========================================
            commandManager.registerAllCommandsForTarget (this);
            commandManager.setFirstCommandTarget (this);
            setApplicationCommandManagerToWatch (&commandManager);
            
           #if JUCE_MAC
            // 把「About」加到 Apple menu 的最上方
            juce::PopupMenu extraApple;
            extraApple.addCommandItem (&commandManager, CommandIDs::about);

            juce::MenuBarModel::setMacMainMenu (this, &extraApple);
           #endif

            setVisible (true);
        }
        
        ~MainWindow() override
        {
           #if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu (nullptr);
           #endif
        }

        void closeButtonPressed() override
        {
            // This is called when the user tries to close this window. Here, we'll just
            // ask the app to quit when this happens, but you can change this to do
            // whatever you need.
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

        /* Note: Be careful if you override any DocumentWindow methods - the base
           class uses a lot of them, so by overriding you might break its functionality.
           It's best to do all your work in your content component instead, but if
           you really have to override any DocumentWindow methods, make sure your
           subclass also calls the superclass's method.
        */
        
        //==============================================================================
        // MenuBarModel
        //==============================================================================
        juce::StringArray getMenuBarNames() override
        {
            return {};  // 回傳空 → 不顯示任何自訂 menu
        }

        juce::PopupMenu getMenuForIndex (int topLevelMenuIndex,
                                         const juce::String& /*menuName*/) override
        {
            return {};
        }

        void menuItemSelected (int /*menuItemID*/,
                               int /*topLevelMenuIndex*/) override
        {
            // 不用管，指令由 ApplicationCommandTarget::perform 處理
        }
        
        //==============================================================================
        // ApplicationCommandTarget
        //==============================================================================
        juce::ApplicationCommandTarget* getNextCommandTarget() override
        {
            // 如果之後要讓 MainComponent 也收 command，可以在這裡回傳它
            return nullptr;
        }

        void getAllCommands (juce::Array<juce::CommandID>& commands) override
        {
            // 告訴 CommandManager：支援哪些 command
            commands.add (CommandIDs::about);
        }

        void getCommandInfo (juce::CommandID commandID,
                             juce::ApplicationCommandInfo& result) override
        {
            if (commandID == CommandIDs::about)
            {
                auto* app = juce::JUCEApplication::getInstance();
                juce::String appName    = app ? app->getApplicationName()    : "AudioPlayer";
                juce::String description = "Show information about this app";

                result.setInfo ("About " + appName,
                                description,
                                "General",
                                0);

                // 不特別設定快捷鍵，macOS 自己會有 About 的慣例
            }
        }

        bool perform (const InvocationInfo& info) override
        {
            if (info.commandID == CommandIDs::about)
            {
                showAboutDialog();
                return true;
            }

            return false;
        }

    private:
        juce::ApplicationCommandManager commandManager;
        
        void showAboutDialog()
        {
            auto* app = juce::JUCEApplication::getInstance();
            juce::String appName    = app ? app->getApplicationName()    : "AudioPlayer";
            juce::String appVersion = app ? app->getApplicationVersion() : juce::String();

            juce::String text;
            text << appName << "\n"
                 << "Version " << appVersion << "\n\n"
                 << "© 2025 Wei-Cheng Ling\n"
                 << "Built with JUCE.";
            
            juce::AlertWindow::showMessageBoxAsync (
                juce::AlertWindow::NoIcon,
                "About " + appName,
                text);
        }
        
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

//==============================================================================
// This macro generates the main() routine that launches the app.
START_JUCE_APPLICATION (AudioPlayerApplication)
