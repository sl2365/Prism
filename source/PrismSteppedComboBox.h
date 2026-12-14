#pragma once
#include <JuceHeader.h>
#include <cmath>

class SteppedComboBox final : public juce::ComboBox
{
public:
    void mouseWheelMove(const juce::MouseEvent&,
                        const juce::MouseWheelDetails& wheel) override
    {
        if (! isEnabled() || getNumItems() <= 0
            || std::abs(wheel.deltaY) < 0.0001f)
            return;
        const int direction = wheel.deltaY > 0.0f ? -1 : 1;
        const auto now = juce::Time::getMillisecondCounter();
        if (direction == lastWheelDirection
            && now - lastWheelTimeMs < 100u)
            return;
        lastWheelDirection = direction;
        lastWheelTimeMs = now;
        const int current = getSelectedItemIndex();
        const int next = current < 0
            ? (direction > 0 ? 0 : getNumItems() - 1)
            : juce::jlimit(0, getNumItems() - 1, current + direction);
        if (next != getSelectedItemIndex())
            setSelectedItemIndex(next, juce::sendNotificationSync);
    }
private:
    juce::uint32 lastWheelTimeMs = 0;
    int lastWheelDirection = 0;
};

