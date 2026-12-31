#pragma once
#include "PluginProcessor.h"
#include "PrismDetentedSlider.h"
#include "PrismParameterDragLabel.h"
#include "PrismSteppedComboBox.h"
#include "SortedChoiceAttachment.h"

// One reusable, message-thread-only panel. Bind directly to the selected
// point's existing APVTS parameters; the graph never maintains a second value.
class PrismEQPointPanel final : public juce::Component
{
public:
    static constexpr int panelWidth = 295, tiltWidth = 356, killWidth = 234, panelHeight = 80, dynamicHeight = 138;
    int desiredWidth() const noexcept { return killVisible ? killWidth : tiltVisible ? tiltWidth : panelWidth; }
    int desiredHeight() const noexcept { return dynamicsVisible ? dynamicHeight : panelHeight; }
    bool setDynamicVisible(bool visible)
    {
        if (dynamicsVisible == visible) return false;
        dynamicsVisible = visible;
        for (size_t i=0;i<dynamicKnobs.size();++i)
        {
            if (!visible) dynamicKnobs[i].hideTextBox(false);
            dynamicKnobs[i].setVisible(visible); dynamicLabels[i].setVisible(visible);
        }
        return true;
    }
    PrismEQPointPanel(PrismAudioProcessor& p, std::function<void(const juce::String&)> help,
                      std::function<void(int)> toggle, std::function<void(int)> remove, std::function<void()> close,
                      std::function<void(int, juce::Component&)> killMenu, std::function<void(int)> solo)
        : processor(p), showHelp(std::move(help)), togglePoint(std::move(toggle)), deletePoint(std::move(remove)), closePanel(std::move(close))
    {
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            auto& knob = knobs[i]; auto& label = labels[i];
            knob.setName(captions[i]); knob.setTooltip(helps[i]);
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 61, 14);
            knob.setMouseDragSensitivity(80);
            knob.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff8d949e).brighter(0.18f));
            knob.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            knob.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            // Dynamic point colour, not a factory-theme colour.
            knob.getProperties().set("themeHsl", true);
            label.setName(captions[i]); label.setText(captions[i], juce::dontSendNotification);
            label.setTooltip(helps[i]); label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
            label.setColour(juce::Label::textColourId, juce::Colour(0xff8d949e));
            label.setInterceptsMouseClicks(true, false);
            label.parameterIdProvider = [this, i] { return bound < 0 ? juce::String() : processor.pointId(bound, fields[i]); };
            label.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            knob.onValueChange = [this, i] { if (knobs[i].isShowing() && knobs[i].isMouseOverOrDragging()) showHelp(helps[i]); };
            addAndMakeVisible(knob); addAndMakeVisible(label);
        }
        for (size_t i=0;i<dynamicKnobs.size();++i)
        {
            auto& knob=dynamicKnobs[i]; auto& label=dynamicLabels[i];
            knob.setName(dynamicCaptions[i]); knob.setTooltip(dynamicHelp[i]);
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,55,14);
            knob.setMouseDragSensitivity(80);
            knob.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xff8d949e).brighter(0.18f));
            knob.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
            knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
            knob.getProperties().set("themeHsl",true);
            label.setText(dynamicCaptions[i],juce::dontSendNotification);
            label.setTooltip(dynamicHelp[i]); label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(10.5f,juce::Font::bold)));
            label.setColour(juce::Label::textColourId,juce::Colour(0xff8d949e));
            knob.onValueChange=[this,i] { if (dynamicKnobs[i].isShowing() && dynamicKnobs[i].isMouseOverOrDragging()) showHelp(dynamicHelp[i]); };
            addChildComponent(knob); addChildComponent(label);
        }
        knobs[3].setVisible(false); labels[3].setVisible(false);
        power.setName("Power"); power.setTooltip("POWER | Enable or bypass this EQ point.");
        power.getProperties().set("statusLedOnly", true);
        power.getProperties().set("ledDiameter", 8.0f);
        power.getProperties().set("activeColour", juce::Colour(0xff82d16a).toString());
        power.setClickingTogglesState(false);
        power.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        power.onClick = [this] { if (bound >= 0) togglePoint(bound); };
        addAndMakeVisible(power);
        removeButton.setName("Delete");
        removeButton.setTooltip("DELETE | Remove this EQ point.");
        removeButton.setClickingTogglesState(false);
        removeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        removeButton.onClick = [this] { if (bound >= 0) deletePoint(bound); };
        addAndMakeVisible(removeButton);
        closeButton.setName("Close"); closeButton.setTooltip("CLOSE | Dismiss the point controls.");
        closeButton.setClickingTogglesState(false);
        closeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        closeButton.onClick = [this] { closePanel(); };
        addAndMakeVisible(closeButton);
        killButton.setName("Assign Kill"); killButton.setTooltip("KILL | Assign this point to a Kill switch.");
        killButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        killButton.setClickingTogglesState(false);
        killButton.onClick = [this, menu=std::move(killMenu)] { if (bound >= 0) menu(bound, killButton); };
        addAndMakeVisible(killButton);
        channelButton.setName("Channel"); channelButton.setTooltip("CHANNEL | Process Stereo, Left, Right, Mid or Side.");
        channelButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        channelButton.setClickingTogglesState(false);
        channelButton.onClick=[this] { showChannelMenu(); };
        addAndMakeVisible(channelButton);
        soloButton.setName("Solo"); soloButton.setTooltip("SOLO | Audition this point's frequency region and channel mode; Monitoring Mode allows multiple bands.");
        soloButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        soloButton.setClickingTogglesState(false);
        soloButton.onClick=[this, action=std::move(solo)] { if (bound>=0) action(bound); };
        addAndMakeVisible(soloButton);
        dynamicModeButton.setName("Dynamic EQ mode");
        dynamicModeButton.setTooltip("DYNAMIC | Cycle OFF, INT (main input) and EXT (external sidechain).");
        dynamicModeButton.setClickingTogglesState(false);
        dynamicModeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        dynamicModeButton.onClick=[this] { cycleDynamicMode(); };
        addChildComponent(dynamicModeButton);
        signalPartButton.setName("Signal Part");
        signalPartButton.setTooltip("SIGNAL PART | Cycle All, Transient (attacks) and Sustain (body); Kill overrides this weighting.");
        signalPartButton.setClickingTogglesState(false);
        signalPartButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        signalPartButton.onClick=[this] { cycleSignalPart(); };
        addChildComponent(signalPartButton);
        typeBox.setName("Filter type"); typeBox.setTooltip("TYPE | Select the EQ filter shape.");
        // Alphabetical type display with stable item IDs. Kill retains its three boundary modes.
        for (int i : {0,6,4,2,8,3,1,5,7}) typeBox.addItem(prismEq::filterNames[static_cast<size_t>(i)], i+1);
        killSlopeBox.setName("Kill slope"); killSlopeBox.setTooltip("SLOPE | Select the sharpness of the Kill range boundaries.");
        for (int i=0;i<static_cast<int>(prismEq::killBands::slopeNames.size());++i)
            killSlopeBox.addItem(prismEq::killBands::slopeNames[static_cast<size_t>(i)],i+1);
        for (auto* box : {&typeBox,&killSlopeBox})
        {
            box->getProperties().set("compactClosedCombo", true);
            box->setMouseCursor(juce::MouseCursor::PointingHandCursor);
            box->setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff24282e));
            box->setColour(juce::ComboBox::textColourId,juce::Colour(0xff8d949e).brighter(0.18f));
            box->setColour(juce::ComboBox::outlineColourId,juce::Colour(0xff343940));
            box->setColour(juce::ComboBox::arrowColourId,juce::Colour(0xffd2b84f));
            addAndMakeVisible(*box);
        }
        killSlopeBox.setVisible(false);
        for (size_t i=0;i<killKnobs.size();++i)
        {
            auto& knob=killKnobs[i]; auto& label=killLabels[i];
            knob.setName(killCaptions[i]); knob.setTooltip(killHelp[i]);
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,76,14);
            knob.setMouseDragSensitivity(80);
            knob.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xff8d949e).brighter(0.18f));
            knob.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
            knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
            knob.getProperties().set("themeHsl",true);
            label.setName(killCaptions[i]); label.setText(killCaptions[i],juce::dontSendNotification);
            label.setTooltip(killHelp[i]); label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(10.5f,juce::Font::bold)));
            label.setColour(juce::Label::textColourId,juce::Colour(0xff8d949e));
            label.setInterceptsMouseClicks(true,false);
            label.parameterIdProvider=[this,i]{return bound<0?juce::String():processor.pointId(bound,killFields[i]);};
            label.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            knob.onValueChange=[this,i]{if(killKnobs[i].isShowing() && killKnobs[i].isMouseOverOrDragging()) showHelp(killHelp[i]);};
            addChildComponent(knob); addChildComponent(label);
        }
    }
    void bind(int index, juce::Colour colour)
    {
        if (bound == index) return;
        closeTextEditors(false);
        // Disconnect before rebinding so no old point receives a new value.
        for (auto& attachment : attachments) attachment.reset();
        for (auto& attachment : dynamicAttachments) attachment.reset();
        for (auto& attachment:killAttachments) attachment.reset();
        typeAttachment.reset(); killSlopeAttachment.reset();
        bound = index; pointColour = colour;
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            auto& knob = knobs[i];
            const auto id = processor.pointId(index, fields[i]);
            knob.getProperties().set("midiLearnId", id);
            knob.setColour(juce::Slider::rotarySliderFillColourId, pointColour);
            attachments[i] = std::make_unique<SliderAttachment>(processor.parameters, id, knob);
            if(auto* parameter=processor.parameters.getParameter(id)) knob.configureSmoothTravel(*parameter);
            knob.configureBipolarDetent();
            knob.textFromValueFunction = [i](double value)
            {
                if (i == 0) return juce::String(value, 1) + " Hz";
                if (i == 1) return juce::String(value == 0.0 ? 0.0 : value, 2) + " dB";
                if (i == 3) return juce::String(value==0.0?0.0:value,1)+"%";
                if (i == 4) return juce::String(value,1)+" dB/oct";
                return juce::String(value, 2);
            };
            knob.valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue(); };
            knob.updateText();
            const auto* parameter = processor.parameters.getParameter(id);
            const auto initial = parameter->convertFrom0to1(parameter->getDefaultValue());
            knob.onInitReset = [this, i, initial] { knobs[i].setValue(initial, juce::sendNotificationSync); };
            knob.onSavedStateReset = [this, i, id]
            {
                if (const auto saved = processor.getSavedParameterValue(id))
                {
                    knobs[i].setValue(*saved, juce::sendNotificationSync);
                    return true;
                }
                return false;
            };
        }
        for (size_t i=0;i<dynamicKnobs.size();++i)
        {
            auto& knob=dynamicKnobs[i]; const auto id=processor.pointId(index,dynamicFields[i]);
            knob.getProperties().set("midiLearnId",id);
            knob.setColour(juce::Slider::rotarySliderFillColourId,pointColour);
            dynamicAttachments[i]=std::make_unique<SliderAttachment>(processor.parameters,id,knob);
            if(auto* parameter=processor.parameters.getParameter(id)) knob.configureSmoothTravel(*parameter);
            knob.configureBipolarDetent();
            knob.textFromValueFunction=[i](double value) { return juce::String(value==0.0?0.0:value,1)+(i<2?" dB":" ms"); };
            knob.valueFromTextFunction=[](const juce::String& text) { return text.getDoubleValue(); };
            knob.updateText();
            const auto* parameter=processor.parameters.getParameter(id);
            const auto initial=parameter->convertFrom0to1(parameter->getDefaultValue());
            knob.onInitReset=[this,i,initial] { dynamicKnobs[i].setValue(initial,juce::sendNotificationSync); };
            knob.onSavedStateReset=[this,i,id] { if (const auto saved=processor.getSavedParameterValue(id)) { dynamicKnobs[i].setValue(*saved,juce::sendNotificationSync); return true; } return false; };
        }
        power.getProperties().set("midiLearnId", processor.pointId(index, "Bypass"));
        power.getProperties().set("envDragId",processor.pointId(index,"Bypass"));
        const auto typeId = processor.pointId(index,"Type");
        typeBox.getProperties().set("midiLearnId",typeId);
        typeAttachment = std::make_unique<dca::SortedChoiceAttachment>(*processor.parameters.getParameter(typeId),typeBox);
        for (size_t i=0;i<killKnobs.size();++i)
        {
            auto& knob=killKnobs[i]; const auto id=processor.pointId(index,killFields[i]);
            knob.getProperties().set("midiLearnId",id); knob.setColour(juce::Slider::rotarySliderFillColourId,pointColour);
            killAttachments[i]=std::make_unique<SliderAttachment>(processor.parameters,id,knob);
            if(auto* parameter=processor.parameters.getParameter(id)) knob.configureSmoothTravel(*parameter);
            knob.configureBipolarDetent();
            knob.textFromValueFunction=[i](double value) { if (i==0 && value<=prismEq::minHz) return juce::String("DC"); if (i==1 && value>=prismEq::maxHz) return juce::String("Nyquist"); return juce::String(value,1)+" Hz"; };
            knob.valueFromTextFunction=[i](const juce::String& text) { if (i==0 && text.equalsIgnoreCase("DC")) return static_cast<double>(prismEq::minHz); if (i==1 && text.equalsIgnoreCase("Nyquist")) return static_cast<double>(prismEq::maxHz); return text.getDoubleValue(); };
            knob.updateText(); const auto* parameter=processor.parameters.getParameter(id);
            const auto initial=parameter->convertFrom0to1(parameter->getDefaultValue());
            knob.onInitReset=[this,i,initial]{killKnobs[i].setValue(initial,juce::sendNotificationSync);};
            knob.onSavedStateReset=[this,i,id]{if(const auto saved=processor.getSavedParameterValue(id)){killKnobs[i].setValue(*saved,juce::sendNotificationSync);return true;}return false;};
        }
        const auto killSlopeId=processor.pointId(index,"KillSlope");
        killSlopeBox.getProperties().set("midiLearnId",killSlopeId);
        killSlopeAttachment=std::make_unique<dca::SortedChoiceAttachment>(*processor.parameters.getParameter(killSlopeId),killSlopeBox);
        const auto channelId=processor.pointId(index,"Channel");
        channelButton.getProperties().set("midiLearnId",channelId);
        signalPartButton.getProperties().set("midiLearnId",processor.pointId(index,"Timing"));
        refreshChannelAndSolo();
        refreshTargets();
        repaint();
    }
    void closeTextEditors(bool discard)
    {
        for (auto& knob : knobs) knob.hideTextBox(discard);
        for (auto& knob : dynamicKnobs) knob.hideTextBox(discard);
        for (auto& knob : killKnobs) knob.hideTextBox(discard);
    }
    void refreshTargets()
    {
        if (bound < 0) return;
        for (int field = 0; field < 5; ++field)
        {
            const int choice = field==4 ? prismfx::sequencer::slopeTargetChoice(bound) : field==3 ? prismfx::sequencer::tiltTargetChoice(bound) : prismfx::sequencer::pointTargetChoice(bound, field);
            const int bank = processor.assignedSequencerBank(choice);
            labels[static_cast<size_t>(field)].setTargetAppearance(bank>=0||processor.isEnvelopeTargetAssigned(choice),bank>=0?processor.sequencerColour(bank):processor.envelopeColour());
            auto& knob=knobs[static_cast<size_t>(field)];
            auto& props=knob.getProperties();
            const auto id=processor.pointId(bound,fields[static_cast<size_t>(field)]);
            if(const auto value=processor.getSequencerAnimatedNormalised(choice))
            {
                const auto pos=knob.animationPosition(processor.parameters.getParameter(id),*value);
                if(!props.contains("animatedNormalised") || std::abs(static_cast<float>(props["animatedNormalised"])-pos)>0.0001f)
                { props.set("animatedNormalised",pos); knob.repaint(); }
            }
            else if(props.contains("animatedNormalised")) { props.remove("animatedNormalised"); knob.repaint(); }
        }
        for (size_t i=0;i<killLabels.size();++i)
        {
            const int bank=processor.assignedSequencerBank(prismfx::sequencer::killBoundaryTargetChoice(bound,static_cast<int>(i)));
            killLabels[i].setTargetAppearance(bank>=0||processor.isEnvelopeTargetAssigned(prismfx::sequencer::killBoundaryTargetChoice(bound,static_cast<int>(i))),bank>=0?processor.sequencerColour(bank):processor.envelopeColour());
            auto& props=killKnobs[i].getProperties();
            if (const auto v=processor.getSequencerAnimatedNormalised(processor.pointId(bound,killFields[i])))
            {
                const auto pos=killKnobs[i].animationPosition(processor.parameters.getParameter(processor.pointId(bound,killFields[i])),*v);
                if (!props.contains("animatedNormalised") || std::abs(static_cast<float>(props["animatedNormalised"])-pos)>0.0001f)
                { props.set("animatedNormalised",pos); killKnobs[i].repaint(); }
            }
            else if (props.contains("animatedNormalised")) { props.remove("animatedNormalised"); killKnobs[i].repaint(); }
        }
    }
    void refreshChannelAndSolo()
    {
        if (bound<0) return;
        auto* p=processor.parameters.getParameter(processor.pointId(bound,"Channel"));
        const int mode=std::clamp(juce::roundToInt(p->convertFrom0to1(p->getValue())),0,4);
        static constexpr const char* channelCaptions[]={"ST","LT","RT","MD","SD"};
        channelButton.setButtonText(channelCaptions[mode]);
        soloButton.setToggleState(processor.isSoloPoint(bound),juce::dontSendNotification);
        refreshDynamicMode();
        refreshSignalPart();
    }
    bool refreshFilterControls(prismEq::FilterType type, float slope, bool killed)
    {
        const bool showKill=type==prismEq::FilterType::kill;
        const bool showTilt=type==prismEq::FilterType::tilt;
        const bool sizeChanged=showTilt!=tiltVisible || showKill!=killVisible;
        if (sizeChanged)
        {
            closeTextEditors(false);
            tiltVisible=showTilt;killVisible=showKill;
            typeBox.setBounds(74,4,showKill?81:90,18);
            for(size_t i=0;i<knobs.size();++i) { const bool visible=!showKill && (i!=3 || showTilt);knobs[i].setVisible(visible);labels[i].setVisible(visible); }
            for(size_t i=0;i<killKnobs.size();++i){killKnobs[i].setVisible(showKill);killLabels[i].setVisible(showKill);}
        }
        killSlopeBox.setVisible(showKill);
        const bool gain = prismEq::usesGain(type), q = killed || prismEq::usesQ(type,slope);
        dynamicModeButton.setVisible(gain);
        signalPartButton.setVisible(!showKill);
        refreshDynamicMode();
        knobs[1].setEnabled(gain); labels[1].setEnabled(gain);
        knobs[2].setEnabled(q); labels[2].setEnabled(q);
        knobs[3].setEnabled(!killed); labels[3].setEnabled(!killed);
        return sizeChanged;
    }
    void setBypassed(bool bypassed)
    {
        // Toggle state stays editable; only the painted LED follows modulation.
        if(bound>=0)
        {
            const auto id=processor.pointId(bound,"Bypass");
            if(auto* param=processor.parameters.getParameter(id)) power.setToggleState(param->getValue()<0.5f,juce::dontSendNotification);
            const auto value=processor.getSequencerAnimatedNormalised(id);
            const juce::var display=value.has_value()?juce::var(*value<0.5f):juce::var();
            auto& props=power.getProperties();
            if(display.isVoid()) { if(props.contains("animatedToggleState")) { props.remove("animatedToggleState"); power.repaint(); } }
            else if(!props.contains("animatedToggleState")||props["animatedToggleState"]!=display) { props.set("animatedToggleState",display);power.repaint(); }
        }
        else power.setToggleState(!bypassed,juce::dontSendNotification);
    }
    // Resolve the outer control before its native text editor or label.
    juce::String helpForComponent(juce::Component* component)
    {
        for (auto* current = component; current != nullptr && current != this; current = current->getParentComponent())
        {
            for (size_t i = 0; i < knobs.size(); ++i)
                if (current == &knobs[i] || current == &labels[i]) return helps[i];
            for (size_t i=0;i<dynamicKnobs.size();++i) if (current==&dynamicKnobs[i] || current==&dynamicLabels[i]) return dynamicHelp[i];
            if (current == &power) return power.getTooltip();
            if (current == &removeButton) return removeButton.getTooltip();
            if (current == &closeButton) return closeButton.getTooltip();
            if (current == &killButton) return killButton.getTooltip();
            if (current == &typeBox) return typeBox.getTooltip();
            if (current == &killSlopeBox) return killSlopeBox.getTooltip();
            for (size_t i=0;i<killKnobs.size();++i) if (current==&killKnobs[i] || current==&killLabels[i]) return killHelp[i];
            if (current == &channelButton) return channelButton.getTooltip();
            if (current == &soloButton) return soloButton.getTooltip();
            if (current == &dynamicModeButton) return dynamicModeButton.getTooltip();
            if (current == &signalPartButton) return signalPartButton.getTooltip();
        }
        return {};
    }
    bool hasManualPosition() const noexcept { return manualPosition; }
    void resetManualPosition() noexcept { manualPosition = false; titleDragging = false; }
    void setMovementArea(juce::Rectangle<int> area) noexcept { movementArea = area; }
    void clampPosition(juce::Point<int> desired)
    {
        const int right = juce::jmax(movementArea.getX(), movementArea.getRight() - desiredWidth());
        const int bottom = juce::jmax(movementArea.getY(), movementArea.getBottom() - desiredHeight());
        setBounds(juce::jlimit(movementArea.getX(), right, desired.x),
                  juce::jlimit(movementArea.getY(), bottom, desired.y), desiredWidth(), desiredHeight());
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        const bool title = titleBounds().contains(e.getPosition());
        setMouseCursor(title ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        if (title) showHelp("POINT | Drag the title to move the point controls.");
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        titleDragging = e.mods.isLeftButtonDown() && titleBounds().contains(e.getPosition());
        if (titleDragging) titleGrab = e.getPosition();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!titleDragging || getParentComponent() == nullptr) return;
        manualPosition = true;
        clampPosition(e.getEventRelativeTo(getParentComponent()).getPosition() - titleGrab);
    }
    void mouseUp(const juce::MouseEvent&) override { titleDragging = false; }
    // Child sliders/ComboBoxes handle their own wheel gestures. Consume all
    // unhandled ones here (DYN, icon buttons, captions and panel background)
    // instead of forwarding them to the graph underneath.
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}
    void resized() override
    {
        constexpr int edge=4, button=18;
        power.setBounds(edge,edge,button,button);
        killButton.setBounds(edge,edge+button+edge,button,button);
        closeButton.setBounds(desiredWidth()-edge-button,edge,button,button);
        removeButton.setBounds(desiredWidth()-edge-button,panelHeight-edge-button,button,button);
        channelButton.setBounds(edge,panelHeight-edge-button,button,button);
        soloButton.setBounds(desiredWidth()-edge-button,edge+button+edge,button,button);
        typeBox.setBounds(74,4,90,18);
        dynamicModeButton.setBounds(166,4,44,18);
        signalPartButton.setBounds(212,4,59,18);
        killSlopeBox.setBounds(157,4,53,18);
        if(killVisible) typeBox.setBounds(74,4,81,18);
        // Kill keeps its original two centred controls; conventional types add one rotary column.
        for(int i=0;i<2;++i) { const int x=41+76*i;killLabels[static_cast<size_t>(i)].setBounds(x,24,76,13);killKnobs[static_cast<size_t>(i)].setBounds(x,38,76,40); }
        for (int i = 0; i < 5; ++i)
        {
            const int column=i==3?4:i==4?3:i;
            const int x = 24 + 61 * column;
            labels[static_cast<size_t>(i)].setBounds(x, 24, 61, 13);
            knobs[static_cast<size_t>(i)].setBounds(x, 38, 61, 40);
        }
        for (int i=0;i<4;++i)
        {
            const int x=(desiredWidth()-220)/2+55*i;
            dynamicLabels[static_cast<size_t>(i)].setBounds(x,82,55,13);
            dynamicKnobs[static_cast<size_t>(i)].setBounds(x,96,55,40);
        }
    }
    void paint(juce::Graphics& g) override
    {
        const auto& palette = processor.componentPalette();
        const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(prismTheme::colour(palette, prismTheme::panel));
        g.fillRoundedRectangle(bounds, 4.0f);
        g.setColour(prismTheme::colour(palette, prismTheme::effectAccent));
        g.drawRoundedRectangle(bounds, 4.0f, 1.0f);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.setColour(pointColour);
        g.drawText("POINT " + juce::String(bound+1), titleBounds(), juce::Justification::centredLeft);
    }
