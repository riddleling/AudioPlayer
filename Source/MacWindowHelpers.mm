/*
  ==============================================================================

    MacWindowHelpers.mm.cpp
    Created: 17 Dec 2025 12:21:58am
    Author:  Riddle Ling

  ==============================================================================
*/

#include "MacWindowHelpers.h"

#include <JuceHeader.h>

#if JUCE_MAC

#import <Cocoa/Cocoa.h>

void juceSetWindowAppIcon (void* nsViewHandle)
{
    @autoreleasepool
    {
        if (nsViewHandle == nullptr)
            return;

        // JUCE 的 getNativeHandle() 在 macOS 上回傳 NSView*
        NSView* view = (__bridge NSView*) nsViewHandle;
        if (view == nil)
            return;

        NSWindow* window = view.window;
        if (window == nil)
            return;

        // 先拿 App bundle 路徑，當作預設
        NSBundle* bundle     = [NSBundle mainBundle];
        NSString* nsPath = [bundle bundlePath];

        if (nsPath == nil || [nsPath length] == 0)
            return;

        NSURL* url = [NSURL fileURLWithPath: nsPath];
        [window setRepresentedURL:url];

        // icon 永遠用 App icon
        NSImage* appIcon = [NSApp applicationIconImage];
        if (appIcon == nil)
            appIcon = [NSImage imageNamed:NSImageNameApplicationIcon];

        if (appIcon == nil)
            return;

        NSButton* docIconButton =
            [window standardWindowButton:NSWindowDocumentIconButton];

        if (docIconButton != nil)
        {
            [docIconButton setImage:appIcon];
            [docIconButton setHidden:NO];
        }
    }
}

#endif
