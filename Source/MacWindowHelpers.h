/*
  ==============================================================================

    MacWindowHelpers.h
    Created: 17 Dec 2025 12:21:24am
    Author:  Riddle Ling

  ==============================================================================
*/

#pragma once

#if JUCE_MAC

// nsViewHandle 會是 JUCE peer 的 native handle（實際上是 NSView*）
void juceSetWindowAppIcon (void* nsViewHandle);

#endif