private:
    static juce::Rectangle<int> titleBounds() noexcept { return {24, 4, 48, 18}; }
    bool manualPosition = false, titleDragging = false;
    juce::Point<int> titleGrab;
    juce::Rectangle<int> movementArea;
    void showChannelMenu()
    {
        if (bound<0) return;
        const int index=bound;
        auto* p=processor.parameters.getParameter(processor.pointId(index,"Channel"));
        const int mode=juce::roundToInt(p->convertFrom0to1(p->getValue()));
        juce::PopupMenu m; m.setLookAndFeel(&getLookAndFeel());
        for (int i : {1,3,2,4,0}) m.addItem(i+1,prismEq::channelNames[static_cast<size_t>(i)],true,i==mode);
        juce::Component::SafePointer<PrismEQPointPanel> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&channelButton),[safe,index](int result)
        {
            if (safe==nullptr || result<1 || result>5 || safe->bound!=index || !safe->isShowing()) return;
            auto* p=safe->processor.parameters.getParameter(safe->processor.pointId(index,"Channel"));
            p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(result-1))); p->endChangeGesture();
            safe->refreshChannelAndSolo();
        });
    }
    // Direct shortcut for the existing Signal Part choice; no separate UI state.
    void refreshSignalPart()
    {
        if (bound<0) return;
        const auto* p=processor.parameters.getParameter(processor.pointId(bound,"Timing"));
        const int mode=std::clamp(juce::roundToInt(p->convertFrom0to1(p->getValue())),0,2);
        static constexpr const char* signalPartCaptions[]={"ALL","TRANSIENT","SUSTAIN"};
        signalPartButton.setButtonText(signalPartCaptions[mode]);
        signalPartButton.setToggleState(mode!=0,juce::dontSendNotification);
    }
    void cycleSignalPart()
    {
        if (bound<0) return;
        const auto* type=processor.parameters.getParameter(processor.pointId(bound,"Type"));
        if (static_cast<prismEq::FilterType>(juce::roundToInt(type->convertFrom0to1(type->getValue())))==prismEq::FilterType::kill) return;
        auto* p=processor.parameters.getParameter(processor.pointId(bound,"Timing"));
        const int mode=std::clamp(juce::roundToInt(p->convertFrom0to1(p->getValue())),0,2);
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>((mode+1)%3)));
        p->endChangeGesture();
        refreshSignalPart();
        showHelp(signalPartButton.getTooltip());
    }
    // A UI-only three-state selector for the existing two host parameters.
    void refreshDynamicMode()
    {
        if (bound<0) return;
        const auto* dynamic=processor.parameters.getParameter(processor.pointId(bound,"Dynamic"));
        const auto* external=processor.parameters.getParameter(processor.pointId(bound,"External"));
        const bool active=dynamic->getValue()>=0.5f;
        const bool ext=external->getValue()>=0.5f;
        dynamicModeButton.setButtonText(!active?"DYN OFF":(ext?"DYN EXT":"DYN INT"));
        dynamicModeButton.setToggleState(active,juce::dontSendNotification);
    }
    void cycleDynamicMode()
    {
        if (bound<0) return;
        const auto* type=processor.parameters.getParameter(processor.pointId(bound,"Type"));
        if (!prismEq::usesGain(static_cast<prismEq::FilterType>(juce::roundToInt(type->convertFrom0to1(type->getValue()))))) return;
        auto* dynamic=processor.parameters.getParameter(processor.pointId(bound,"Dynamic"));
        auto* external=processor.parameters.getParameter(processor.pointId(bound,"External"));
        const bool active=dynamic->getValue()>=0.5f;
        const bool ext=external->getValue()>=0.5f;
        const auto write=[](juce::RangedAudioParameter* parameter,bool value)
        {
            const float next=value?1.0f:0.0f;
            if (parameter->getValue()==next) return;
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(next);
            parameter->endChangeGesture();
        };
        if (!active) { write(external,false); write(dynamic,true); }
        else if (!ext) write(external,true);
        else write(dynamic,false);
        refreshDynamicMode();
        showHelp(dynamicModeButton.getTooltip());
    }
    // The boxed LED deliberately has the same full-button hit area as the icons.
    class PowerToggle final : public juce::ToggleButton
    {
    public:
        void paintButton(juce::Graphics& g, bool hovered, bool pressed) override
        {
            juce::ToggleButton::paintButton(g,hovered,pressed);
            g.setColour(prismTheme::ink(*this,juce::Colour(0xff343940)));
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f),3.0f,1.0f);
        }
    };
    class IconButton final : public juce::ToggleButton
    {
    public:
        explicit IconButton(int icon) : kind(icon) {}
        void paintButton(juce::Graphics& g, bool hovered, bool pressed) override
        {
            const auto r = getLocalBounds().toFloat().reduced(0.5f);
            g.setColour(prismTheme::ink(*this, juce::Colour(0xff343940)));
            g.drawRoundedRectangle(r, 3.0f, 1.0f);
            const auto ink = kind == 1 ? juce::Colour(0xffd96b72) : prismTheme::ink(*this, juce::Colour(0xff8d949e));
            g.setColour(ink.withAlpha(pressed ? 0.65f : (hovered ? 1.0f : 0.85f)));
            if (kind == 1)
            {
                const auto c = r.getCentre();
                g.drawLine(c.x-5, c.y-3, c.x+5, c.y-3, 1.2f);
                g.drawLine(c.x-2, c.y-5, c.x+2, c.y-5, 1.2f);
                g.drawRoundedRectangle(c.x-3.5f, c.y-2, 7.0f, 7.0f, 1.0f, 1.2f);
                g.drawLine(c.x, c.y-0.5f, c.x, c.y+3.0f, 1.0f);
            }
            else if (kind == 2)
            {
                g.setFont(juce::FontOptions(10.5f,juce::Font::bold));
                g.drawText("K",getLocalBounds(),juce::Justification::centred);
            }
            else if (kind == 3)
            {
                g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
                g.drawText(getButtonText(),getLocalBounds(),juce::Justification::centred);
            }
            else if (kind == 5)
            {
                if (getToggleState()) g.setColour(prismTheme::ink(*this,juce::Colour(0xffd2b84f)));
                g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
                g.drawText(getButtonText(),getLocalBounds(),juce::Justification::centred);
            }
            else if (kind == 4)
            {
                if (getToggleState()) g.setColour(prismTheme::ink(*this,juce::Colour(0xffd2b84f)));
                const auto c=r.getCentre();
                juce::Path headband;
                headband.startNewSubPath(c.x-5,c.y+1);
                headband.cubicTo(c.x-5,c.y-7,c.x+5,c.y-7,c.x+5,c.y+1);
                g.strokePath(headband,juce::PathStrokeType(1.2f));
                g.fillRoundedRectangle(c.x-5.5f,c.y,3.0f,5.0f,0.7f);
                g.fillRoundedRectangle(c.x+2.5f,c.y,3.0f,5.0f,0.7f);
            }
            else
            {
                const auto cross = r.reduced(5.0f);
                g.drawLine(cross.getX(), cross.getY(), cross.getRight(), cross.getBottom(), 1.6f);
                g.drawLine(cross.getRight(), cross.getY(), cross.getX(), cross.getBottom(), 1.6f);
            }
        }
    private:
        int kind;
    };
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    static constexpr std::array<const char*, 5> fields {{ "Frequency", "Gain", "Q", "Tilt", "Slope" }};
    static constexpr std::array<const char*, 5> captions {{ "FREQ", "GAIN", "Q", "TILT", "SLOPE" }};
    static constexpr std::array<const char*, 5> helps {{ "FREQUENCY | Centre frequency of this EQ point.",
        "GAIN | Boost or cut at the centre frequency.", "Q | Width of the affected frequency region.", "TILT | Move opposing boost and cut regions through one another without changing their gain settings.", "SLOPE | Continuously adjust nominal filter order and edge steepness." }};
    static constexpr std::array<const char*,4> dynamicFields {{"Threshold","Range","Attack","Release"}};
    static constexpr std::array<const char*,4> dynamicCaptions {{"THRESH","RANGE","ATTACK","RELEASE"}};
    static constexpr std::array<const char*,4> dynamicHelp {{"THRESHOLD | Detector level in dBFS above which dynamic gain changes.","RANGE | Maximum signed dynamic boost or cut.","ATTACK | Detector response to rising input level.","RELEASE | Detector return as input level falls."}};
    static constexpr std::array<const char*,2> killFields{{"KillLow","KillHigh"}};
    static constexpr std::array<const char*,2> killCaptions{{"LOW","HIGH"}};
    static constexpr std::array<const char*,2> killHelp{{"LOW | Lower Kill boundary; minimum extends to DC.","HIGH | Upper Kill boundary; maximum extends to Nyquist."}};
    bool dynamicsVisible=false,tiltVisible=false,killVisible=false;
    PrismAudioProcessor& processor;
    std::function<void(const juce::String&)> showHelp;
    std::function<void(int)> togglePoint, deletePoint;
    std::function<void()> closePanel;
    int bound = -1;
    juce::Colour pointColour;
    std::array<PrismDetentedSlider, 5> knobs;
    std::array<PrismDetentedSlider,4> dynamicKnobs;
    std::array<juce::Label,4> dynamicLabels;
    std::array<ParameterDragLabel, 5> labels;
    PowerToggle power;
    IconButton removeButton { 1 }, closeButton { 0 }, killButton { 2 }, channelButton { 3 }, soloButton { 4 }, dynamicModeButton { 5 }, signalPartButton { 5 };
    std::array<PrismDetentedSlider,2> killKnobs;
    std::array<ParameterDragLabel,2> killLabels;
    SteppedComboBox typeBox, killSlopeBox;
    std::unique_ptr<dca::SortedChoiceAttachment> typeAttachment, killSlopeAttachment;
    // Destroy attachments before their sliders.
    std::array<std::unique_ptr<SliderAttachment>, 5> attachments;
    std::array<std::unique_ptr<SliderAttachment>,4> dynamicAttachments;
    std::array<std::unique_ptr<SliderAttachment>,2> killAttachments;
};
