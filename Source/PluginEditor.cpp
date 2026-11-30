#include "PluginEditor.h"
#include "Presets.h"

using namespace alphacox;
using namespace juce;

namespace
{
    const StringArray styleDescriptions
    {
        "CLEAN - transparent and precise, all-purpose",
        "CLASSIC - 70s-style VCA feedback, musical",
        "OPTO - optical cell: smooth release, vocals & bass",
        "VOCAL - wide automatic knee, levels vocals",
        "MASTERING - RMS + adaptive release, transparent",
        "BUS - glue for groups and mix bus",
        "PUNCH - lets transients through",
        "PUMPING - linear release, EDM-style pumping"
    };

    // Base layout (coordinates at 1120 x 760)
    const Rectangle<float> rDynamics  { 10.0f,  84.0f, 270.0f, 340.0f };
    const Rectangle<float> rMonitor   { 288.0f, 84.0f, 544.0f, 340.0f };
    const Rectangle<float> rTiming    { 840.0f, 84.0f, 270.0f, 340.0f };
    const Rectangle<float> rStyle     { 10.0f,  432.0f, 200.0f, 318.0f };
    const Rectangle<float> rSidechain { 218.0f, 432.0f, 320.0f, 318.0f };
    const Rectangle<float> rStereo    { 546.0f, 432.0f, 130.0f, 318.0f };
    const Rectangle<float> rCharacter { 684.0f, 432.0f, 160.0f, 318.0f };
    const Rectangle<float> rOutput    { 852.0f, 432.0f, 258.0f, 318.0f };

    Rectangle<int> at (const Rectangle<float>& panel, int x, int y, int w, int h)
    {
        return { (int) panel.getX() + x, (int) panel.getY() + y, w, h };
    }
}

//==============================================================================
void AlphaBackground::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // black background with dotted texture
    g.fillAll (theme::background);
    g.setColour (Colours::white.withAlpha (0.025f));
    for (float y = 2.0f; y < b.getHeight(); y += 5.0f)
        for (float x = (std::fmod (y, 10.0f) < 5.0f ? 2.0f : 4.5f); x < b.getWidth(); x += 5.0f)
            g.fillRect (x, y, 1.0f, 1.0f);

    // header strip
    const auto header = Rectangle<float> (6.0f, 6.0f, b.getWidth() - 12.0f, 70.0f);
    theme::drawPanel (g, header, {}, true);

    // logo
    {
        const auto logoArea = Rectangle<float> (26.0f, 8.0f, 330.0f, 54.0f);
        const auto font = theme::headingFont (52.0f).withExtraKerningFactor (0.10f);
        g.setFont (font);
        g.setColour (Colours::black);
        g.drawText ("ALPHA COX", logoArea.translated (2.0f, 3.0f), Justification::centredLeft, false);
        ColourGradient grad (Colour (0xffffe066), 0.0f, logoArea.getY() + 8.0f, Colour (0xffd9a000), 0.0f, logoArea.getBottom() - 6.0f, false);
        g.setGradientFill (grad);
        g.drawText ("ALPHA COX", logoArea, Justification::centredLeft, false);

        g.setFont (theme::labelFont (11.5f).withExtraKerningFactor (0.35f));
        g.setColour (theme::cream.withAlpha (0.7f));
        g.drawText ("DYNAMIC RANGE COMPRESSOR", Rectangle<float> (28.0f, 58.0f, 330.0f, 14.0f), Justification::centredLeft, false);
    }

    // header labels
    g.setFont (theme::labelFont (11.5f).withExtraKerningFactor (0.25f));
    g.setColour (theme::muted);
    g.drawText ("PRESET", Rectangle<float> (452.0f, 12.0f, 120.0f, 14.0f), Justification::centredLeft, false);
    g.drawText ("OVERSAMPLING", Rectangle<float> (816.0f, 12.0f, 150.0f, 14.0f), Justification::centredLeft, false);

    // model plate + power LED
    {
        const auto plate = Rectangle<float> (986.0f, 22.0f, 112.0f, 40.0f);
        theme::drawInset (g, plate, Colour (0xff0d0d0f), 3.0f);
        g.setColour (theme::orange.withAlpha (0.3f));
        g.fillEllipse (plate.getX() + 6.0f, plate.getCentreY() - 7.0f, 14.0f, 14.0f);
        g.setColour (theme::orange);
        g.fillEllipse (plate.getX() + 9.0f, plate.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setFont (theme::headingFont (14.0f).withExtraKerningFactor (0.05f));
        g.setColour (theme::yellow);
        g.drawText ("MODEL AC-1", plate.withTrimmedLeft (24.0f).withTrimmedBottom (14.0f), Justification::centred, false);
        g.setFont (theme::monoFont (9.5f));
        g.setColour (theme::muted);
        g.drawText ("v" JucePlugin_VersionString, plate.withTrimmedLeft (24.0f).withTrimmedTop (22.0f), Justification::centred, false);
    }

    for (auto& p : panels)
        theme::drawPanel (g, p.bounds, p.title, true);

    // note in the stereo panel
    g.setFont (theme::labelFont (11.5f));
    g.setColour (theme::muted);
    g.drawFittedText ("0% = DUAL MONO\n100% = LINKED\n\nM/S: MID and SIDE\ncompressed separately",
                      Rectangle<int> (556, 668, 110, 70), Justification::centred, 5);
}

