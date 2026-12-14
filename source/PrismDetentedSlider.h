#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <functional>

// Shared native rotary interaction for the main editor and contextual EQ.
class PrismDetentedSlider final : public juce::Slider
{
public:
    static bool isRotary(juce::Slider::SliderStyle style) noexcept
    {
        return style == juce::Slider::Rotary || style == juce::Slider::RotaryHorizontalDrag
            || style == juce::Slider::RotaryVerticalDrag || style == juce::Slider::RotaryHorizontalVerticalDrag;
    }
    static float rotaryRadius(int width, int height, const juce::Slider& slider) noexcept
    {
        const float extent = static_cast<float>(juce::jmin(width, height));
        const float standard = extent * 0.40f + 2.0f;
        return juce::jmax(0.0f, static_cast<bool>(slider.getProperties().getWithDefault("afterglowTopBarKnob", false))
            ? juce::jmin(standard, extent * 0.5f - 2.0f) : standard);
    }
    static juce::Rectangle<float> rotaryHitBounds(juce::Rectangle<int> bounds, const juce::Slider& slider) noexcept
    {
        const float diameter = 2.0f * (rotaryRadius(bounds.getWidth(), bounds.getHeight(), slider) + 1.0f);
        return juce::Rectangle<float>(diameter, diameter).withCentre(bounds.toFloat().getCentre());
    }
    bool rotaryContains(juce::Point<float> pos)
    {
        const auto bounds = getLookAndFeel().getSliderLayout(*this).sliderBounds;
        if (bounds.isEmpty()) return false;
        const auto circle = rotaryHitBounds(bounds, *this);
        const auto delta = pos - circle.getCentre();
        const float radius = circle.getWidth() * 0.5f;
        return delta.x * delta.x + delta.y * delta.y <= radius * radius;
    }
    bool hitTest(int x, int y) override
    {
        if (!isRotary(getSliderStyle())) return juce::Slider::hitTest(x, y);
        const auto layout = getLookAndFeel().getSliderLayout(*this);
        // The numeric readout remains separately interactive for native text entry.
        if (getTextBoxPosition() != juce::Slider::NoTextBox && layout.textBoxBounds.contains(x, y)) return true;
        return rotaryContains({static_cast<float>(x), static_cast<float>(y)});
    }
    std::function<bool()> onSavedStateReset;
    std::function<void()> onInitReset;
    void setCentreDetent(double value, double radius)
    {
        centreDetent = value;
        detentRadius = juce::jmax(0.0, radius);
        centreDetentEnabled = true;
        getProperties().set("hasCentreDetent", true);
        getProperties().set("centreDetentValue", value);
    }
    double snapValue(double attemptedValue, DragMode dragMode) override
    {
        if (centreDetentEnabled && dragMode != notDragging
            && std::abs(attemptedValue - centreDetent) <= detentRadius)
            return centreDetent;
        return attemptedValue;
    }
    void mouseDown(const juce::MouseEvent& event) override
    {
        outsideRotaryGesture = isRotary(getSliderStyle()) && !rotaryContains(event.position);
        if (outsideRotaryGesture) return;
        middleResetGesture = event.mods.isMiddleButtonDown();
        if (middleResetGesture)
        {
            if (isEnabled() && onInitReset != nullptr)
                onInitReset();
            return;
        }
        // Latch precision for the gesture: changing the native drag
        // sensitivity halfway through an absolute drag would jump the value.
        if (normalDragSensitivity > 0)
            setMouseDragSensitivity(normalDragSensitivity);
        normalDragSensitivity = 0;
        if (event.mods.isLeftButtonDown() && event.mods.isShiftDown())
        {
            normalDragSensitivity = getMouseDragSensitivity();
            setMouseDragSensitivity(normalDragSensitivity * 5);
        }
        juce::Slider::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (!middleResetGesture && !outsideRotaryGesture)
            juce::Slider::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override
    {
        if (outsideRotaryGesture) { outsideRotaryGesture = false; return; }
        if (middleResetGesture)
        {
            middleResetGesture = false;
            return;
        }
        juce::Slider::mouseUp(event);
        if (normalDragSensitivity > 0)
        {
            setMouseDragSensitivity(normalDragSensitivity);
            normalDragSensitivity = 0;
        }
    }
    void mouseWheelMove(const juce::MouseEvent& event,
                        const juce::MouseWheelDetails& wheel) override
    {
        if (isRotary(getSliderStyle()) && !rotaryContains(event.position)) return;
        // Keep JUCE's native parameter gestures, range mapping and minimum
        // discrete increment; scale only the wheel movement.
        auto adjusted = wheel;
        if (event.mods.isShiftDown())
        {
            adjusted.deltaX *= 0.2f;
            adjusted.deltaY *= 0.2f;
        }
        juce::Slider::mouseWheelMove(event, adjusted);
    }
    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        if (isRotary(getSliderStyle()) && !rotaryContains(event.position)) return;
        if (!event.mods.isLeftButtonDown() || middleResetGesture || event.mods.isMiddleButtonDown() || event.mods.isRightButtonDown())
            return;
        if (onSavedStateReset != nullptr)
        {
            if (onSavedStateReset())
                return;
            if (onInitReset != nullptr)
            {
                onInitReset();
                return;
            }
        }
        juce::Slider::mouseDoubleClick(event);
    }
private:
    double centreDetent = 0.0;
    double detentRadius = 0.0;
    bool centreDetentEnabled = false;
    bool middleResetGesture = false, outsideRotaryGesture = false;
    int normalDragSensitivity = 0;
};

