#pragma once
#include <JuceHeader.h>
#include <functional>

class ParameterDragLabel final : public juce::Label
{
public:
    std::function<juce::String()> parameterIdProvider;
    bool dragHandleOnly = false;
    bool dragHandleRight = false;
    bool fixedCaptionWidth = false;
    void setTargetAppearance(bool assigned, juce::Colour accent);
    void refreshThemeColour();
    void paint(juce::Graphics&) override;
    void mouseDrag(const juce::MouseEvent&) override;
private:
    bool targetAssigned = false;
    juce::Colour targetAccent { 0xff34d6c6 };
};
