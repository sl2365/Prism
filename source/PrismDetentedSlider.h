#pragma once

#include <JuceHeader.h>
#include "CentreDetent.h"
#include "SmoothKnobTravel.h"
#include <algorithm>
#include <functional>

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
    // Call after the attachment has installed its exact parameter range.
    // Explicit internal centres (e.g. 50 for a signed 0-100 MIX) use
    // setCentreDetent instead. Unipolar controls do not get a detent.
    void configureBipolarDetent()
    {
        const auto& range = getNormalisableRange();
        if (range.start < 0.0 && range.end > 0.0)
            setCentreDetent(0.0);
        else if (centreDetentEnabled)
        {
            centreDetentEnabled = false;
            getProperties().set("hasCentreDetent", false);
            repaint();
        }
    }

    // GUI travel only: the APVTS parameter's original range, normalized
    // automation, defaults, quantization and preset values are unchanged.
    void configureSmoothTravel(const juce::RangedAudioParameter& parameter)
    {
        smoothTravelEnabled=false;
        const auto range = parameter.getNormalisableRange();
        if (range.skew == 1.0f || range.symmetricSkew || range.end <= range.start)
            return;
        const double midpoint = range.convertFrom0to1(0.5f);
        const double k = dca::knobTravel::curvature((midpoint - range.start) / (range.end - range.start));
        auto smooth = juce::NormalisableRange<double>(range.start, range.end,
            [k](double lo, double hi, double p) { return lo + (hi - lo) * dca::knobTravel::fromPosition(p, k); },
            [k](double lo, double hi, double v) { return dca::knobTravel::toPosition((v - lo) / (hi - lo), k); },
            [range](double, double, double v) { return static_cast<double>(range.snapToLegalValue(static_cast<float>(v))); });
        smooth.interval = range.interval;
        const auto original = getValue();
        setNormalisableRange(std::move(smooth));
        setValue(original, juce::dontSendNotification);
        smoothTravelEnabled = true;
    }

    float animationPosition(const juce::RangedAudioParameter* parameter, float position) const
    {
        return smoothTravelEnabled && parameter != nullptr
            ? static_cast<float>(getNormalisableRange().convertTo0to1(parameter->getNormalisableRange().convertFrom0to1(position)))
            : position;
    }

    void setCentreDetent(double value)
    {
        const auto& range = getNormalisableRange();
        const double tolerance = (range.end - range.start) * dca::centreDetent::positionEpsilon;
        centreDetentEnabled = value > range.start && value < range.end
            && std::abs(range.snapToLegalValue(value) - value) <= tolerance;
        centreDetentValue = value;
        getProperties().set("hasCentreDetent", centreDetentEnabled);
        getProperties().set("centreDetentValue", value);
        repaint();
    }

    double snapValue(double attemptedValue, DragMode dragMode) override
    {
        // JUCE also calls snapValue for typed values, with notDragging.
        // Enable snapping for that mode only within a real wheel event.
        if (!centreDetentEnabled || (dragMode == notDragging && !wheelGesture))
            return attemptedValue;

        const auto& range = getNormalisableRange();
        const auto interaction = wheelGesture ? dca::centreDetent::Interaction::wheel
            : fineDrag ? dca::centreDetent::Interaction::fineDrag
                       : dca::centreDetent::Interaction::drag;
        return dca::centreDetent::snap(
            attemptedValue, centreDetentValue,
            range.convertTo0to1(getValue()),
            range.convertTo0to1(std::clamp(attemptedValue, range.start, range.end)),
            range.convertTo0to1(centreDetentValue), interaction);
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
        fineDrag = event.mods.isLeftButtonDown() && event.mods.isShiftDown();
        if (fineDrag)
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
        fineDrag = false;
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
        // Commit pending typed text before scoping the wheel-only detent.
        // The native wheel keeps its legal steps and begin/end host gestures.
        if (centreDetentEnabled && isEnabled() && !event.mods.isAnyMouseButtonDown()
            && (adjusted.deltaX != 0.0f || adjusted.deltaY != 0.0f))
            hideTextBox(false);
        const juce::ScopedValueSetter<bool> wheelScope(wheelGesture, true);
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
    double centreDetentValue = 0.0;
    bool smoothTravelEnabled = false;
    bool fineDrag = false;
    bool wheelGesture = false;
    bool centreDetentEnabled = false;
    bool middleResetGesture = false, outsideRotaryGesture = false;
    int normalDragSensitivity = 0;
};
