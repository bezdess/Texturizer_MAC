#pragma once
#include "Theme.h"

// Shown when the texture folder cannot be found: the exact wording the user asked for, plus Choose / Retry / Dismiss.
class PackPrompt : public juce::Component {
public:
    PackPrompt();
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void setLookedFor(const juce::File&);

    std::function<void()> onChoose, onRetry, onDismiss;

private:
    juce::Rectangle<float> panel, bChoose, bRetry, bDismiss;
    juce::String lookedFor;
};