//==============================================================================
AlphaCoxAudioProcessorEditor::AlphaCoxAudioProcessorEditor (AlphaCoxAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      osButtons (p.apvts, ids::oversampling, { "OFF", "2X", "4X" }, 3),
      threshold (p.apvts, ids::threshold, "Threshold", Knob::Size::Large),
      ratio (p.apvts, ids::ratio, "Ratio", Knob::Size::Small),
      knee (p.apvts, ids::knee, "Knee", Knob::Size::Small),
      range (p.apvts, ids::range, "Range", Knob::Size::Small),
      history (p),
      transfer (p),
      attack (p.apvts, ids::attack, "Attack", Knob::Size::Medium),
      release (p.apvts, ids::release, "Release", Knob::Size::Medium),
      hold (p.apvts, ids::hold, "Hold", Knob::Size::Small),
      lookahead (p.apvts, ids::lookahead, "Lookahead", Knob::Size::Small),
      autoRelease (p.apvts, ids::autoRelease, "AUTO RELEASE"),
      styleButtons (p.apvts, ids::style, { "CLEAN", "CLASSIC", "OPTO", "VOCAL", "MASTER", "BUS", "PUNCH", "PUMP" }, 2),
      scExternal (p.apvts, ids::scExternal, "EXTERNAL"),
      scListen (p.apvts, ids::scListen, "LISTEN", true),
      scHighpass (p.apvts, ids::scHighpass, "HP", Knob::Size::Small),
      scLowpass (p.apvts, ids::scLowpass, "LP", Knob::Size::Small),
      scBellFreq (p.apvts, ids::scBellFreq, "Bell", Knob::Size::Small),
      scBellGain (p.apvts, ids::scBellGain, "Gain", Knob::Size::Small, true),
      scCurve (p.apvts),
      stereoLink (p.apvts, ids::stereoLink, "Link", Knob::Size::Medium),
      midSide (p.apvts, ids::midSide, "MID/SIDE"),
      characterButtons (p.apvts, ids::character, { "OFF", "WARM", "PUNCH" }, 1),
      drive (p.apvts, ids::drive, "Drive", Knob::Size::Medium),
      inputGain (p.apvts, ids::inputGain, "Input", Knob::Size::Small, true),
      outputGain (p.apvts, ids::outputGain, "Output", Knob::Size::Small, true),
      mix (p.apvts, ids::mix, "Mix", Knob::Size::Small),
      autoGain (p.apvts, ids::autoGain, "AUTO GAIN"),
      bypass (p.apvts, ids::bypass, "BYPASS", true)
{
    setLookAndFeel (&lnf);
    tooltips.setLookAndFeel (&lnf);

    addAndMakeVisible (content);
    content.addAndMakeVisible (background);
    background.setPanels ({ { rDynamics, "DYNAMICS" }, { rMonitor, "MONITOR" }, { rTiming, "TIMING" },
                            { rStyle, "STYLE" }, { rSidechain, "SIDECHAIN" }, { rStereo, "STEREO" },
                            { rCharacter, "CHARACTER" }, { rOutput, "OUTPUT" } });

    // header
    content.addAndMakeVisible (grille);
    content.addAndMakeVisible (presetBox);
    const auto& presets = getFactoryPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        presetBox.addItem (presets[(size_t) i].name, i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { selectPreset (presetBox.getSelectedId() - 1); };
    presetBox.setTooltip ("Factory presets");

    for (auto* b : { &prevButton, &nextButton })
        content.addAndMakeVisible (b);
    prevButton.onClick = [this] { const int n = proc.getNumPrograms(); selectPreset ((proc.getCurrentProgram() - 1 + n) % n); };
    nextButton.onClick = [this] { const int n = proc.getNumPrograms(); selectPreset ((proc.getCurrentProgram() + 1) % n); };

    content.addAndMakeVisible (osButtons);
    osButtons.setTooltips ({ "No oversampling (zero latency)", "2x oversampling: less aliasing with fast attacks and saturation",
                             "4x oversampling: maximum quality (more CPU)" });

    for (Component* c : std::initializer_list<Component*> {
             &threshold, &ratio, &knee, &range, &history, &terminal, &grMeter, &transfer,
             &attack, &release, &hold, &lookahead, &autoRelease, &styleButtons, &styleInfo,
             &scExternal, &scListen, &scHighpass, &scLowpass, &scBellFreq, &scBellGain, &scCurve,
             &stereoLink, &midSide, &characterButtons, &drive,
             &inputGain, &outputGain, &mix, &autoGain, &bypass, &meters })
        content.addAndMakeVisible (c);

    styleButtons.setTooltips (styleDescriptions);
    characterButtons.setTooltips ({ "No saturation", "Warm asymmetric saturation (even harmonics)",
                                    "Punchy soft-clip (odd harmonics)" });
    autoRelease.setTooltip ("Adaptive release: fast on transients, slow on sustained material");
    scExternal.setTooltip ("Use the external sidechain input (route it from your DAW)");
    scListen.setTooltip ("Listen to the filtered detection signal");
    midSide.setTooltip ("Compress Mid and Side separately (use Link to tie them together)");
    autoGain.setTooltip ("Automatic makeup gain");
    bypass.setTooltip ("Bypass (keeps latency compensation)");

    styleInfo.setFont (theme::labelFont (13.0f));
    styleInfo.setColour (Label::textColourId, theme::cream.withAlpha (0.75f));
    styleInfo.setJustificationType (Justification::centredLeft);
    styleInfo.setMinimumHorizontalScale (0.7f);

    historyScratch.resize (2048);

    // size: resizable with a fixed aspect ratio
    setResizable (true, true);
    setResizeLimits (baseWidth / 2, baseHeight / 2, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);

    const int savedWidth = (int) proc.apvts.state.getProperty ("uiWidth", roundToInt (baseWidth * 0.85f));
    const int w = jlimit (baseWidth / 2, baseWidth * 2, savedWidth);
    setSize (w, roundToInt ((float) w * (float) baseHeight / (float) baseWidth));

    startTimerHz (30); // 30 fps is smooth for meters and keeps the GUI light
}

AlphaCoxAudioProcessorEditor::~AlphaCoxAudioProcessorEditor()
{
    stopTimer();
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

//==============================================================================
void AlphaCoxAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (theme::background);
}

void AlphaCoxAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.setTransform (AffineTransform::scale (scale));
    layoutContent();
    proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}

void AlphaCoxAudioProcessorEditor::layoutContent()
{
    background.setBounds (0, 0, baseWidth, baseHeight);

    // header
    grille.setBounds (366, 18, 70, 46);
    presetBox.setBounds (452, 28, 270, 34);
    prevButton.setBounds (728, 28, 36, 34);
    nextButton.setBounds (768, 28, 36, 34);
    osButtons.setBounds (816, 28, 156, 34);

    // dynamics
    threshold.setBounds (at (rDynamics, 45, 28, 180, 182));
    ratio.setBounds (at (rDynamics, 10, 214, 82, 116));
    knee.setBounds  (at (rDynamics, 94, 214, 82, 116));
    range.setBounds (at (rDynamics, 178, 214, 82, 116));

    // monitor
    history.setBounds  (at (rMonitor, 12, 30, 362, 234));
    terminal.setBounds (at (rMonitor, 12, 270, 362, 60));
    grMeter.setBounds  (at (rMonitor, 382, 30, 150, 124));
    transfer.setBounds (at (rMonitor, 382, 160, 150, 170));

    // timing
    attack.setBounds    (at (rTiming, 10, 30, 125, 140));
    release.setBounds   (at (rTiming, 135, 30, 125, 140));
    hold.setBounds      (at (rTiming, 20, 176, 105, 112));
    lookahead.setBounds (at (rTiming, 145, 176, 105, 112));
    autoRelease.setBounds (at (rTiming, 55, 298, 160, 30));

    // style
    styleButtons.setBounds (at (rStyle, 14, 32, 172, 210));
    styleInfo.setBounds (at (rStyle, 10, 250, 180, 56));

    // sidechain
    scExternal.setBounds (at (rSidechain, 14, 32, 140, 30));
    scListen.setBounds   (at (rSidechain, 166, 32, 140, 30));
    scHighpass.setBounds (at (rSidechain, 8, 70, 76, 120));
    scLowpass.setBounds  (at (rSidechain, 84, 70, 76, 120));
    scBellFreq.setBounds (at (rSidechain, 160, 70, 76, 120));
    scBellGain.setBounds (at (rSidechain, 236, 70, 76, 120));
    scCurve.setBounds    (at (rSidechain, 12, 198, 296, 108));

    // stereo
    stereoLink.setBounds (at (rStereo, 5, 32, 120, 146));
    midSide.setBounds    (at (rStereo, 12, 190, 106, 30));

    // character
    characterButtons.setBounds (at (rCharacter, 18, 32, 124, 100));
    drive.setBounds (at (rCharacter, 15, 144, 130, 150));

    // output
    inputGain.setBounds  (at (rOutput, 6, 30, 80, 116));
    outputGain.setBounds (at (rOutput, 86, 30, 80, 116));
    mix.setBounds        (at (rOutput, 6, 150, 80, 116));
    autoGain.setBounds   (at (rOutput, 90, 160, 76, 40));
    bypass.setBounds     (at (rOutput, 90, 208, 76, 40));
    meters.setBounds     (at (rOutput, 172, 32, 78, 276));
    autoGain.setButtonText ("AUTO GAIN");
}

//==============================================================================
void AlphaCoxAudioProcessorEditor::selectPreset (int index)
{
    if (! isPositiveAndBelow (index, proc.getNumPrograms()))
        return;
    proc.setCurrentProgram (index);
    presetBox.setSelectedId (index + 1, dontSendNotification);
}

void AlphaCoxAudioProcessorEditor::timerCallback()
{
    ++tickCount;

    const int n = proc.readHistory (historyScratch.data(), (int) historyScratch.size());
    const float thr = proc.apvts.getRawParameterValue (ids::threshold)->load();
    if (n > 0 || thr != lastThreshold)
    {
        lastThreshold = thr;
        history.push (historyScratch.data(), n);
        history.repaint();
    }

    const float inL = proc.inLevel[0].exchange (0.0f), inR = proc.inLevel[1].exchange (0.0f);
    const float outL = proc.outLevel[0].exchange (0.0f), outR = proc.outLevel[1].exchange (0.0f);
    const float gr = proc.currentGrDb.exchange (0.0f);

    grMeter.setGainReduction (gr);
    meters.setLevels (inL, inR, gr, outL, outR);
    transfer.refresh (Decibels::gainToDecibels (jmax (inL, inR), -100.0f));
    terminal.tick();

    if (tickCount % 3 == 0)
    {
        scCurve.refreshIfChanged();

        const int style = (int) proc.apvts.getRawParameterValue (ids::style)->load();
        if (style != lastStyle)
        {
            lastStyle = style;
            styleInfo.setText (styleDescriptions[jlimit (0, styleDescriptions.size() - 1, style)], dontSendNotification);
        }

        if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
            presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);

        const bool ext = proc.apvts.getRawParameterValue (ids::scExternal)->load() > 0.5f;
        const bool listen = proc.apvts.getRawParameterValue (ids::scListen)->load() > 0.5f;
        const int os = (int) proc.apvts.getRawParameterValue (ids::oversampling)->load();
        const int lat = proc.latencyReport.load();
        const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 44100.0;

        String sc = ext ? (proc.sidechainConnected.load() ? "EXTERNAL [LINKED]" : "EXTERNAL [NO BUS]") : "INTERNAL";
        if (listen)
            sc << "  >> LISTEN";

        terminal.setLines ({
            "ALPHA COX DYNAMICS ONLINE // " + String (styleName (style)),
            "OS " + String (os == 0 ? "OFF" : (os == 1 ? "2X" : "4X")) + "  LATENCY " + String (lat * 1000.0 / sr, 1) + " ms ("
                + String (lat) + " smp)",
            "SC " + sc + "  GR " + String (gr, 1) + " dB"
        });
    }
}
