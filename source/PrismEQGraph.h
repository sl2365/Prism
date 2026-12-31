#pragma once
#include "PluginProcessor.h"
#include "PrismEQPointPanel.h"
#include "PrismPianoKeyboard.h"
#include "PrismKillRangeEdit.h"
#include <functional>
#include <vector>

class PrismEQGraph final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PrismEQGraph(PrismAudioProcessor& p, std::function<void(const juce::String&)> help,
                 std::function<void(bool)> expandDisplay)
        : processor(p), showHelp(std::move(help)),
          pointPanel(p, showHelp, [this](int i) { togglePoint(i); }, [this](int i) { deletePoint(i); }, [this] { dismissPointControls(); }, [this](int i, juce::Component& anchor) { pointKillMenu(i,anchor); }, [this](int i) { toggleSolo(i); })
    {
        setName("EQ graph");
        setTooltip("EQ | Double-click to add a point; drag frequency and gain; scroll Q or Kill width; Ctrl-click multi-select; middle-click bypass or solo in Monitoring Mode; right-click options.");
        for (int i = 0; i < prismEq::pointCount; ++i)
        {
            auto& point = points[static_cast<size_t>(i)];
            point = {p.parameters.getParameter(p.pointId(i,"Created")), p.parameters.getParameter(p.pointId(i,"Bypass")),
                p.parameters.getParameter(p.pointId(i,"Frequency")), p.parameters.getParameter(p.pointId(i,"Gain")), p.parameters.getParameter(p.pointId(i,"Q")), p.parameters.getParameter(p.pointId(i,"Type")), p.parameters.getParameter(p.pointId(i,"Slope")), p.parameters.getParameter(p.pointId(i,"Channel")), p.parameters.getParameter(p.pointId(i,"Dynamic")), p.parameters.getParameter(p.pointId(i,"Tilt")), p.parameters.getParameter(p.pointId(i,"External")), p.parameters.getParameter(p.pointId(i,"Timing")),p.parameters.getParameter(p.pointId(i,"KillLow")),p.parameters.getParameter(p.pointId(i,"KillHigh")),p.parameters.getParameter(p.pointId(i,"KillSlope"))};
        }
        // Sidebar AMOUNT rotary, separate from MIX and OUT.
        for (size_t i=0;i<globalSliders.size();++i)
        {
            auto& knob=globalSliders[i]; auto& label=globalLabels[i];
            const auto id=juce::String(globalIds[i]);
            knob.setName(globalCaptions[i]); knob.setTooltip(globalHelp[i]);
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,60,14);
            knob.setMouseDragSensitivity(100);
            knob.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xffd2b84f));
            knob.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffb5bac0));
            knob.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
            knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
            knob.getProperties().set("midiLearnId",id);
            label.setName(globalCaptions[i]); label.setText(globalCaptions[i],juce::dontSendNotification);
            label.setTooltip(globalHelp[i]); label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(10.5f,juce::Font::bold)));
            label.setInterceptsMouseClicks(true,false); label.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            label.parameterIdProvider=[i]{return juce::String(globalIds[i]);};
            globalAttachments[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.parameters,id,knob);
            knob.textFromValueFunction=[](double v){return juce::String(v==0.0?0.0:v,1)+"%";};
            knob.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue();};
            const double initial=100.0;
            knob.setDoubleClickReturnValue(true,initial);
            knob.onInitReset=[this,i,initial]{globalSliders[i].setValue(initial,juce::sendNotificationSync);};
            knob.onSavedStateReset=[this,i,id]{if(const auto saved=processor.getSavedParameterValue(id)){globalSliders[i].setValue(*saved,juce::sendNotificationSync);return true;}return false;};
            knob.onValueChange=[this,i]{if(globalSliders[i].isMouseOverOrDragging()) showHelp(globalHelp[i]);};
            knob.configureBipolarDetent();
            knob.updateText(); amountPanel.addAndMakeVisible(knob); amountPanel.addAndMakeVisible(label);
        }
        amountPanel.setInterceptsMouseClicks(false,true);
        setupSpectrumControls();
        killHeader.setInterceptsMouseClicks(false, true);
        killMode.setName("Kill mode");
        killMode.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        killMode.setTooltip("KILL MODE | M: hold to reject; T: latch on press. Sequencer operation is unchanged.");
        killMode.onClick = [this] { changeKillMode(); };
        killHeader.addAndMakeVisible(killMode);
        const auto setupToolbar=[this](ToolbarToggle& b,const char* name,const char* help)
        {
            b.setName(name); b.setTooltip(help); b.setClickingTogglesState(true);
            b.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            b.getProperties().set("standardTextButton",true);
            b.getProperties().set("yellowActive",true);
            killHeader.addAndMakeVisible(b);
        };
        setupToolbar(moveAll,"Move all points","MOVE ALL | When lit, drag any point to move all created points together; only gain-capable points move vertically.");
        setupToolbar(monitorLatch,"Monitoring Mode","MONITOR MODE | Off: middle-click bypass. On: middle-click or use headphones to toggle band auditions; turn off to clear all.");
        setupToolbar(expandGraph,"Expand EQ Display","EXPAND EQ DISPLAY | Keep the full-height EQ when SEQ is hidden; SEQ temporarily shows the normal graph. Turn off to restore normal layout.");
        expandGraph.onClick=[this, expandDisplay=std::move(expandDisplay)]{
            if (expandDisplay) expandDisplay(expandGraph.getToggleState());
            showHelp(expandGraph.getTooltip());
        };
        moveAll.onClick=[this]{ showHelp(moveAll.getTooltip()); };
        monitorLatch.onClick=[this]{ if (!monitorLatch.getToggleState()) processor.setSoloPoint(-1); refresh(); showHelp(monitorLatch.getTooltip()); };
        invertEnabled = p.parameters.getParameter("killInvertEnabled");
        invertToggle = p.parameters.getParameter("killInvertToggle");
        invertButton.invertStyle = true;
        invertButton.setButtonText("INV");
        invertButton.setName("Kill Invert");
        invertButton.setTooltip("INV | Reverse the effective states of all assigned Kill switches.");
        invertButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        invertButton.setClickingTogglesState(false);
        invertButton.getProperties().set("standardTextButton", true);
        invertButton.getProperties().set("yellowActive", true);
        invertButton.getProperties().set("hasSequencerPower", true);
        invertButton.getProperties().set("hasInvertMode", true);
        invertButton.getProperties().set("midiLearnId", "killInvertEnabled");
        invertButton.onPress = [this] { pressInvert(); };
        invertButton.onRelease = [this] { processor.setKillInvertHeld(false); refresh(); };
        invertButton.onClick = [this] { if (read(invertToggle)>=0.5f) pressInvert(); };
        killHeader.addAndMakeVisible(invertButton);
        invertMode.setName("Kill Invert mode");
        invertMode.setClickingTogglesState(false);
        invertMode.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        invertMode.setTooltip("INV MODE | M: hold to invert; T: latch on press. Independent of Kill mode.");
        invertMode.getProperties().set("midiLearnId", "killInvertToggle");
        invertMode.onClick = [this] { changeInvertMode(); };
        invertButton.addAndMakeVisible(invertMode);
        invertDrag.dragHandleOnly = true;
        invertDrag.setFont(juce::Font(juce::FontOptions(10.5f,juce::Font::bold)));
        invertDrag.setJustificationType(juce::Justification::centred);
        invertDrag.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        invertDrag.parameterIdProvider = [] { return juce::String("killInvertEnabled"); };
        invertButton.addAndMakeVisible(invertDrag);
        for (int i = 0; i < prismEq::killCount; ++i)
        {
            auto& k = kills[static_cast<size_t>(i)];
            k.assignment = p.parameters.getParameter(p.killId(i,"Assignment"));
            k.enabled = p.parameters.getParameter(p.killId(i,"Enabled"));
            k.button.setName("Kill " + juce::String(i+1));
            k.button.setClickingTogglesState(false);
            k.button.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            k.button.getProperties().set("midiLearnId", p.killId(i,"Enabled"));
            k.button.onPress = [this,i] { pressKill(i); };
            k.button.onRelease = [this,i] { processor.setKillHeld(i,false); refresh(); };
            k.button.onClick = [this,i] { if (processor.isKillToggleMode()) pressKill(i); };
            k.button.onMenu = [this,i] { killMenu(i); };
            k.drag.dragHandleOnly = true;
            k.drag.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
            k.drag.setJustificationType(juce::Justification::centred);
            k.drag.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            k.drag.parameterIdProvider = [this,i] { return processor.killId(i,"Enabled"); };
            killHeader.addAndMakeVisible(k.button); killHeader.addAndMakeVisible(k.drag);
        }
        addChildComponent(pointPanel);
        refresh();
    }
    ~PrismEQGraph() override { processor.clearHeldPerformanceControls(); processor.setSoloPoint(-1); processor.spectrumCapture().setEnabled(false); endDrag(); }
    void updateSpectrum()
    {
        auto& capture = processor.spectrumCapture();
        const bool showing = isShowing();
        // Recover even if the host steals the mouse capture during a hold.
        if (!killHeader.isShowing() || !juce::ModifierKeys::getCurrentModifiersRealtime().isLeftButtonDown()) processor.clearHeldPerformanceControls();
        const auto settings=processor.getSpectrumSettings();
        if (settings.pack()!=lastSpectrumSettings)
        {
            const auto previous=prismSpectrum::Settings::unpack(lastSpectrumSettings);
            if (previous.isKeysMode()!=settings.isKeysMode()
                || previous.resolvedSize(processor.getEqSampleRate())!=settings.resolvedSize(processor.getEqSampleRate()))
            {
                spectrumFrozen=false;
                spectrumAnalysis.clear();
            }
            lastSpectrumSettings=settings.pack();
            refreshSpectrumControls(settings);
            repaint();
        }
        if (spectrumFrozen && frozenRate != processor.getEqSampleRate()) spectrumFrozen=false;
        const bool analyse = showing && !spectrumFrozen && (processor.graphDisplay() & (PrismAudioProcessor::spectrumIn | PrismAudioProcessor::spectrumOut)) != 0;
        capture.setEnabled(analyse);
        if (!showing) processor.setSoloPoint(-1);
        if (spectrumFrozen) { spectrumWasShowing=false; return; }
        if (!analyse && !spectrumWasShowing) return;
        spectrumWasShowing=analyse;
        if (spectrumAnalysis.tick(capture,processor.getEqSampleRate(),settings)) repaint();
    }
    void refreshKillHeader() { (void) refreshKills(); (void) refreshGlobalAmount(); }
    void refresh()
    {
        const auto display = processor.graphDisplay();
        if (display != lastDisplay) { lastDisplay = display; repaint(); }
        const auto currentSolo=processor.getSoloMask();
        if (currentSolo!=lastDisplayedSolo) { lastDisplayedSolo=currentSolo; repaint(); }
        bool changed = rate != processor.getEqSampleRate() || mono != processor.isEqMono();
        bool anchorsChanged = false;
        mono = processor.isEqMono();
        rate = processor.getEqSampleRate();
        const auto killed = refreshKills();
        const float amount=refreshGlobalAmount();
        for (size_t i = 0; i < points.size(); ++i)
        {
            const auto& p = points[i];
            Snapshot next {read(p.created) >= 0.5f, read(p.bypass) >= 0.5f, read(p.frequency), read(p.gain), read(p.q), killed[i], prismEq::filterType(juce::roundToInt(read(p.type))), read(p.slope), prismEq::channelMode(juce::roundToInt(read(p.channel)))};
            if(next.created) if(const auto v=processor.getSequencerAnimatedNormalised(processor.pointId(static_cast<int>(i),"Bypass"))) next.bypass=*v>=0.5f;
            next.tilt=read(p.tilt);
            next.killLow=read(p.killLow); next.killHigh=read(p.killHigh);next.killSlope=juce::roundToInt(read(p.killSlope));
            // A standalone Kill filter rejects continuously, but only an effective
            // assigned switch should dim its performance highlight.
            next.switchKilled=killed[i];
            const bool rangeType=next.type==prismEq::FilterType::kill;
            if(rangeType) { next.hz=prismEq::killBands::centre(next.killLow,next.killHigh);next.gain=0;next.killed=next.killed || !assignedKillPoints[i]; }
            next.timing=prismEq::timingMode(juce::roundToInt(read(p.timing)));
            // Quantise only the display to 1% to reduce response path rebuilds.
            next.weight=next.created && !next.bypass ? std::clamp(std::round(processor.getTimingWeight(static_cast<int>(i))*100.0f)*0.01f,0.0f,1.0f) : 1.0f;
            // Base parameters define the editable handle, regardless of modulation
            // or guide visibility. Effective values below drive response and keyboard.
            if (next.created)
                anchorsChanged |= baseHz[i] != next.hz || baseGain[i] != next.gain;
            baseHz[i] = next.hz; baseGain[i] = next.gain;
            if (next.created && !rangeType)
            {
                const auto effective = [this, i](Param* param, const char* field, float base)
                {
                    if (const auto n = processor.getSequencerAnimatedNormalised(processor.pointId(static_cast<int>(i), field)))
                        return param->convertFrom0to1(*n);
                    return base;
                };
                next.hz = effective(p.frequency, "Frequency", next.hz);
                next.gain = effective(p.gain, "Gain", next.gain);
                next.q = effective(p.q, "Q", next.q);
                if (next.type==prismEq::FilterType::tilt) next.tilt=effective(p.tilt,"Tilt",next.tilt);
                next.slope=effective(p.slope,"Slope",next.slope);
            }
            if(rangeType)
            {
                const auto boundary=[&](Param* param,const char* field,float base)
                {
                    if(next.created) if(const auto n=processor.getSequencerAnimatedNormalised(processor.pointId(static_cast<int>(i),field))) return param->convertFrom0to1(*n);
                    return base;
                };
                next.killLow=boundary(p.killLow,"KillLow",next.killLow);
                next.killHigh=boundary(p.killHigh,"KillHigh",next.killHigh);
                next.hz=prismEq::killBands::centre(next.killLow,next.killHigh);
                next.weight=1.0f;
            }
            else next.gain=prismEq::scaleGain(next.gain,amount);
            next.dynamic=read(p.dynamic)>=0.5f && prismEq::usesGain(next.type);
            next.dynamicOffset=next.dynamic && next.created && !next.bypass && !next.killed ? processor.getDynamicOffset(static_cast<int>(i)) : 0.0f;
            const auto& old = snapshots[i];
            changed = changed || next.created != old.created || next.bypass != old.bypass || next.hz != old.hz || next.gain != old.gain || next.q != old.q || next.killed != old.killed || next.switchKilled != old.switchKilled || next.type != old.type || next.slope != old.slope || next.channel != old.channel || next.dynamic != old.dynamic || next.dynamicOffset != old.dynamicOffset || next.tilt != old.tilt || next.timing != old.timing || next.weight != old.weight || next.killLow!=old.killLow || next.killHigh!=old.killHigh || next.killSlope!=old.killSlope;
            snapshots[i] = next;
            if (!next.created && selection[i]) { selection[i]=false; changed=true; }
            if (!next.created && processor.isSoloPoint(static_cast<int>(i))) { processor.clearSoloPoint(static_cast<int>(i)); changed=true; }
        }
        if (selected >= 0 && !snapshots[static_cast<size_t>(selected)].created)
        {
            dismissPointControls(true); changed = true;
        }
        if (selected >= 0) {
            const auto& point = snapshots[static_cast<size_t>(selected)];
            const bool heightChanged=pointPanel.setDynamicVisible(point.dynamic);
            const bool widthChanged=pointPanel.refreshFilterControls(point.type,point.slope,point.killed);
            if (heightChanged || widthChanged) placePanel();
            pointPanel.setBypassed(point.bypass); pointPanel.refreshTargets(); pointPanel.refreshChannelAndSolo();
        }
        if (changed) curvesDirty=true;
        if (changed || anchorsChanged) repaint();
    }
    void dismissPointControls(bool discardText = false)
    {
        if (selected < 0) { selection.fill(false); return; }
        selection.fill(false);
        if (!monitorLatch.getToggleState()) processor.setSoloPoint(-1);
        endDrag(); pointPanel.closeTextEditors(discardText); pointPanel.resetManualPosition(); selected = -1; pointPanel.setVisible(false); repaint();
    }
    juce::String helpForComponent(juce::Component* component)
    {
        if (const auto help = pointPanel.helpForComponent(component); help.isNotEmpty()) return help;
        for(auto* c=component;c!=nullptr && c!=this && c!=&killHeader;c=c->getParentComponent())
        {
            for(size_t i=0;i<globalSliders.size();++i)
                if(c==&globalSliders[i] || c==&globalLabels[i]) return globalHelp[i];
            if (c==&fftLabel || c==&fftSize) return fftSize.getTooltip();
            if (c==&averageLabel || c==&averageTime) return averageTime.getTooltip();
            if (c==&antiAlias) return antiAlias.getTooltip();
        }
        if (component == &killMode) return killMode.getTooltip();
        if (component == &moveAll) return moveAll.getTooltip();
        if (component == &monitorLatch) return monitorLatch.getTooltip();
        if (component == &expandGraph) return expandGraph.getTooltip();
        if (component == &invertMode) return invertMode.getTooltip();
        if (component == &invertButton || component == &invertDrag) return invertButton.getTooltip();
        for (auto& k : kills)
            if (component == &k.button || component == &k.drag) return k.button.getTooltip();
        return getTooltip();
    }
    // The graph owns the controls and their callbacks, but the header is
    // parented to the editor content alongside (not inside) the graph.
    juce::Component& killHeaderComponent() noexcept { return killHeader; }
    juce::Component& amountPanelComponent() noexcept { return amountPanel; }
    void setGraphExpanded(bool expanded)
    {
        expandGraph.setToggleState(expanded,juce::dontSendNotification);
    }
    void layoutAmountPanel(bool expanded)
    {
        // Match the existing MIX/OUT 87 px vertical pitch; leave AMOUNT
        // and the normal-height layout at their original positions.
        constexpr int pitch=87, labelHeight=13, knobHeight=54;
        constexpr int controlsHeight=2*pitch+18;
        amountPanel.setBounds(842,261,66,expanded ? pitch+controlsHeight : 68);
        globalLabels[0].setBounds(0,0,66,labelHeight);
        globalSliders[0].setBounds(3,labelHeight,60,knobHeight);
        spectrumControls.setBounds(0,pitch,66,controlsHeight);
        fftLabel.setBounds(0,0,66,labelHeight);
        fftSize.setBounds(3,labelHeight,60,knobHeight);
        averageLabel.setBounds(0,pitch,66,labelHeight);
        averageTime.setBounds(3,pitch+labelHeight,60,knobHeight);
        antiAlias.setBounds(3,2*pitch-2,60,20);
        if (!expanded && spectrumControls.isVisible())
        {
            fftSize.hideTextBox(false);
            averageTime.hideTextBox(false);
        }
        spectrumControls.setVisible(expanded);
    }
    bool isGraphToolbarComponent(const juce::Component* component) const noexcept
    {
        for (auto* c=component;c!=nullptr && c!=&killHeader;c=c->getParentComponent())
            if(c==&moveAll || c==&monitorLatch || c==&expandGraph || c==&globalSliders[0] || c==&globalLabels[0] || c==&spectrumControls) return true;
        return false;
    }
    void layoutKillHeader()
    {
        constexpr int pitch=31, buttonWidth=26, height=26, y=11;
        constexpr int modeSpace=21, invertWidth=46, gap=5;
        constexpr int killWidth=modeSpace+pitch*(prismEq::killCount-1)+buttonWidth;
        constexpr int invX=killWidth+gap, moveX=invX+invertWidth+gap, monitorX=moveX+buttonWidth+gap;
        constexpr int expandX=monitorX+buttonWidth+gap, total=expandX+buttonWidth;
        killHeader.setBounds(622-total,2,total,46);
        killMode.setBounds(0,y,16,height);
        moveAll.setBounds(moveX,y,26,height);
        invertButton.setBounds(invX,y,invertWidth,height);
        invertMode.setBounds(2,3,16,20);
        invertDrag.setBounds(25,15,12,10);
        monitorLatch.setBounds(monitorX,y,buttonWidth,height);
        expandGraph.setBounds(expandX,y,buttonWidth,height);
        for (int i=0;i<prismEq::killCount;++i)
        {
            auto& k=kills[static_cast<size_t>(i)];
            k.button.setBounds(modeSpace+i*pitch,y,buttonWidth,height);
            k.drag.setBounds(modeSpace+i*pitch+1,y+1,11,12);
        }
    }
    void visibilityChanged() override
    {
        if (!isShowing() && !killHeader.isShowing()) processor.clearHeldPerformanceControls();
    }
    void resized() override
    {
        curvesDirty=true;
        if (selected >= 0) placePanel();
    }
    void paint(juce::Graphics& g) override
    {
        const auto area = plot();
        const auto& palette = processor.componentPalette();
        const auto text = prismTheme::colour(palette, prismTheme::text);
        const auto grid = prismTheme::colour(palette, prismTheme::gridLine);
        if (visible(PrismAudioProcessor::spectrumIn) || visible(PrismAudioProcessor::spectrumOut)) paintSpectrum(g, area);
        if (visible(PrismAudioProcessor::soloRegion)) paintSoloRegion(g, area);
        if (visible(PrismAudioProcessor::keyboard)) paintKeyboard(g, area);
        g.setFont(juce::FontOptions(9.0f));
        for (float hz : {20.f, 30.f, 50.f, 100.f, 200.f, 300.f, 500.f, 1000.f, 2000.f, 3000.f, 5000.f, 10000.f, 20000.f})
        {
            const float x = xFor(hz);
            if (visible(PrismAudioProcessor::frequencyGrid))
            { g.setColour(grid.withAlpha(0.45f)); g.drawVerticalLine(juce::roundToInt(x), area.getY(), area.getBottom()); }
            if (hz == 30.f || hz == 300.f || hz == 3000.f) continue;
            g.setColour(text);
            const auto label = hz >= 1000.f ? juce::String(hz / 1000.f, 0)+"k" : juce::String(hz,0);
            g.drawText(label, juce::roundToInt(x)-17, juce::roundToInt(area.getBottom())+2, 34, 12, juce::Justification::centred);
        }
        // Use the keyboard's exact equal-temperament x-coordinate for
        // middle C, in the existing frequency-label row below the keys.
        if (visible(PrismAudioProcessor::keyboard))
        {
            const float middleCX=area.getX()+prismEq::keyboard::edge(60.0)*area.getWidth();
            g.setColour(text);
            g.drawText("C4",juce::roundToInt(middleCX)-12,juce::roundToInt(area.getBottom())+2,24,12,juce::Justification::centred);
        }
        for (int db = static_cast<int>(prismEq::minGain); db <= static_cast<int>(prismEq::maxGain); db += 6)
        {
            const float y = yFor(static_cast<float>(db));
            if (visible(PrismAudioProcessor::gainGrid))
            { g.setColour(grid.withAlpha(db == 0 ? 0.9f : 0.45f)); g.drawHorizontalLine(juce::roundToInt(y), area.getX(), area.getRight()); }
            if (db % 12 == 0) { g.setColour(text); g.drawText(juce::String(db), 1, juce::roundToInt(y)-6, 23, 12, juce::Justification::centredRight); }
        }
        if (prismEq::frequencyLimit(rate) < prismEq::maxHz)
        {
            const float edge = xFor(static_cast<float>(prismEq::frequencyLimit(rate)));
            g.setColour(grid.withAlpha(0.25f)); g.fillRect(juce::Rectangle<float>(edge,area.getY(),area.getRight()-edge,area.getHeight()));
        }
        {
            juce::Graphics::ScopedSaveState clip(g);
            g.reduceClipRegion(area.getSmallestIntegerContainer());
            if (curvesDirty && (visible(PrismAudioProcessor::individualCurves) || visible(PrismAudioProcessor::combinedCurve)))
            {
                curvesDirty=false;
                std::array<prismEq::FilterDesign, prismEq::pointCount> coeffs {};
                std::array<prismEq::killBands::Design,prismEq::pointCount> killDesigns{};
                std::array<prismEq::killBands::Range,prismEq::pointCount> killedRanges{};
                size_t killedRangeCount=0;
                for (auto& path : responsePaths) path.clear();
                combinedResponse.clear();
                for (auto& path : channelResponses) path.clear();
                showLR=showMS=false;
                if (!mono) for (const auto& p : snapshots) if (p.created && !p.bypass)
                {
                    showLR |= p.channel==prismEq::ChannelMode::left || p.channel==prismEq::ChannelMode::right;
                    showMS |= p.channel==prismEq::ChannelMode::mid || p.channel==prismEq::ChannelMode::side;
                }
                for (size_t i=0; i<points.size(); ++i)
                    if (snapshots[i].created) {
                        const auto& p=snapshots[i];
                        if(p.type==prismEq::FilterType::kill) {
                            if(p.killed) {
                                killDesigns[i]=prismEq::killBands::design(rate,p.killLow,p.killHigh,p.killSlope);
                                if(!p.bypass && prismEq::effectiveChannel(p.channel,mono)==prismEq::ChannelMode::stereo)
                                    killedRanges[killedRangeCount++]=prismEq::killBands::range(rate,p.killLow,p.killHigh);
                            }
                        } else coeffs[i]=prismEq::design(rate,p.hz,std::clamp(p.gain+p.dynamicOffset,prismEq::minGain,prismEq::maxGain),p.q,p.killed,p.type,p.slope,p.tilt);
                    }
                const bool anyRange=std::any_of(snapshots.begin(),snapshots.end(),[](const auto& p){return p.created && !p.bypass && p.killed && p.type==prismEq::FilterType::kill;});
                const bool fullKill=prismEq::killBands::coversAll(rate,killedRanges,killedRangeCount);
                const int columns = juce::jmax(1,juce::roundToInt(area.getWidth()));
                // Include exact notch centres in addition to the pixel grid so a
                // narrow kill cannot fall between two response samples.
                auto& positions = responsePositions;
                positions.clear();
                positions.reserve(static_cast<size_t>(columns+1+2*prismEq::pointCount));
                for (int col=0; col<=columns; ++col) positions.push_back(static_cast<float>(col)/static_cast<float>(columns));
                for (const auto& p : snapshots) if(p.created) {
                    if(p.type==prismEq::FilterType::kill) {
                        positions.push_back(prismEq::frequencyPosition(p.killLow));positions.push_back(prismEq::frequencyPosition(p.killHigh));
                    } else if(p.killed || p.type == prismEq::FilterType::notch || p.type == prismEq::FilterType::bandPass) positions.push_back(prismEq::frequencyPosition(std::min(p.hz,static_cast<float>(prismEq::frequencyLimit(rate)))));
                }
                if (positions.size() > static_cast<size_t>(columns+1))
                {
                    std::sort(positions.begin(),positions.end());
                    positions.erase(std::unique(positions.begin(),positions.end()),positions.end());
                }
                for (const float n : positions)
                {
                    const float x=area.getX()+n*area.getWidth();
                    const float hz=prismEq::frequencyAt(n);
                    if (hz>rate*0.5) break;
                    double total=0.0;
                    prismEq::StereoResponse matrix;
                    const bool selective=showLR || showMS;
                    const auto z=std::polar(1.0,-2.0*prismEq::pi*hz/rate);
                    // Match DSP ordering: normal EQ, then dedicated range Kill filters.
                    for(int pass=0;pass<2;++pass) for (size_t i=0; i<points.size(); ++i)
                    {
                        if (!snapshots[i].created) continue;
                        const auto& point=snapshots[i];
                        const bool rangeType=point.type==prismEq::FilterType::kill;
                        if(rangeType!=(pass==1)) continue;
                        auto response=prismEq::Complex{1,0};
                        if(rangeType) response=killDesigns[i].transfer(z);
                        else if (selective || point.weight!=1.0f)
                        {
                            response=coeffs[i].transfer(z);
                            if (point.weight!=1.0f) response=prismEq::weightedTransfer(response,point.weight);
                        }
                        const double db=rangeType || point.weight!=1.0f?10.0*std::log10(std::max(1.0e-30,std::norm(response))):coeffs[i].responseDb(rate,hz);
                        if (!point.bypass && !(mono && point.channel==prismEq::ChannelMode::side))
                        {
                            if (selective) matrix.append(response,point.channel);
                            else total+=db;
                        }
                        const float y=yFor(rangeType?std::max(prismEq::minGain,static_cast<float>(db)):static_cast<float>(db));
                        if (n==0.0f) responsePaths[i].startNewSubPath(x,y); else responsePaths[i].lineTo(x,y);
                    }
                    if (selective)
                    {
                        for (int ch=0;ch<4;++ch)
                        {
                            if (ch<2 ? !showLR : !showMS) continue;
                            const float db=fullKill?prismEq::minGain:static_cast<float>(matrix.responseDb(ch));
                            const float y=yFor(anyRange?std::max(prismEq::minGain,db):db);
                            if (n==0.0f) channelResponses[ch].startNewSubPath(x,y); else channelResponses[ch].lineTo(x,y);
                        }
                    }
                    else
                    {
                        const float db=fullKill?prismEq::minGain:static_cast<float>(total);
                        const float y=yFor(anyRange?std::max(prismEq::minGain,db):db);
                        if (n==0.0f) combinedResponse.startNewSubPath(x,y); else combinedResponse.lineTo(x,y);
                    }
                }
            }
            // Show the editable range even when its assigned switch is off.
            for(int i=0;i<prismEq::pointCount;++i) {
                const auto& p=snapshots[static_cast<size_t>(i)];
                if(!p.created || p.type!=prismEq::FilterType::kill) continue;
                const float a=xFor(std::min(p.killLow,p.killHigh)), b=xFor(std::max(p.killLow,p.killHigh));
                const auto colour=pointColour(i);
                g.setColour(colour.withAlpha(pointDimmed(p)?0.035f:0.12f)); g.fillRect(a,area.getY(),b-a,area.getHeight());
                g.setColour(colour.withAlpha(pointDimmed(p)?0.22f:0.55f));g.drawLine(a,area.getY(),a,area.getBottom());g.drawLine(b,area.getY(),b,area.getBottom());
            }
            if (visible(PrismAudioProcessor::individualCurves)) for (size_t i=0; i<points.size(); ++i)
                if (snapshots[i].created) { g.setColour(pointColour(static_cast<int>(i)).withAlpha(pointDimmed(snapshots[i]) ? 0.25f : 0.65f)); g.strokePath(responsePaths[i],juce::PathStrokeType(1.0f)); }
            if (visible(PrismAudioProcessor::combinedCurve) && (showLR || showMS))
            {
                for (int ch=0;ch<4;++ch)
                {
                    if (ch<2 ? !showLR : !showMS) continue;
                    g.setColour(juce::Colour(responseColours[ch]));
                    g.strokePath(channelResponses[ch],juce::PathStrokeType(1.6f));
                }
            }
            else if (visible(PrismAudioProcessor::combinedCurve)) { g.setColour(prismTheme::colour(palette,prismTheme::value)); g.strokePath(combinedResponse,juce::PathStrokeType(1.8f)); }
        }
        if (visible(PrismAudioProcessor::combinedCurve) && (showLR || showMS))
        {
            g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
            int lx=juce::roundToInt(area.getCentreX())-36;
            for (int ch=0;ch<4;++ch)
            {
                if (ch<2 ? !showLR : !showMS) continue;
                g.setColour(juce::Colour(responseColours[ch]));
                g.drawText(responseNames[ch],lx,0,18,11,juce::Justification::centred); lx+=18;
            }
        }
        if (const auto mask=processor.getSoloMask(); mask!=0)
        {
            juce::StringArray names;
            int first=-1;
            for (int i=0;i<prismEq::pointCount;++i) if ((mask&(1u<<i))!=0) { if(first<0) first=i; names.add("P"+juce::String(i+1)); }
            g.setColour(names.size()==1?pointColour(first):text); g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
            g.drawFittedText("SOLO "+names.joinIntoString(" / "),juce::Rectangle<int>(juce::roundToInt(area.getX())+56,0,460,11),juce::Justification::centredLeft,1);
        }
        if (processor.isNoteSnapEnabled())
        {
            g.setColour(text); g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
            g.drawText("SNAP",juce::roundToInt(area.getRight())-95,0,40,11,juce::Justification::centredRight);
        }
        // One connected displacement guide, independent of display preferences.
        paintModulationGuides(g, area);
        for (int i=0;i<prismEq::pointCount;++i) if (i!=selected && snapshots[static_cast<size_t>(i)].created) paintPoint(g,i);
        if (selected>=0 && snapshots[static_cast<size_t>(selected)].created) paintPoint(g,selected);
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        const int index=hit(e.position);
        const auto area=plot();
        if (index<0 && processor.getSpectrumSettings().isKeysMode() && area.contains(e.position))
        {
            setMouseCursor(juce::MouseCursor::NormalCursor);
            const float frequency=prismEq::frequencyAt((e.position.x-area.getX())/area.getWidth());
            const int note=prismEq::keyboard::nearest(frequency);
            constexpr std::array<const char*,12> names{{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}};
            const auto noteCaption=juce::String(names[static_cast<size_t>(note%12)])+juce::String(note/12-1);
            auto detail="KEYS | "+noteCaption+" - "+juce::String(prismEq::keyboard::frequency(note),2)+" Hz";
            if (spectrumAnalysis.available())
            {
                if (visible(PrismAudioProcessor::spectrumIn)) detail+=" | IN "+juce::String(spectrumAnalysis.noteLevel(0,note),1)+" dBFS";
                if (visible(PrismAudioProcessor::spectrumOut)) detail+=" | OUT "+juce::String(spectrumAnalysis.noteLevel(1,note),1)+" dBFS";
            }
            showHelp(detail);
        }
        else helpFor(index);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        endDrag(); refresh(); const int index=hit(e.position);
        if (e.mods.isLeftButtonDown() && !e.mods.isPopupMenu() && e.mods.isCtrlDown() && index>=0)
        { toggleSelection(index); helpFor(index); return; }
        // Middle-click never changes the selected point or opens an editor.
        if (e.mods.isMiddleButtonDown())
        {
            if (index>=0)
            {
                if (monitorLatch.getToggleState()) toggleSolo(index, false);
                else togglePoint(index);
            }
            helpFor(index); return;
        }
        // Select internally for context actions (including Solo), but keep the editor hidden.
        if (e.mods.isPopupMenu())
        {
            selectPoint(index,index>=0 && selection[static_cast<size_t>(index)],false);
            if (index>=0) menu(index); else { helpFor(-1); graphMenu(); }
            return;
        }
        if (!e.mods.isLeftButtonDown()) return;
        selectPoint(index,index>=0 && selection[static_cast<size_t>(index)]);
        if (index<0) { helpFor(-1); return; }
        if (e.getNumberOfClicks()>1) return;
        dragIndex=index; frequencyDragged=false; fine=e.mods.isShiftDown(); dragOrigin=e.position;
        groupDrag=moveAll.getToggleState();
        for (size_t i=0; i<points.size(); ++i)
        {
            if ((!groupDrag && !selection[i]) || !snapshots[i].created) continue;
            auto& p=points[i]; draggingPoints[i]=true;
            draggingKillRanges[i]=snapshots[i].type==prismEq::FilterType::kill;
            if(draggingKillRanges[i]) {
                startKillLow[i]=prismEq::frequencyPosition(read(p.killLow));startKillHigh[i]=prismEq::frequencyPosition(read(p.killHigh));
                startFrequencies[i]=(startKillLow[i]+startKillHigh[i])*.5f;
                p.killLow->beginChangeGesture();p.killHigh->beginChangeGesture();
            } else { startFrequencies[i]=prismEq::frequencyPosition(read(p.frequency)); startGains[i]=read(p.gain);p.frequency->beginChangeGesture(); p.gain->beginChangeGesture(); }
        }
        helpFor(index);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragIndex<0) return;
        // Avoid obscuring points or curves during a graph drag.
        if (e.position != dragOrigin) pointPanel.setVisible(false);
        const auto area=plot(); const float scale=fine?0.2f:1.0f;
        const auto delta=e.position-dragOrigin;
        const size_t primary=static_cast<size_t>(dragIndex);
        const float limit=prismEq::frequencyPosition(static_cast<float>(prismEq::frequencyLimit(rate)));
        float minX=-1.0f,maxX=1.0f,minY=-72.0f,maxY=72.0f;
        const bool moveGain=groupDrag || prismEq::usesGain(snapshots[primary].type);
        for (size_t i=0;i<points.size();++i) if (draggingPoints[i] && snapshots[i].created)
        {
            // Frequencies above the current Nyquist limit can exist in saved parameters.
            const float start=std::min(startFrequencies[i],limit);
            if(draggingKillRanges[i]) { minX=std::max(minX,-std::min(startKillLow[i],startKillHigh[i]));maxX=std::min(maxX,1.0f-std::max(startKillLow[i],startKillHigh[i])); }
            else { minX=std::max(minX,-start); maxX=std::min(maxX,limit-start); }
            if (moveGain && prismEq::usesGain(snapshots[i].type))
            { minY=std::max(minY,prismEq::minGain-startGains[i]); maxY=std::min(maxY,prismEq::maxGain-startGains[i]); }
        }
        float dx=std::clamp(scale*delta.x/area.getWidth(),minX,maxX);
        const float dy=std::clamp(-scale*delta.y*(prismEq::maxGain-prismEq::minGain)/area.getHeight(),minY,maxY);
        const bool snap=processor.isNoteSnapEnabled();
        const bool single=std::count(draggingPoints.begin(),draggingPoints.end(),true)==1;
        if (snap && (!single || draggingKillRanges[primary]) && (delta.x!=0.0f || frequencyDragged))
        {
            const float start=std::min(startFrequencies[primary],limit);
            dx=std::clamp(prismEq::frequencyPosition(graphFrequency(start+dx))-start,minX,maxX);
        }
        if (delta.x!=0.0f || frequencyDragged)
        {
            frequencyDragged=true;
            for (size_t i=0;i<points.size();++i) if (draggingPoints[i] && snapshots[i].created)
                { if(draggingKillRanges[i]) {change(points[i].killLow,prismEq::frequencyAt(startKillLow[i]+dx));change(points[i].killHigh,prismEq::frequencyAt(startKillHigh[i]+dx));}
                  else change(points[i].frequency,single ? graphFrequency(startFrequencies[i]+scale*delta.x/area.getWidth())
                    : std::min(static_cast<float>(prismEq::frequencyLimit(rate)),prismEq::frequencyAt(std::min(startFrequencies[i],limit)+dx))); }
        }
        if (moveGain) for (size_t i=0;i<points.size();++i)
            if (draggingPoints[i] && !draggingKillRanges[i] && snapshots[i].created && prismEq::usesGain(snapshots[i].type))
                change(points[i].gain,std::clamp(startGains[i]+dy,prismEq::minGain,prismEq::maxGain));
        refresh(); helpFor(dragIndex);
    }
    void mouseUp(const juce::MouseEvent&) override { const bool wasDragging = dragIndex >= 0; endDrag(); if (wasDragging && selected >= 0) { placePanel(); pointPanel.setVisible(true); } }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isCtrlDown()) return;
        endDrag(); refresh(); const int existing=hit(e.position);
        if (existing>=0) { if (snapshots[static_cast<size_t>(existing)].type!=prismEq::FilterType::kill) write(points[static_cast<size_t>(existing)].gain,0.0f); refresh(); if (selected >= 0) placePanel(); helpFor(existing); return; }
        if (!plot().contains(e.position)) return;
        for (int i=0;i<prismEq::pointCount;++i)
        {
            auto& p=points[static_cast<size_t>(i)]; if (read(p.created)>=0.5f) continue;
            for (int slot=0;slot<prismEq::killCount;++slot)
                if (juce::roundToInt(read(kills[static_cast<size_t>(slot)].assignment)) == i+1) assignKill(slot,0);
            write(p.frequency,graphFrequency((e.position.x-plot().getX())/plot().getWidth()));
            write(p.gain,std::clamp(prismEq::maxGain-(e.position.y-plot().getY())/plot().getHeight()*(prismEq::maxGain-prismEq::minGain),prismEq::minGain,prismEq::maxGain));
            write(p.q,0.70710678f); write(p.type,0.0f); write(p.slope,prismEq::defaultSlope); write(p.channel,0.0f); write(p.dynamic,0.0f);
            for (const auto* field : {"Threshold","Range","Attack","Release","Tilt","External","Timing","KillLow","KillHigh","KillSlope"})
            { auto* param=processor.parameters.getParameter(processor.pointId(i,field)); write(param,param->convertFrom0to1(param->getDefaultValue())); }
            write(p.bypass,0.0f); write(p.created,1.0f); refresh(); selectPoint(i); helpFor(i); return;
        }
        showHelp("EQ | All 16 point slots are in use.");
    }
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel) override
    {
        // Never reinterpret a wheel event from the floating editor as a graph gesture.
        // originalComponent survives JUCE's parent-relative wheel forwarding.
        if (e.originalComponent == &pointPanel
            || (e.originalComponent != nullptr && pointPanel.isParentOf(e.originalComponent))
            || (pointPanel.isVisible() && pointPanel.getBounds().toFloat().contains(e.position))) return;
        const int index=hit(e.position); if (index<0 || wheel.deltaY==0.0f) return;
        if (selected != index) selectPoint(index,selection[static_cast<size_t>(index)]);
        const auto& snapshot = snapshots[static_cast<size_t>(index)];
        if (snapshot.type==prismEq::FilterType::kill)
        {
            for (size_t i=0;i<points.size();++i)
            {
                if (!selection[i] || !snapshots[i].created || snapshots[i].type!=prismEq::FilterType::kill) continue;
                auto& p=points[i];
                const float low=read(p.killLow),high=read(p.killHigh);
                const auto next=prismEq::killRangeEdit::scrollWidth(low,high,wheel.deltaY,e.mods.isShiftDown());
                if (next.first==low && next.second==high) continue;
                p.killLow->beginChangeGesture(); p.killHigh->beginChangeGesture();
                change(p.killLow,next.first); change(p.killHigh,next.second);
                p.killHigh->endChangeGesture(); p.killLow->endChangeGesture();
            }
            refresh(); helpFor(index); repaint(); return;
        }
        if (!snapshot.killed && !prismEq::usesQ(snapshot.type,snapshot.slope)) { helpFor(index); return; }
        const float scale=e.mods.isShiftDown()?0.2f:1.0f;
        float minFactor=0.0f,maxFactor=prismEq::maxQ/prismEq::minQ;
        for (size_t i=0;i<points.size();++i) if (selection[i] && snapshots[i].created)
        {
            const auto& band=snapshots[i];
            if (band.type==prismEq::FilterType::kill || (!band.killed && !prismEq::usesQ(band.type,band.slope))) continue;
            const float currentQ=read(points[i].q);
            minFactor=std::max(minFactor,prismEq::minQ/currentQ); maxFactor=std::min(maxFactor,prismEq::maxQ/currentQ);
        }
        const float factor=std::clamp(std::exp(wheel.deltaY*scale),minFactor,maxFactor);
        for (size_t i=0;i<points.size();++i) if (selection[i] && snapshots[i].created)
        {
            const auto& band=snapshots[i]; auto& p=points[i];
            if (band.type!=prismEq::FilterType::kill && (band.killed || prismEq::usesQ(band.type,band.slope)))
                write(p.q,std::clamp(read(p.q)*factor,prismEq::minQ,prismEq::maxQ));
        }
        refresh(); helpFor(index); repaint();
    }
private:
    using Param=juce::RangedAudioParameter;
    unsigned int lastDisplay=PrismAudioProcessor::defaultGraphDisplay;
    bool visible(PrismAudioProcessor::GraphDisplay flag) const noexcept { return (processor.graphDisplay() & flag) != 0; }
    struct DisplayOption { PrismAudioProcessor::GraphDisplay flag; const char* name; };
    static constexpr std::array<DisplayOption,9> displayOptions {{
        {PrismAudioProcessor::keyboard,"Piano keyboard"}, {PrismAudioProcessor::spectrumIn,"Input spectrum"},
        {PrismAudioProcessor::spectrumOut,"Output spectrum"}, {PrismAudioProcessor::individualCurves,"Individual EQ curves"},
        {PrismAudioProcessor::combinedCurve,"Combined EQ curve"}, {PrismAudioProcessor::frequencyGrid,"Frequency grid"},
        {PrismAudioProcessor::gainGrid,"Gain grid"}, {PrismAudioProcessor::pointLabels,"Point numbers"},
        {PrismAudioProcessor::soloRegion,"Solo region overlay"} }};
    static constexpr int displayMenuFirst = 100, displayReset = 120;
    void addDisplayMenu(juce::PopupMenu& parent)
    {
        juce::PopupMenu display;
        for (size_t i=0; i<displayOptions.size(); ++i)
            display.addItem(displayMenuFirst+static_cast<int>(i),displayOptions[i].name,true,visible(displayOptions[i].flag));
        display.addSeparator(); display.addItem(displayReset,"Reset display options");
        parent.addSubMenu("Graph display",display);
    }
    bool handleDisplayMenu(int result)
    {
        if (result==displayReset) processor.setGraphDisplay(PrismAudioProcessor::defaultGraphDisplay);
        else if (result>=displayMenuFirst && result<displayMenuFirst+static_cast<int>(displayOptions.size()))
            processor.setGraphDisplay(processor.graphDisplay() ^ displayOptions[static_cast<size_t>(result-displayMenuFirst)].flag);
        else return false;
        updateSpectrum(); repaint(); return true;
    }
    struct Point { Param *created=nullptr,*bypass=nullptr,*frequency=nullptr,*gain=nullptr,*q=nullptr,*type=nullptr,*slope=nullptr,*channel=nullptr,*dynamic=nullptr,*tilt=nullptr,*external=nullptr,*timing=nullptr,*killLow=nullptr,*killHigh=nullptr,*killSlope=nullptr; };
    struct Snapshot { bool created=false,bypass=false; float hz=1000.0f,gain=0.0f,q=0.70710678f; bool killed=false; prismEq::FilterType type=prismEq::FilterType::bell; float slope=prismEq::defaultSlope; prismEq::ChannelMode channel=prismEq::ChannelMode::stereo; bool dynamic=false; float dynamicOffset=0,tilt=100; prismEq::TimingMode timing=prismEq::TimingMode::all; float weight=1; float killLow=200,killHigh=2000; int killSlope=1; bool switchKilled=false; };
    static bool pointDimmed(const Snapshot& p) noexcept
    { return p.bypass || (p.type==prismEq::FilterType::kill && p.switchKilled); }
    class KillButton final : public juce::ToggleButton
    {
    public:
        std::function<void()> onMenu, onPress, onRelease;
        bool invertStyle = false;
        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; }
            if (e.mods.isLeftButtonDown() && isEnabled()) { pressedByMouse=true; if (onPress) onPress(); }
        }
        void mouseDrag(const juce::MouseEvent&) override {}
        void mouseUp(const juce::MouseEvent&) override
        {
            if (pressedByMouse) { pressedByMouse=false; if (onRelease) onRelease(); }
        }
        void paintButton(juce::Graphics& g, bool hovered, bool pressed) override
        {
            if (invertStyle) { getLookAndFeel().drawToggleButton(g,*this,hovered,pressed); return; }
            const auto r = getLocalBounds().toFloat().reduced(0.5f);
            const auto colour = getToggleState() ? juce::Colour(0xffd96b72) : pointInk;
            g.setColour(prismTheme::ink(*this, juce::Colour(0xff24282e)));
            g.fillRoundedRectangle(r,3.0f);
            if (getToggleState()) { g.setColour(colour.withAlpha(0.22f)); g.fillRoundedRectangle(r,3.0f); }
            g.setColour(colour.withAlpha(hovered || pressed ? 1.0f : 0.75f));
            g.drawRoundedRectangle(r,3.0f,1.0f);
            g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
            // Leave the top-left cell for the shared sequencer drag marker.
            g.drawText(getButtonText(), 12, 1, getWidth()-13, 12, juce::Justification::centred);
            g.drawText(pointCaption, 1, 13, getWidth()-2, 12, juce::Justification::centred);
        }
        juce::Colour pointInk { 0xff8d949e };
        juce::String pointCaption { "-" };
    private:
        bool pressedByMouse = false;
    };
    class PerformanceModeButton final : public juce::ToggleButton
    {
    public:
        void paintButton(juce::Graphics& g, bool hovered, bool) override
        {
            const auto& palette=prismTheme::getPalette(getLookAndFeel());
            const bool lit=getToggleState();
            const auto led=juce::Rectangle<float>(14.0f,14.0f).withCentre(getLocalBounds().toFloat().getCentre());
            const auto fill=prismTheme::colour(palette,lit?prismTheme::active:prismTheme::knob);
            g.setColour(fill); g.fillEllipse(led);
            g.setColour(prismTheme::colour(palette,prismTheme::headerBorder).withAlpha(hovered?1.0f:0.8f)); g.drawEllipse(led,1.0f);
            g.setColour(lit?fill.contrasting():prismTheme::colour(palette,prismTheme::value));
            g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
            g.drawText(lit?"T":"M",led.toNearestInt(),juce::Justification::centred);
        }
    };
    class ToolbarToggle final : public juce::ToggleButton
    {
    public:
        enum class Icon { move, headphones, expand };
        explicit ToolbarToggle(Icon iconToUse) : icon(iconToUse) {}
        void paintButton(juce::Graphics& g,bool hovered,bool down) override
        {
            getLookAndFeel().drawToggleButton(g,*this,hovered,down);
            const auto c=getLocalBounds().toFloat().getCentre();
            g.setColour(prismTheme::ink(*this,getToggleState()?juce::Colour(0xffd2b84f):juce::Colour(0xffb5bac0)));
            juce::Path path;
            if (icon == Icon::headphones)
            {
                path.startNewSubPath(c.x-6,c.y+1); path.cubicTo(c.x-6,c.y-8,c.x+6,c.y-8,c.x+6,c.y+1);
                g.strokePath(path,juce::PathStrokeType(1.4f));
                g.fillRoundedRectangle(c.x-7,c.y,4,6,1); g.fillRoundedRectangle(c.x+3,c.y,4,6,1);
            }
            else if (icon == Icon::expand)
            {
                // Vertical resize, bounded at both ends; same frame and ink as Monitor Mode.
                g.drawLine(c.x-6,c.y-8,c.x+6,c.y-8,1.3f);
                g.drawLine(c.x-6,c.y+8,c.x+6,c.y+8,1.3f);
                g.drawLine(c.x,c.y-5,c.x,c.y+5,1.3f);
                for (int d : {-1,1})
                {
                    const float sign=static_cast<float>(d);
                    g.drawLine(c.x,c.y+5*sign,c.x-3,c.y+2*sign,1.3f);
                    g.drawLine(c.x,c.y+5*sign,c.x+3,c.y+2*sign,1.3f);
                }
            }
            else
            {
                g.drawLine(c.x-7,c.y,c.x+7,c.y,1.3f); g.drawLine(c.x,c.y-7,c.x,c.y+7,1.3f);
                for (int d:{-1,1})
                {
                    const float sign=static_cast<float>(d);
                    g.drawLine(c.x+7*sign,c.y,c.x+4*sign,c.y-3,1.3f);
                    g.drawLine(c.x+7*sign,c.y,c.x+4*sign,c.y+3,1.3f);
                    g.drawLine(c.x,c.y+7*sign,c.x-3,c.y+4*sign,1.3f);
                    g.drawLine(c.x,c.y+7*sign,c.x+3,c.y+4*sign,1.3f);
                }
            }
        }
    private:
        Icon icon;
    };
    struct KillSlot { Param* assignment = nullptr; Param* enabled = nullptr; KillButton button; ParameterDragLabel drag; };
    juce::Component killHeader, amountPanel, spectrumControls;
    juce::Label fftLabel, averageLabel;
    PrismDetentedSlider fftSize, averageTime;
    juce::ToggleButton antiAlias;
    uint32_t lastSpectrumSettings=prismSpectrum::Settings{}.pack();
    PerformanceModeButton killMode;
    ToolbarToggle moveAll{ToolbarToggle::Icon::move}, monitorLatch{ToolbarToggle::Icon::headphones},
                  expandGraph{ToolbarToggle::Icon::expand};
    KillButton invertButton;
    PerformanceModeButton invertMode;
    ParameterDragLabel invertDrag;
    Param* invertEnabled=nullptr;
    Param* invertToggle=nullptr;
    std::array<KillSlot, prismEq::killCount> kills {};
    PrismAudioProcessor& processor;
    std::function<void(const juce::String&)> showHelp;
    std::array<Point,prismEq::pointCount> points {};
    std::array<Snapshot,prismEq::pointCount> snapshots {};
    static constexpr std::array<const char*,1> globalIds{{"eqAmount"}};
    static constexpr std::array<const char*,1> globalCaptions{{"AMOUNT"}};
    static constexpr std::array<const char*,1> globalHelp{{"AMOUNT | Scale or reverse gain-based EQ and dynamic range; 100% original, 0% flat gain, -100% mirrored gain. Rejection filters remain active."}};
    std::array<PrismDetentedSlider,1> globalSliders;
    std::array<ParameterDragLabel,1> globalLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,1> globalAttachments;
    std::array<float,prismEq::pointCount> baseHz {}, baseGain {};
    double rate=44100.0;
    prismSpectrum::Analysis spectrumAnalysis;
    bool spectrumWasShowing=false, spectrumFrozen=false, curvesDirty=true, mono=false, showLR=false, showMS=false;
    double frozenRate=0.0;
    std::array<juce::Path, prismEq::pointCount> responsePaths;
    juce::Path combinedResponse;
    // Cache the temporary audition overlay separately from the normal EQ curves.
    struct SoloOverlay
    {
        juce::Path response,fill;
        juce::Rectangle<float> area;
        double rate=0.0;
        float hz=0,q=0,low=0,high=0;
        int slope=-1;
        float eqSlope=0.0f;
        bool isRange=false;
    };
    std::array<SoloOverlay,prismEq::pointCount> soloOverlays;
    std::array<juce::Path,4> channelResponses;
    static constexpr std::array<const char*,4> responseNames {{ "L", "R", "M", "S" }};
    static constexpr std::array<unsigned int,4> responseColours {{ 0xff75c9ec,0xfff0a469,0xff92d18a,0xffc9a2ef }};
    std::vector<float> responsePositions;
    std::array<bool,prismEq::pointCount> assignedKillPoints{};
    static juce::String assignmentCaption(int a)
    {
        return a>0 && a<=prismEq::pointCount ? "P"+juce::String(a) : juce::String("-");
    }
    bool validKillAssignment(int a) const
    {
        return a>0 && a<=prismEq::pointCount && read(points[static_cast<size_t>(a-1)].created)>=0.5f;
    }
    float refreshGlobalAmount()
    {
        float globalValues[1]{};
        for (size_t i=0;i<globalSliders.size();++i)
        {
            const auto id=juce::String(globalIds[i]);
            auto* param=processor.parameters.getParameter(id);
            const int bank=processor.assignedSequencerBank(prismfx::sequencer::targetChoiceForParameter(id));
            globalLabels[i].setTargetAppearance(bank>=0||processor.isEnvelopeTargetAssigned(prismfx::sequencer::targetChoiceForParameter(id)),bank>=0?processor.sequencerColour(bank):processor.envelopeColour());
            auto& props=globalSliders[i].getProperties();
            if(const auto animated=processor.getSequencerAnimatedNormalised(id))
            {
                globalValues[i]=param->convertFrom0to1(*animated);
                if(!props.contains("animatedNormalised") || std::abs(static_cast<float>(props["animatedNormalised"])-*animated)>0.0001f)
                {props.set("animatedNormalised",*animated);globalSliders[i].repaint();}
            }
            else
            {
                globalValues[i]=read(param);
                if(props.contains("animatedNormalised")){props.remove("animatedNormalised");globalSliders[i].repaint();}
            }
        }
        return globalValues[0];
    }
    std::array<bool, prismEq::pointCount> refreshKills()
    {
        killMode.setToggleState(processor.isKillToggleMode(),juce::dontSendNotification);
        const bool toggle=read(invertToggle)>=0.5f;
        const auto animatedInvert=processor.getSequencerAnimatedNormalised("killInvertEnabled");
        const bool inverted=animatedInvert ? *animatedInvert>=0.5f : prismEq::invertBase(read(invertEnabled)>=0.5f,toggle,processor.isKillInvertHeld());
        invertMode.setToggleState(toggle,juce::dontSendNotification);
        invertButton.setToggleState(inverted,juce::dontSendNotification);
        const int invertBank=processor.assignedSequencerBank(prismfx::sequencer::killInvertTargetChoice);
        invertDrag.setTargetAppearance(invertBank>=0||processor.isEnvelopeTargetAssigned(prismfx::sequencer::killInvertTargetChoice),invertBank>=0?processor.sequencerColour(invertBank):processor.envelopeColour());
        std::array<int, prismEq::killCount> assignments {};
        std::array<bool, prismEq::killCount> enabled {};
        assignedKillPoints.fill(false);

        for (int i = 0; i < prismEq::killCount; ++i)
        {
            auto& k = kills[static_cast<size_t>(i)];
            const int a = juce::roundToInt(read(k.assignment));
            const bool valid = validKillAssignment(a);
            assignments[static_cast<size_t>(i)] = valid ? a : 0;
            if(valid) assignedKillPoints[static_cast<size_t>(a-1)]=true;
            const auto animated = processor.getSequencerAnimatedNormalised(processor.killId(i,"Enabled"));
            const bool base = animated ? *animated >= 0.5f : (read(k.enabled) >= 0.5f || processor.isKillHeld(i));
            const bool active = prismEq::effectiveKill(base,inverted,valid);
            enabled[static_cast<size_t>(i)] = active;
            const auto ink = valid ? pointColour(a-1) : prismTheme::colour(processor.componentPalette(),prismTheme::text);
            const auto caption = "K" + juce::String(i+1);
            const auto pointCaption = valid ? assignmentCaption(a) : juce::String("-");
            if (k.button.pointCaption != pointCaption) { k.button.pointCaption = pointCaption; k.button.repaint(); }
            if (k.button.pointInk != ink) { k.button.pointInk = ink; k.button.repaint(); }
            if (k.button.getButtonText() != caption) k.button.setButtonText(caption);
            k.button.setToggleState(active, juce::dontSendNotification);
            const auto help=valid ? " | Reject Point " + juce::String(a) + "'s frequency region; right-click to assign." : " | Assign an EQ point.";
            k.button.setTooltip("KILL " + juce::String(i+1) + help);
            const int bank = processor.assignedSequencerBank(prismfx::sequencer::killTargetChoice(i));
            k.drag.setTargetAppearance(bank>=0||processor.isEnvelopeTargetAssigned(prismfx::sequencer::killTargetChoice(i)),bank>=0?processor.sequencerColour(bank):processor.envelopeColour());
        }
        return prismEq::killMask(assignments,enabled);
    }
    void assignKill(int slot, int point)
    {
        auto& k = kills[static_cast<size_t>(slot)];
        if (point != 0 && !validKillAssignment(point)) return;
        if (juce::roundToInt(read(k.assignment)) == point) return;
        processor.setKillHeld(slot,false); write(k.enabled,0.0f); write(k.assignment,static_cast<float>(point)); refresh();
    }
    void changeKillMode()
    {
        const bool toggle=!processor.isKillToggleMode();
        processor.setKillToggleMode(toggle);
        if (!toggle) for (auto& k:kills) if (read(k.enabled)>=0.5f) write(k.enabled,0.0f);
        refresh(); showHelp(killMode.getTooltip());
    }
    void changeInvertMode()
    {
        const bool toggle=read(invertToggle)<0.5f;
        processor.setKillInvertHeld(false);
        if (!toggle) write(invertEnabled,0.0f);
        write(invertToggle,toggle?1.0f:0.0f);
        refresh(); showHelp(invertMode.getTooltip());
    }
    void pressInvert()
    {
        if (read(invertToggle)>=0.5f) write(invertEnabled,read(invertEnabled)>=0.5f?0.0f:1.0f);
        else processor.setKillInvertHeld(true);
        refresh();
    }
    void pressKill(int slot)
    {
        auto& k = kills[static_cast<size_t>(slot)];
        const int a = juce::roundToInt(read(k.assignment));
        if (!validKillAssignment(a)) { killMenu(slot); return; }
        if (processor.isKillToggleMode()) write(k.enabled, read(k.enabled) >= 0.5f ? 0.0f : 1.0f);
        else processor.setKillHeld(slot,true);
        refresh();
    }
    void killMenu(int slot)
    {
        dismissPointControls();
        juce::PopupMenu m; m.setLookAndFeel(&getLookAndFeel());
        const int current = juce::roundToInt(read(kills[static_cast<size_t>(slot)].assignment));
        m.addItem(1,"Clear",current != 0,current == 0);
        for (int i=0;i<prismEq::pointCount;++i)
            if (read(points[static_cast<size_t>(i)].created) >= 0.5f)
                m.addItem(i+2,"Point " + juce::String(i+1) + " - " + (prismEq::filterType(juce::roundToInt(read(points[static_cast<size_t>(i)].type)))==prismEq::FilterType::kill?juce::String("Kill range"):juce::String(read(points[static_cast<size_t>(i)].frequency),1) + " Hz"),true,current==i+1);
        juce::Component::SafePointer<PrismEQGraph> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&kills[static_cast<size_t>(slot)].button),[safe,slot](int result)
        { if (safe != nullptr && result > 0) safe->assignKill(slot,result-1); });
    }
    void paintSoloRegion(juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto mask=processor.getSoloMask();
        if(mask==0 || area.isEmpty()) return;
        for(int index=0;index<prismEq::pointCount;++index)
            if ((mask&(1u<<index))!=0) paintSoloPoint(g,area,index);
    }
    void paintSoloPoint(juce::Graphics& g,juce::Rectangle<float> area,int index)
    {
        auto& cache=soloOverlays[static_cast<size_t>(index)];
        const auto& p=snapshots[static_cast<size_t>(index)];
        // A Side audition on a mono bus is silent; do not show a pass region.
        if (!p.created || (mono && p.channel==prismEq::ChannelMode::side)) return;
        const bool rangeType=p.type==prismEq::FilterType::kill;
        if (rate!=cache.rate || p.hz!=cache.hz || p.q!=cache.q || area!=cache.area
            || rangeType!=cache.isRange || (!rangeType && p.slope!=cache.eqSlope)
            || (rangeType && (p.killLow!=cache.low || p.killHigh!=cache.high || p.killSlope!=cache.slope)))
        {
            cache.rate=rate; cache.hz=p.hz; cache.q=p.q; cache.area=area;
            cache.isRange=rangeType; cache.low=p.killLow;cache.high=p.killHigh;cache.slope=p.killSlope;cache.eqSlope=p.slope;
            cache.response.clear(); cache.fill.clear();
            const auto design=prismEq::design(rate,p.hz,0.0f,p.q,false,prismEq::FilterType::bandPass,p.slope);
            const auto rangeDesign=rangeType?prismEq::killBands::monitorDesign(rate,p.killLow,p.killHigh,p.killSlope):prismEq::killBands::Design{};
            const int columns=juce::jmax(1,juce::roundToInt(area.getWidth()));
            // Include the exact centre even for narrow high-Q auditions.
            const float centre=prismEq::frequencyPosition(std::min(p.hz,static_cast<float>(prismEq::frequencyLimit(rate))));
            const float end=prismEq::frequencyPosition(static_cast<float>(std::min<double>(prismEq::maxHz,rate*0.5)));
            float last=-1.0f;
            const auto append=[&](float n)
            {
                if (n<=last || n>end) return;
                const float x=area.getX()+n*area.getWidth();
                const float hz=prismEq::frequencyAt(n);
                const float db=static_cast<float>(rangeType?rangeDesign.responseDb(rate,hz):design.responseDb(rate,hz));
                const float y=yFor(std::clamp(db,prismEq::minGain,0.0f));
                if (last<0.0f) cache.response.startNewSubPath(x,y); else cache.response.lineTo(x,y);
                last=n;
            };
            const float low=prismEq::frequencyPosition(std::min(p.killLow,p.killHigh));
            const float high=prismEq::frequencyPosition(std::max(p.killLow,p.killHigh));
            for (int col=0;col<=columns;++col)
            {
                const float n=static_cast<float>(col)/static_cast<float>(columns);
                if (rangeType && low<=n) append(low);
                if (centre<=n) append(centre);
                if (rangeType && high<=n) append(high);
                if (n>end) break;
                append(n);
            }
            append(end);
            if (last>=0.0f)
            {
                cache.fill=cache.response;
                cache.fill.lineTo(area.getX()+last*area.getWidth(),area.getBottom());
                cache.fill.lineTo(area.getX(),area.getBottom());
                cache.fill.closeSubPath();
            }
        }
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(area.getSmallestIntegerContainer());
        const auto colour=pointColour(index);
        g.setColour(colour.withAlpha(0.23f)); g.fillPath(cache.fill);
        g.setColour(colour.withAlpha(0.85f)); g.strokePath(cache.response,juce::PathStrokeType(1.3f));
    }
    void setupSpectrumControls()
    {
        const auto setupLabel=[](juce::Label& label,const char* caption,const juce::String& help)
        {
            label.setName(caption); label.setText(caption,juce::dontSendNotification);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(10.5f,juce::Font::bold)));
            label.setTooltip(help);
            label.setColour(juce::Label::textColourId,juce::Colour(0xff8d949e));
        };
        const auto setupKnob=[](PrismDetentedSlider& knob)
        {
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,60,14);
            knob.setMouseDragSensitivity(100);
            knob.setScrollWheelEnabled(true);
            knob.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xffd2b84f));
            knob.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffb5bac0));
            knob.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
            knob.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        };
        fftSize.setName("FFT Block Size");
        fftSize.setTooltip("FFT SIZE | Select the FFT block size. Larger blocks improve frequency resolution; smaller blocks respond faster. Auto follows sample rate; Keys shows spectral peaks aligned to piano notes.");
        setupKnob(fftSize);
        const auto& sizes=prismSpectrum::Settings::blockSizes;
        // Only the UI uses the ordinal. The processor/host still stores the
        // actual sample count (zero for Auto, 1 for Keys), preserving all saved states.
        fftSize.setRange(0.0,static_cast<double>(sizes.size()-1),1.0);
        fftSize.textFromValueFunction=[](double position)
        {
            const auto& choices=prismSpectrum::Settings::blockSizes;
            const int index=juce::jlimit(0,static_cast<int>(choices.size())-1,juce::roundToInt(position));
            const int samples=choices[static_cast<size_t>(index)];
            return samples==0 ? juce::String("Auto")
                : samples==prismSpectrum::Settings::keysMode ? juce::String("Keys") : juce::String(samples);
        };
        fftSize.valueFromTextFunction=[this](const juce::String& text)
        {
            const auto entry=text.trim();
            if (entry.equalsIgnoreCase("Auto") || entry=="0") return 0.0;
            if (entry.equalsIgnoreCase("Keys")) return 1.0;
            const auto& choices=prismSpectrum::Settings::blockSizes;
            for (size_t i=2;i<choices.size();++i)
                if (entry==juce::String(choices[i])) return static_cast<double>(i);
            return fftSize.getValue();
        };
        fftSize.setDoubleClickReturnValue(true,0.0);
        fftSize.onInitReset=[this]{ fftSize.setValue(0.0,juce::sendNotificationSync); };
        setupLabel(fftLabel,"FFT SIZE",fftSize.getTooltip());
        fftSize.onValueChange=[this]
        {
            const auto& choices=prismSpectrum::Settings::blockSizes;
            const int index=juce::jlimit(0,static_cast<int>(choices.size())-1,juce::roundToInt(fftSize.getValue()));
            auto settings=processor.getSpectrumSettings();
            settings.blockSize=choices[static_cast<size_t>(index)];
            processor.setSpectrumSettings(settings); updateSpectrum(); showHelp(fftSize.getTooltip());
        };
        fftSize.updateText();

        averageTime.setName("Average Time");
        averageTime.setTooltip("AVG TIME | Spectrum averaging time, measured as 20 dB decay in ms. 0 ms disables averaging.");
        setupKnob(averageTime);
        averageTime.setRange(0.0,static_cast<double>(prismSpectrum::Settings::maxAverageMs),1.0);
        // Continuous offset-log mapping: good short-time resolution with no
        // dead zone at zero or artificial jumps to the first non-zero value.
        averageTime.setNormalisableRange(juce::NormalisableRange<double>(0.0,
            static_cast<double>(prismSpectrum::Settings::maxAverageMs),
            [](double lo,double hi,double n){ return lo+100.0*std::expm1(n*std::log1p((hi-lo)/100.0)); },
            [](double lo,double hi,double v){ return std::log1p((v-lo)/100.0)/std::log1p((hi-lo)/100.0); },
            [](double lo,double hi,double v){ return std::clamp(std::round(v),lo,hi); }));
        averageTime.textFromValueFunction=[](double v){ return juce::String(juce::roundToInt(v))+"ms"; };
        averageTime.valueFromTextFunction=[](const juce::String& text){ return text.getDoubleValue(); };
        averageTime.setDoubleClickReturnValue(true,prismSpectrum::Settings::defaultAverageMs);
        averageTime.onInitReset=[this]{ averageTime.setValue(prismSpectrum::Settings::defaultAverageMs,juce::sendNotificationSync); };
        averageTime.onValueChange=[this]
        {
            auto settings=processor.getSpectrumSettings();
            settings.averageMs=juce::roundToInt(averageTime.getValue());
            processor.setSpectrumSettings(settings); showHelp(averageTime.getTooltip());
        };
        setupLabel(averageLabel,"AVG TIME",averageTime.getTooltip());
        antiAlias.setName("Anti-alias");
        antiAlias.setButtonText("ANTI-ALIAS");
        antiAlias.setTooltip("ANTI-ALIAS | Smooth the spectrum trace drawing. Off draws a pixel-stepped trace. No effect on sound.");
        antiAlias.setClickingTogglesState(true);
        antiAlias.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        antiAlias.getProperties().set("standardTextButton",true);
        antiAlias.getProperties().set("yellowActive",true);
        antiAlias.onClick=[this]
        {
            auto settings=processor.getSpectrumSettings(); settings.antiAlias=antiAlias.getToggleState();
            processor.setSpectrumSettings(settings); updateSpectrum(); showHelp(antiAlias.getTooltip());
        };
        spectrumControls.setInterceptsMouseClicks(false,true);
        for (auto* c : std::array<juce::Component*,5>{{&fftLabel,&fftSize,&averageLabel,&averageTime,&antiAlias}})
            spectrumControls.addAndMakeVisible(*c);
        amountPanel.addChildComponent(spectrumControls);
        const auto settings=processor.getSpectrumSettings();
        lastSpectrumSettings=settings.pack();
        refreshSpectrumControls(settings);
    }

    void refreshSpectrumControls(prismSpectrum::Settings settings)
    {
        const auto& sizes=prismSpectrum::Settings::blockSizes;
        const auto index=std::find(sizes.begin(),sizes.end(),settings.blockSize)-sizes.begin();
        fftSize.setValue(static_cast<double>(index),juce::dontSendNotification);
        averageTime.setValue(settings.averageMs,juce::dontSendNotification);
        antiAlias.setToggleState(settings.antiAlias,juce::dontSendNotification);
    }

    void paintNoteSpectrum(juce::Graphics& g, juce::Rectangle<float> area,
                           juce::Colour input,juce::Colour output,bool smooth)
    {
        namespace keys=prismEq::keyboard;
        const auto noteX=[&](double note){ return area.getX()+keys::edge(note)*area.getWidth(); };
        const auto levelY=[&](float db)
        {
            return area.getY()+(prismSpectrum::Analysis::ceilingDb-db)
                /(prismSpectrum::Analysis::ceilingDb-prismSpectrum::Analysis::floorDb)*area.getHeight();
        };
        const bool both=visible(PrismAudioProcessor::spectrumIn) && visible(PrismAudioProcessor::spectrumOut);
        for (int tap=0;tap<2;++tap)
        {
            if (!visible(tap==0?PrismAudioProcessor::spectrumIn:PrismAudioProcessor::spectrumOut)) continue;
            const auto colour=tap==0?input:output;
            // Each peak occupies its semitone cell, with a narrow gap between
            // neighbouring notes. The same note-to-x map draws the piano.
            const double half=(both && tap==1)?0.27:0.42;
            for (int note=keys::first();note<=keys::last();++note)
            {
                const float db=spectrumAnalysis.noteLevel(tap,note);
                if (db<=prismSpectrum::Analysis::floorDb) continue;
                float left=noteX(note-half),right=noteX(note+half),top=levelY(db);
                if (!smooth)
                {
                    left=static_cast<float>(juce::roundToInt(left));
                    right=static_cast<float>(juce::roundToInt(right));
                    top=static_cast<float>(juce::roundToInt(top));
                }
                if (right<=left || top>=area.getBottom()) continue;
                g.setColour(colour.withAlpha(tap==0?0.14f:0.21f));
                g.fillRect(left,top,right-left,area.getBottom()-top);
                g.setColour(colour.withAlpha(tap==0?0.65f:0.95f));
                g.fillRect(left,top,right-left,std::min(1.0f,area.getBottom()-top));
            }
        }
    }

    void paintSpectrum(juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto& palette=processor.componentPalette();
        const auto input=prismTheme::colour(palette,prismTheme::spectrumIn);
        const auto output=prismTheme::colour(palette,prismTheme::spectrumOut);
        const auto axis=prismTheme::colour(palette,prismTheme::text);
        const auto settings=processor.getSpectrumSettings();
        const auto y=[&](float db) { return area.getY()+(prismSpectrum::Analysis::ceilingDb-db)
            /(prismSpectrum::Analysis::ceilingDb-prismSpectrum::Analysis::floorDb)*area.getHeight(); };
        g.setFont(juce::FontOptions(9.0f));
        if (visible(PrismAudioProcessor::spectrumIn)) { g.setColour(input); g.drawText("IN",juce::roundToInt(area.getX()),0,22,11,juce::Justification::centredLeft); }
        if (visible(PrismAudioProcessor::spectrumOut)) { g.setColour(output); g.drawText("OUT",juce::roundToInt(area.getX())+23,0,28,11,juce::Justification::centredLeft); }
        if (spectrumFrozen) { g.setColour(axis); g.drawText("FROZEN",juce::roundToInt(area.getX())+115,0,55,11,juce::Justification::centredLeft); }
        g.setColour(axis); g.drawText("dBFS",juce::roundToInt(area.getRight())-47,0,45,11,juce::Justification::centredRight);
        for (int db : {0,-30,-60,-90})
            g.drawText(juce::String(db),juce::roundToInt(area.getRight())+1,juce::roundToInt(y(static_cast<float>(db)))-(db == -90 ? 10 : 5),24,10,juce::Justification::centredLeft);
        if (!spectrumAnalysis.available()) return;
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(area.getSmallestIntegerContainer());
        if (settings.isKeysMode())
        {
            paintNoteSpectrum(g,area,input,output,settings.antiAlias);
            return;
        }
        const int columns=juce::jmax(1,juce::roundToInt(area.getWidth()));
        const bool smooth=settings.antiAlias;
        for (int tap=0;tap<2;++tap)
        {
            if (!visible(tap==0 ? PrismAudioProcessor::spectrumIn : PrismAudioProcessor::spectrumOut)) continue;
            juce::Path line, rasterLine, rasterFill;
            float lastX=area.getX();
            int previousY=0;
            for (int col=0;col<=columns;++col)
            {
                const float n=static_cast<float>(col)/static_cast<float>(columns);
                const float hz=prismEq::frequencyAt(n);
                if (hz>rate*0.5) break;
                lastX=area.getX()+n*area.getWidth();
                const double half=0.5/static_cast<double>(columns);
                const float db=spectrumAnalysis.level(tap,hz,prismEq::frequencyAt(static_cast<float>(n-half)),prismEq::frequencyAt(static_cast<float>(n+half)));
                if (smooth)
                {
                    if (col==0) line.startNewSubPath(lastX,y(db)); else line.lineTo(lastX,y(db));
                }
                else
                {
                    const int px=juce::roundToInt(lastX), py=juce::roundToInt(y(db));
                    if (col==0) previousY=py;
                    const int top=std::min(previousY,py), bottom=std::max(previousY,py);
                    rasterLine.addRectangle(static_cast<float>(px),static_cast<float>(top),1.0f,static_cast<float>(bottom-top+1));
                    const int height=juce::roundToInt(area.getBottom())-py;
                    if (height>0) rasterFill.addRectangle(static_cast<float>(px),static_cast<float>(py),1.0f,static_cast<float>(height));
                    previousY=py;
                }
            }
            const auto colour=tap==0?input:output;
            g.setColour(colour.withAlpha(tap==0?0.09f:0.13f));
            if (smooth)
            {
                auto fill=line; fill.lineTo(lastX,area.getBottom()); fill.lineTo(area.getX(),area.getBottom()); fill.closeSubPath();
                g.fillPath(fill);
            }
            else g.fillPath(rasterFill);
            g.setColour(colour.withAlpha(tap==0?0.55f:0.85f));
            if (smooth) g.strokePath(line,juce::PathStrokeType(1.0f));
            else g.fillPath(rasterLine);
        }
    }
    int selected=-1,dragIndex=-1;
    unsigned int lastDisplayedSolo=0;
    bool groupDrag=false;
    bool fine=false, frequencyDragged=false;
    juce::Point<float> dragOrigin;
    std::array<bool,prismEq::pointCount> selection {}, draggingPoints {};
    std::array<float,prismEq::pointCount> startFrequencies {},startGains {},startKillLow{},startKillHigh{};
    std::array<bool,prismEq::pointCount> draggingKillRanges{};
    PrismEQPointPanel pointPanel;
    void toggleSelection(int index)
    {
        const size_t n=static_cast<size_t>(index);
        if (!selection[n]) { selection[n]=true; selectPoint(index,true); return; }
        selection[n]=false;
        if (selected==index)
        {
            for (int i=0;i<prismEq::pointCount;++i) if (selection[static_cast<size_t>(i)]) { selectPoint(i,true); return; }
            dismissPointControls();
        }
        repaint();
    }
    void selectPoint(int index, bool retainGroup=false, bool showPanel=true)
    {
        if (index < 0) { dismissPointControls(); return; }
        if (!showPanel) { pointPanel.closeTextEditors(false); pointPanel.setVisible(false); }
        if (!retainGroup) selection.fill(false);
        selection[static_cast<size_t>(index)]=true;
        if (selected!=index) { if(!monitorLatch.getToggleState()) processor.setSoloPoint(-1); pointPanel.resetManualPosition(); }
        selected = index;
        pointPanel.bind(index, pointColour(index));
        const auto& snapshot = snapshots[static_cast<size_t>(index)];
        pointPanel.setDynamicVisible(snapshot.dynamic);
        pointPanel.setBypassed(snapshot.bypass);
        pointPanel.refreshFilterControls(snapshot.type,snapshot.slope,snapshot.killed);
        pointPanel.refreshTargets(); pointPanel.refreshChannelAndSolo();
        placePanel(); pointPanel.setVisible(showPanel); repaint();
    }
    void placePanel()
    {
        if (selected < 0 || getWidth() < pointPanel.desiredWidth() || getHeight() < pointPanel.desiredHeight()) return;
        const auto pos = position(selected);
        constexpr int margin = 4, offset = 16;
        const int width = pointPanel.desiredWidth();
        const int height=pointPanel.desiredHeight();
        const int px = juce::roundToInt(pos.x);
        // Prefer the right of the point, then flip at the right edge.
        const int right = px + offset;
        const int x = right + width <= getWidth()-margin ? right : px-offset-width;
        const auto area = plot().getSmallestIntegerContainer();
        pointPanel.setMovementArea(getLocalBounds());
        if (pointPanel.hasManualPosition()) pointPanel.clampPosition(pointPanel.getPosition());
        else pointPanel.clampPosition({x, area.getBottom()-30-height-margin});
    }
    void togglePoint(int index)
    {
        auto& p = points[static_cast<size_t>(index)];
        if (read(p.created) < 0.5f) return;
        write(p.bypass, read(p.bypass) < 0.5f ? 1.0f : 0.0f);
        refresh();
    }
    void deletePoint(int index)
    {
        auto& p = points[static_cast<size_t>(index)];
        if (read(p.created) < 0.5f) return;
        processor.clearSoloPoint(index);
        if (selected == index) dismissPointControls(true);
        selection[static_cast<size_t>(index)]=false;
        // Explicit deletion frees the slot and its point-specific CC mappings.
        for (const auto* field : {"Created", "Bypass", "Frequency", "Gain", "Q", "Type", "Slope", "Channel", "Dynamic", "Threshold", "Range", "Attack", "Release", "Tilt", "External", "Timing", "KillLow", "KillHigh", "KillSlope"})
            processor.clearMidiLearn(processor.pointId(index, field));
        // Clear all target slots belonging to the deleted point before recycling its ID.
        const int first = prismfx::sequencer::pointTargetChoice(index, 0);
        for (int slot=0;slot<prismfx::envelope::slotCount;++slot)
        {
            auto* destination=processor.parameters.getParameter(prismfx::sequencer::envTargetId(slot));
            const int assigned=juce::roundToInt(read(destination));
            if((assigned>=first&&assigned<first+3)||assigned==prismfx::sequencer::tiltTargetChoice(index)||assigned==prismfx::sequencer::slopeTargetChoice(index)||assigned==prismfx::sequencer::killBoundaryTargetChoice(index,0)||assigned==prismfx::sequencer::killBoundaryTargetChoice(index,1)||assigned==prismfx::sequencer::firstPointBypassTargetChoice+index)
                processor.removeEnvelopeTarget(slot);
        }
        for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
        for (int slot = 0; slot < prismfx::sequencer::targetSlotCount; ++slot)
        {
            auto* choice = processor.parameters.getParameter(prismfx::sequencer::targetParameterId(slot, bank));
            const int assigned = juce::roundToInt(read(choice));
            if ((assigned >= first && assigned < first + 3) || assigned==prismfx::sequencer::tiltTargetChoice(index) || assigned==prismfx::sequencer::slopeTargetChoice(index) || assigned==prismfx::sequencer::killBoundaryTargetChoice(index,0) || assigned==prismfx::sequencer::killBoundaryTargetChoice(index,1) || assigned==prismfx::sequencer::firstPointBypassTargetChoice+index)
            {
                write(choice, 0.0f);
                write(processor.parameters.getParameter(prismfx::sequencer::targetEnabledParameterId(slot, bank)), 1.0f);
                write(processor.parameters.getParameter(prismfx::sequencer::targetDepthParameterId(slot, bank)), 1.0f);
                write(processor.parameters.getParameter(prismfx::sequencer::targetPhaseParameterId(slot, bank)), 0.0f);
            }
        }
        for (int slot=0; slot<prismEq::killCount; ++slot)
            if (juce::roundToInt(read(kills[static_cast<size_t>(slot)].assignment)) == index+1)
                assignKill(slot,0);
        write(p.created, 0.0f); refresh(); helpFor(selected);
    }
    static float read(Param* p) { return p->convertFrom0to1(p->getValue()); }
    static void change(Param* p,float v) { p->setValueNotifyingHost(p->convertTo0to1(v)); }
    static void write(Param* p,float v) { p->beginChangeGesture(); change(p,v); p->endChangeGesture(); }
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedLeft(26.0f).withTrimmedRight(26.0f).withTrimmedTop(12.0f).withTrimmedBottom(18.0f); }
    float xFor(float hz) const { return plot().getX()+prismEq::frequencyPosition(hz)*plot().getWidth(); }
    float yFor(float db) const { return plot().getY()+(prismEq::maxGain-db)/(prismEq::maxGain-prismEq::minGain)*plot().getHeight(); }
    juce::Point<float> graphPosition(int i, float hz, float gain) const
    {
        const auto& p=snapshots[static_cast<size_t>(i)];
        return {xFor(std::min(hz,static_cast<float>(prismEq::frequencyLimit(rate)))),
                yFor(prismEq::usesGain(p.type) ? gain : 0.0f)};
    }
    // The numbered handle, hit test and popup anchor all use the base position.
    juce::Point<float> position(int i) const
    {
        const auto n=static_cast<size_t>(i);
        return graphPosition(i,baseHz[n],baseGain[n]);
    }
    // The non-interactive endpoint follows the same effective gain as the curve.
    // Combine sequencer frequency/gain and Dynamic EQ before drawing one line.
    juce::Point<float> effectivePosition(int i) const
    {
        const auto& p=snapshots[static_cast<size_t>(i)];
        return graphPosition(i,p.hz,std::clamp(p.gain+p.dynamicOffset,prismEq::minGain,prismEq::maxGain));
    }
    static juce::Colour pointColour(int i)
    {
        // Point/band 5 must be distinguishable from the active Kill red.
        if (i == 4) return juce::Colour(0xfff58e32);
        return juce::Colour::fromHSV(std::fmod(0.55f+static_cast<float>(i)*0.61803399f,1.0f),0.60f,0.91f,1.0f);
    }
    int hit(juce::Point<float> pos) const
    {
        if (selected>=0 && snapshots[static_cast<size_t>(selected)].created && position(selected).getDistanceFrom(pos)<=9.0f) return selected;
        int closest=-1; float distance=9.0f;
        for (int i=0;i<prismEq::pointCount;++i) if (snapshots[static_cast<size_t>(i)].created)
        { const float d=position(i).getDistanceFrom(pos); if (d<=distance) { closest=i; distance=d; } }
        return closest;
    }
    void paintKeyboard(juce::Graphics& g, juce::Rectangle<float> area)
    {
        namespace keys = prismEq::keyboard;
        const auto keyboard = area.removeFromBottom(30.0f);
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(keyboard.getSmallestIntegerContainer());
        const auto keyX = [&](double note) { return keyboard.getX() + keys::edge(note) * keyboard.getWidth(); };
        const auto ink = prismTheme::colour(processor.componentPalette(), prismTheme::text);
        const auto dark = prismTheme::colour(processor.componentPalette(), prismTheme::mainPanelBackground);
        // White keys span the gaps between their centres; black keys overlay the upper portion.
        for (int note = keys::first() - 2; note <= keys::last() + 2; ++note)
        {
            if (keys::black(note)) continue;
            const int before = keys::black(note - 1) ? 2 : 1;
            const int after = keys::black(note + 1) ? 2 : 1;
            const float left = keyX(note - before * 0.5), right = keyX(note + after * 0.5);
            if (right <= left) continue;
            g.setColour(ink.withAlpha(0.16f));
            g.fillRect(left, keyboard.getY(), right - left, keyboard.getHeight());
            g.setColour(dark.withAlpha(0.8f));
            g.drawVerticalLine(juce::roundToInt(left), keyboard.getY(), keyboard.getBottom());
        }
        for (int note = keys::first(); note <= keys::last(); ++note)
        {
            if (!keys::black(note)) continue;
            const float left = keyX(note - 0.42), right = keyX(note + 0.42);
            g.setColour(dark.withAlpha(0.95f));
            g.fillRect(left, keyboard.getY(), right - left, 18.0f);
            g.setColour(ink.withAlpha(0.13f));
            g.drawRect(juce::Rectangle<float>(left, keyboard.getY(), right-left, 18.0f), 0.6f);
        }
        // Highlight each nearest-note cell. Split vertically when several points share a note.
        std::array<int, 144> counts {}, drawn {}; // 20 kHz is note 135, above the MIDI range.
        const auto noteFor = [this](const Snapshot& p) { return keys::nearest(std::min(p.hz, static_cast<float>(prismEq::frequencyLimit(rate)))); };
        for (const auto& p : snapshots)
            if (p.created) ++counts[static_cast<size_t>(noteFor(p))];
        for (int i = 0; i < prismEq::pointCount; ++i)
        {
            const auto& p = snapshots[static_cast<size_t>(i)];
            if (!p.created) continue;
            const int note = noteFor(p);
            const auto idx = static_cast<size_t>(note);
            const double half = keys::black(note) ? 0.42 : 0.5;
            const float left = keyX(note - half), right = keyX(note + half);
            const float h = (keys::black(note) ? 18.0f : 30.0f) / static_cast<float>(counts[idx]);
            const float y = keyboard.getY() + h * static_cast<float>(drawn[idx]++);
            g.setColour(pointColour(i).withAlpha(pointDimmed(p) ? 0.27f : (selection[static_cast<size_t>(i)] ? 0.95f : 0.72f)));
            g.fillRect(left, y, right - left, h);
        }
    }
    void paintModulationGuides(juce::Graphics& g, juce::Rectangle<float> area)
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(area.getSmallestIntegerContainer());
        for (int i=0; i<prismEq::pointCount; ++i)
        {
            const auto& p=snapshots[static_cast<size_t>(i)];
            if (!p.created) continue;
            const auto original=position(i);
            const auto current=effectivePosition(i);
            if (current.getDistanceFrom(original)<0.5f) continue;
            g.setColour(pointColour(i).withAlpha(pointDimmed(p)?0.25f:0.85f));
            g.drawLine(original.x,original.y,current.x,current.y,1.0f);
            g.fillEllipse(current.x-2.5f,current.y-2.5f,5.0f,5.0f);
        }
    }
    void paintPoint(juce::Graphics& g,int i)
    {
        const auto pos=position(i); const auto colour=pointColour(i).withAlpha(pointDimmed(snapshots[static_cast<size_t>(i)])?0.42f:1.0f);
        const juce::Rectangle<float> dot(pos.x-7.0f,pos.y-7.0f,14.0f,14.0f);
        g.setColour(prismTheme::colour(processor.componentPalette(),prismTheme::mainPanelBackground)); g.fillEllipse(dot);
        g.setColour(colour); g.drawEllipse(dot,1.4f); if (selection[static_cast<size_t>(i)]) g.drawEllipse(dot.expanded(2.5f),1.0f);
        if(processor.isSoloPoint(i)) { g.setColour(prismTheme::ink(*this,juce::Colour(0xffd2b84f))); g.drawEllipse(dot.expanded(4.0f),1.1f); }
        if (visible(PrismAudioProcessor::pointLabels))
        { g.setFont(juce::FontOptions(9.0f,juce::Font::bold)); g.drawText(juce::String(i+1),dot.getSmallestIntegerContainer(),juce::Justification::centred); }
    }
    void endDrag()
    {
        for (size_t i=0;i<points.size();++i) if (draggingPoints[i])
        { if(draggingKillRanges[i]) {points[i].killLow->endChangeGesture();points[i].killHigh->endChangeGesture();} else {points[i].frequency->endChangeGesture(); points[i].gain->endChangeGesture();} draggingPoints[i]=false;draggingKillRanges[i]=false; }
        dragIndex=-1;
    }
    void helpFor(int i)
    {
        setMouseCursor(i>=0?juce::MouseCursor::DraggingHandCursor:juce::MouseCursor::NormalCursor);
        if (i<0) { showHelp(getTooltip()); return; }
        const auto& p=snapshots[static_cast<size_t>(i)];
        if(p.type==prismEq::FilterType::kill) {
            const auto low=std::min(p.killLow,p.killHigh),high=std::max(p.killLow,p.killHigh);
            showHelp("POINT "+juce::String(i+1)+" | Kill, "+(low<=prismEq::minHz?juce::String("DC"):juce::String(low,1)+" Hz")+" - "+(high>=prismEq::maxHz?juce::String("Nyquist"):juce::String(high,1)+" Hz")+(p.bypass?" (bypassed)":p.killed?" (killed)":" (ready)")+". Drag to move; scroll width.");return;
        }
        auto detail = juce::String(prismEq::filterNames[static_cast<size_t>(p.type)]) + ", " + juce::String(p.hz,1) + " Hz";
        if (prismEq::usesGain(p.type)) detail += ", " + juce::String(p.gain,2) + " dB";
        if (prismEq::usesSlope(p.type)) detail += ", " + juce::String(p.slope,1) + " dB/oct";
        const bool q = p.killed || prismEq::usesQ(p.type,p.slope);
        if (q) detail += ", Q " + juce::String(p.q,2);
        detail += ", " + juce::String(prismEq::channelNames[static_cast<size_t>(p.channel)]);
        if (p.timing!=prismEq::TimingMode::all) detail += ", " + juce::String(prismEq::timingNames[static_cast<size_t>(p.timing)]);
        showHelp("POINT "+juce::String(i+1)+" | "+detail+(p.bypass?" (bypassed)":p.killed?" (killed)":"")+(q?". Drag to move; scroll Q.":". Drag to move."));
    }
    float graphFrequency(float normalized) const noexcept
    {
        const float hz=std::min(static_cast<float>(prismEq::frequencyLimit(rate)),prismEq::frequencyAt(normalized));
        return processor.isNoteSnapEnabled() ? prismEq::keyboard::snapFrequency(hz,rate) : hz;
    }
    void toggleSolo(int index, bool requireSelection = true)
    {
        if (index<0 || index>=prismEq::pointCount || (requireSelection && index!=selected)
            || read(points[static_cast<size_t>(index)].created)<0.5f) return;
        if(monitorLatch.getToggleState()) processor.toggleSoloPoint(index);
        else processor.setSoloPoint(processor.isSoloPoint(index) ? -1 : index);
        pointPanel.refreshChannelAndSolo(); repaint();
    }
    void toggleNoteSnap()
    {
        processor.setNoteSnapEnabled(!processor.isNoteSnapEnabled()); repaint();
        showHelp(processor.isNoteSnapEnabled() ? "SNAP | Graph frequency edits snap to the nearest musical note." : "SNAP | Free graph frequency editing.");
    }
    static constexpr int freezeMenuId=90;
    void addFreezeMenu(juce::PopupMenu& m)
    {
        m.addItem(freezeMenuId,"Freeze spectrum",spectrumFrozen || (spectrumAnalysis.available() && (processor.graphDisplay() & (PrismAudioProcessor::spectrumIn | PrismAudioProcessor::spectrumOut)) != 0),spectrumFrozen);
    }
    void toggleSpectrumFreeze()
    {
        if (!spectrumFrozen && !spectrumAnalysis.available()) return;
        spectrumFrozen=!spectrumFrozen; frozenRate=processor.getEqSampleRate();
        if (!spectrumFrozen) spectrumAnalysis.clear();
        updateSpectrum(); repaint();
    }
    void graphMenu()
    {
        juce::PopupMenu m; m.setLookAndFeel(&getLookAndFeel());
        m.addItem(1,"Snap to Note",true,processor.isNoteSnapEnabled());
        addFreezeMenu(m);
        addDisplayMenu(m);
        juce::Component::SafePointer<PrismEQGraph> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[safe](int result)
        { if (safe!=nullptr) { if (result==1) safe->toggleNoteSnap(); else if (result==freezeMenuId) safe->toggleSpectrumFreeze(); else safe->handleDisplayMenu(result); } });
    }
    void pointKillMenu(int i, juce::Component& anchor)
    {
        juce::PopupMenu m; m.setLookAndFeel(&getLookAndFeel());
        for (int slot=0;slot<prismEq::killCount;++slot)
        {
            const int a=juce::roundToInt(read(kills[static_cast<size_t>(slot)].assignment));
            m.addItem(slot+1,"Kill " + juce::String(slot+1) + (a>0 ? " (" + assignmentCaption(a) + ")" : ""),true,a==i+1);
        }
        juce::Component::SafePointer<PrismEQGraph> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor),[safe,i](int result)
        {
            if (safe != nullptr && result>=1 && result<=prismEq::killCount && safe->selected==i)
                safe->assignKill(result-1,i+1);
        });
    }
    void menu(int i)
    {
        juce::PopupMenu m; m.setLookAndFeel(&getLookAndFeel());
        m.addItem(1,read(points[static_cast<size_t>(i)].bypass)>=0.5f?"Enable point":"Bypass point"); m.addItem(2,"Reset gain",snapshots[static_cast<size_t>(i)].type!=prismEq::FilterType::kill);
        juce::PopupMenu kill;
        for (int slot=0;slot<prismEq::killCount;++slot)
        {
            const int a=juce::roundToInt(read(kills[static_cast<size_t>(slot)].assignment));
            kill.addItem(10+slot,"Kill " + juce::String(slot+1) + (a>0 ? " (" + assignmentCaption(a) + ")" : ""),true,a==i+1);
        }
        m.addSubMenu("Assign to Kill switch",kill);
        m.addItem(4,"Solo band",true,processor.isSoloPoint(i));
        const bool dynamicSupported=prismEq::usesGain(snapshots[static_cast<size_t>(i)].type);
        const bool dynamicEnabled=dynamicSupported && read(points[static_cast<size_t>(i)].dynamic)>=0.5f;
        m.addItem(6,"Dynamic EQ",dynamicSupported,dynamicEnabled);
        const bool external=read(points[static_cast<size_t>(i)].external)>=0.5f;
        juce::PopupMenu detector;
        detector.addItem(7,"Internal input",true,!external);
        detector.addItem(8,"External sidechain",true,external);
        m.addSubMenu("Dynamic EQ detector",detector,dynamicEnabled);
        juce::PopupMenu timingMenu;
        const int currentTiming=juce::roundToInt(read(points[static_cast<size_t>(i)].timing));
        for (int choice=0;choice<3;++choice)
            timingMenu.addItem(30+choice,prismEq::timingNames[static_cast<size_t>(choice)],true,currentTiming==choice);
        m.addSubMenu("Signal part",timingMenu,snapshots[static_cast<size_t>(i)].type!=prismEq::FilterType::kill);
        m.addItem(5,"Snap to Note",true,processor.isNoteSnapEnabled());
        addFreezeMenu(m);
        addDisplayMenu(m);
        juce::Component::SafePointer<PrismEQGraph> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[safe,i](int result)
        {
            if (safe==nullptr || result==0) return;
            if (safe->handleDisplayMenu(result)) return;
            if (result==freezeMenuId) { safe->toggleSpectrumFreeze(); return; }
            auto& p=safe->points[static_cast<size_t>(i)]; if (read(p.created)<0.5f) return;
            if (result==1) safe->togglePoint(i);
            else if (result==2) write(p.gain,0.0f);
            else if (result==4) safe->toggleSolo(i);
            else if (result==6 && prismEq::usesGain(prismEq::filterType(juce::roundToInt(read(p.type)))))
                write(p.dynamic,read(p.dynamic)<0.5f?1.0f:0.0f);
            else if ((result==7 || result==8) && prismEq::usesGain(prismEq::filterType(juce::roundToInt(read(p.type)))) && read(p.dynamic)>=0.5f)
                write(p.external,result==8?1.0f:0.0f);
            else if (result>=30 && result<=32) write(p.timing,static_cast<float>(result-30));
            else if (result==5) { safe->toggleNoteSnap(); return; }
            else if (result>=10 && result<10+prismEq::killCount) safe->assignKill(result-10,i+1);
            safe->refresh(); safe->helpFor(safe->selected);
        });
    }
};
