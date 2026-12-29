#include "ui/SynthView.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{

constexpr int knobWidth = 44;
constexpr int menuWidth = 76;
constexpr int cellHeight = Knob::synthHeight;
constexpr int cellGap = 1;
constexpr int groupPadding = 4;
constexpr int groupTitleHeight = 18;
constexpr int inlineNameWidth = 58;
constexpr int groupGap = 6; // a rule runs through the middle of this gap
constexpr int columnPadding = 10;
constexpr int columnHeaderHeight = 44;
constexpr int modRowHeight = ModPanel::preferredHeight; // v1.1: four modulator rows
constexpr int displayRowHeight = 54;                    // the oscillator wave display and its Wave menu
constexpr int displayGap = 4;
constexpr int envelopeRowHeight = 64; // the draggable ADSR graphs (v0.11)
constexpr int levelBarWidth = 40;

enum class Kind
{
    knob,
    menu
};

struct CellSpec
{
    const char* id;
    const char* label;
    Kind kind = Kind::knob;
};

struct GroupSpec
{
    const char* name; // empty: no title
    std::vector<CellSpec> cells;
    bool inlineName = false;           // name at the left instead of on top (effects)
    const char* toggleId = nullptr;    // an on/off switch under the inline name (Delay: Ping-pong),
    const char* toggleLabel = nullptr; // or beside the title (Osc: phase reset)
    const char* toggleTooltip = nullptr;
    const char* waveId = nullptr;  // a row above the cells: this Wave menu, the wave display
    int oscillator = 0;            // which oscillator the display shows (1 or 2)
    const char* levelId = nullptr; // and a level bar beside it (v0.11)
    // A draggable ADSR graph above the cells (v0.11): attack, decay, sustain, release, curve.
    std::array<const char*, 5> envelopeIds{};
};

struct ColumnSpec
{
    const char* title;
    const char* trailer; // right side of the header: where the signal goes next
    juce::Colour colour;
    std::vector<std::vector<GroupSpec>> lines; // groups side by side on each line
};

std::vector<ColumnSpec> columnTable()
{
    using namespace ids;
    constexpr auto menu = Kind::menu;
    return {
        {"OSCILLATORS",
         "VCO",
         colours::oscillators,
         {{{"Osc 1",
            {{osc1Octave, "Octave"},
             {osc1Semi, "Semi"},
             {osc1Fine, "Fine"},
             {osc1Voices, "Unison"},
             {osc1Detune, "Detune"},
             {osc1Width, "Width"},
             {osc1Phase, "Phase"},
             {osc1PhaseRandom, "Rand"}},
            false,
            osc1PhaseReset,
            "RESET",
            "Reset: every note starts at the Phase knob (spread by Rand). Off: free-running, "
            "every note a little different, like analog",
            osc1Wave,
            1,
            osc1Level}},
          {{"Osc 2",
            {{osc2Octave, "Octave"},
             {osc2Semi, "Semi"},
             {osc2Fine, "Fine"},
             {osc2Voices, "Unison"},
             {osc2Detune, "Detune"},
             {osc2Width, "Width"},
             {osc2Phase, "Phase"},
             {osc2PhaseRandom, "Rand"}},
            false,
            osc2PhaseReset,
            "RESET",
            "Reset: every note starts at the Phase knob (spread by Rand). Off: free-running, "
            "every note a little different, like analog",
            osc2Wave,
            2,
            osc2Level}},
          {{"Sub",
            {{subWave, "Wave", menu}, {subOctave, "Octave", menu}, {subLevel, "Level"}},
            false,
            subFilter,
            "FILTER",
            "On: the sub goes through the filter with the oscillators. Off: it joins after the filter, "
            "so the lows stay solid while the filter sweeps"},
           {"Noise", {{noiseType, "Type", menu}, {noiseLevel, "Level"}, {noiseHighPass, "Hi-pass"}}}}}},
        {"FILTER",
         "VCF",
         colours::filter,
         {{{"Filter", {{filterType, "Type", menu}, {shapeCutoff, "Cutoff"}, {shapeResonance, "Reso"}}}},
          {{"",
            {{shapeEnvAmount, "Env amt"},
             {filterDrive, "Drive"},
             {filterKeyTrack, "Key trk"},
             {filterAccent, "Accent"}}}},
          {{"Filter env",
            {{filterEnvAttack, "Attack"},
             {filterEnvDecay, "Decay"},
             {filterEnvSustain, "Sustain"},
             {filterEnvRelease, "Release"},
             {filterEnvCurve, "Curve"}},
            false,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            0,
            nullptr,
            {filterEnvAttack, filterEnvDecay, filterEnvSustain, filterEnvRelease, filterEnvCurve}}}}},
        {"ENVELOPES",
         "VCA",
         colours::envelopes,
         {{{"Amp",
            {{shapeAttack, "Attack"},
             {shapeDecay, "Decay"},
             {shapeSustain, "Sustain"},
             {shapeRelease, "Release"}},
            false,
            envSync,
            "16THS",
            "Decay in 16ths: the amp and filter decays follow the tempo (as set at 145 BPM), so the notes "
            "stay "
            "as tight at 132 or 148",
            nullptr,
            0,
            nullptr,
            {shapeAttack, shapeDecay, shapeSustain, shapeRelease, nullptr}}},
          {{"Mod env",
            {{modEnvAttack, "Attack"},
             {modEnvDecay, "Decay"},
             {modEnvAmount, "Amount"},
             {modEnvTarget, "Target", menu}}}},
          {{"Voice",
            {{voiceMode, "Mode", menu},
             {voiceGlide, "Glide"},
             {voicePolyphony, "Voices"},
             {voiceBendRange, "Bend"}}}},
          {{"Vibrato", {{vibratoDepth, "Depth"}, {vibratoRate, "Rate"}, {vibratoDelay, "Delay"}}}}}},
        {"EFFECTS",
         "OUT",
         colours::effects,
         {{{"Drive", {{driveType, "Type", menu}, {driveAmount, "Amount"}, {driveBoost, "Boost"}}, true}},
          {{"Distort",
            {{distType, "Type", menu}, {distDrive, "Drive"}, {distTone, "Tone"}, {distMix, "Mix"}},
            true}},
          {{"Vowel", {{vowelPosition, "Vowel"}, {vowelMix, "Mix"}}, true},
           {"FX split", {{fxSplit, "Below"}}, true}},
          {{"Chorus",
            {{chorusMode, "Mode", menu}, {chorusRate, "Rate"}, {chorusDepth, "Depth"}, {chorusMix, "Mix"}},
            true}},
          {{"Delay",
            {{delayTime, "Time", menu}, {delayFeedback, "Fdbk"}, {delayMix, "Mix"}, {spaceDuck, "Duck"}},
            true,
            delayPingPong,
            "PING",
            "Ping-pong: repeats alternate left and right"}},
          {{"Reverb",
            {{reverbSize, "Size"},
             {reverbDamping, "Damp"},
             {reverbPreDelay, "Pre-dly"},
             {reverbShimmer, "Shimmer"},
             {reverbMix, "Mix"}},
            true}},
          {{"EQ", {{eqMode, "Mode", menu}, {eqLow, "Low"}, {eqMid, "Mid"}, {eqHigh, "High"}}, true}},
          {{"Mobile", {{mobileAmount, "Amount"}}, true},
           {"Master", {{lowCut, "Low cut"}, {lowMono, "Low mono"}, {masterGain, "Gain"}}, true}}}},
    };
}

int cellWidth(Kind kind)
{
    return kind == Kind::menu ? menuWidth : knobWidth;
}

} // namespace

struct SynthView::Cell
{
    std::unique_ptr<Knob> knob;
    std::unique_ptr<Menu> menu;
    Kind kind;

    juce::Component& component() { return knob != nullptr ? static_cast<juce::Component&>(*knob) : *menu; }
};

struct SynthView::Group
{
    juce::String name;
    bool inlineName = false;
    std::unique_ptr<juce::TextButton> toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttachment;
    std::unique_ptr<Menu> waveMenu;
    std::unique_ptr<OscDisplay> display;
    std::unique_ptr<LevelBar> level;
    std::unique_ptr<EnvelopeEditor> envelope;
    int oscillator = 0;
    std::vector<Cell> cells;
    juce::Rectangle<int> bounds;

    int width() const
    {
        int total = groupPadding * 2 + (inlineName ? inlineNameWidth : 0);
        for (const auto& cell : cells)
            total += cellWidth(cell.kind) + cellGap;
        return total - cellGap;
    }

    int height() const
    {
        return groupPadding * 2 + cellHeight + (inlineName || name.isEmpty() ? 0 : groupTitleHeight) +
               (display != nullptr ? displayRowHeight + displayGap : 0) +
               (envelope != nullptr ? envelopeRowHeight + displayGap : 0);
    }
};

struct SynthView::Column
{
    juce::String title, trailer;
    juce::Colour colour;
    int number = 0;
    std::vector<std::vector<Group>> lines;
    juce::Rectangle<int> bounds;

    int width() const
    {
        int widest = 0;
        for (const auto& line : lines)
        {
            int lineWidth = 0;
            for (const auto& group : line)
                lineWidth += group.width() + groupGap;
            widest = juce::jmax(widest, lineWidth - groupGap);
        }
        return widest + columnPadding * 2;
    }
};

SynthView::SynthView(juce::AudioProcessorValueTreeState& parameters)
    : kickPanel(parameters)
    , duckPanel(parameters)
    , gatePanel(parameters)
    , modPanel(parameters)
{
    neverTakeFocus(*this);

    auto build = [this, &parameters](const ColumnSpec& spec, int number)
    {
        auto column = std::make_unique<Column>();
        column->title = spec.title;
        column->trailer = spec.trailer;
        column->colour = spec.colour;
        column->number = number;
        for (const auto& lineSpec : spec.lines)
        {
            auto& line = column->lines.emplace_back();
            for (const auto& groupSpec : lineSpec)
            {
                auto& group = line.emplace_back();
                group.name = groupSpec.name;
                group.inlineName = groupSpec.inlineName;
                if (groupSpec.toggleId != nullptr)
                {
                    group.toggle = std::make_unique<juce::TextButton>(groupSpec.toggleLabel);
                    group.toggle->setClickingTogglesState(true);
                    group.toggle->setColour(juce::TextButton::buttonOnColourId, colours::paper);
                    group.toggle->setColour(juce::TextButton::textColourOnId, colours::ink);
                    giveLed(*group.toggle);
                    group.toggle->setTooltip(groupSpec.toggleTooltip);
                    group.toggleAttachment =
                        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                            parameters, groupSpec.toggleId, *group.toggle);
                    addAndMakeVisible(*group.toggle);
                }
                if (groupSpec.waveId != nullptr)
                {
                    group.waveMenu = std::make_unique<Menu>(parameters, groupSpec.waveId, "Wave", false);
                    group.display = std::make_unique<OscDisplay>();
                    group.display->setTooltip(
                        "One cycle of the wave from 0 degrees. Orange: where every note starts; shaded: the "
                        "range Rand spreads it over");
                    group.oscillator = groupSpec.oscillator;
                    addAndMakeVisible(*group.waveMenu);
                    addAndMakeVisible(*group.display);
                    if (groupSpec.levelId != nullptr)
                    {
                        group.level = std::make_unique<LevelBar>(parameters, groupSpec.levelId, "Level");
                        group.level->setTooltip(
                            "Oscillator level: drag up or down, double-click for the default");
                        addAndMakeVisible(*group.level);
                    }
                }
                if (groupSpec.envelopeIds.at(0) != nullptr)
                {
                    const auto& e = groupSpec.envelopeIds;
                    group.envelope = std::make_unique<EnvelopeEditor>(
                        parameters, EnvelopeEditor::Ids{e.at(0), e.at(1), e.at(2), e.at(3), e.at(4)},
                        spec.colour.darker(0.2f));
                    addAndMakeVisible(*group.envelope);
                }
                for (const auto& cellSpec : groupSpec.cells)
                {
                    auto& cell = group.cells.emplace_back();
                    cell.kind = cellSpec.kind;
                    if (cellSpec.kind == Kind::menu)
                        cell.menu = std::make_unique<Menu>(parameters, cellSpec.id, cellSpec.label);
                    else
                        cell.knob = std::make_unique<Knob>(parameters, cellSpec.id, cellSpec.label);
                    addAndMakeVisible(cell.component());

                    if (juce::String(cellSpec.id) == ids::fxSplit)
                        cell.knob->setTooltip(
                            "FX split: below this the bass goes around the drive, distortion, "
                            "chorus, delay and reverb, clean (about 150 Hz for a modern low "
                            "end); Off = everything through the effects");
                    // rc.7: with Decay in 16ths, the decays read as a share of a 16th.
                    if (juce::String(cellSpec.id) == ids::shapeDecay ||
                        juce::String(cellSpec.id) == ids::filterEnvDecay)
                    {
                        auto* sync = parameters.getRawParameterValue(ids::envSync);
                        cell.knob->textOverride = [sync](float ms, const Frame&) -> juce::String
                        {
                            if (sync->load() < 0.5f)
                                return {};
                            return juce::String(ms / (15000.0f / 145.0f), 2) + " 16th";
                        };
                    }
                    if (juce::String(cellSpec.id) == ids::spaceDuck)
                        cell.knob->setTooltip(
                            "Dips the delay and reverb while the sound plays; they bloom in the gaps");
                    if (juce::String(cellSpec.id) == ids::lowMono)
                        cell.knob->setTooltip(
                            "Everything below this is mono: a solid sub on any system. 0 = off");
                    if (juce::String(cellSpec.id) == ids::eqLow || juce::String(cellSpec.id) == ids::eqMid ||
                        juce::String(cellSpec.id) == ids::eqHigh)
                        // v1.6: an Isolator band fully down is silent: say so.
                        cell.knob->textOverride = [](float db, const Frame& frame)
                        {
                            return frame.effective.eqMode == choices::EqMode::isolator && db <= -11.95f
                                       ? juce::String("Kill")
                                       : juce::String();
                        };
                    if (juce::String(cellSpec.id) == ids::lowCut)
                        cell.knob->setTooltip("A high-pass on the whole sound, so a pad stays out of the "
                                              "kick and the bass. 0 = off");
                    if (juce::String(cellSpec.id) == ids::vowelPosition)
                        cell.knob->setTooltip("The sung vowel: oo, oh, ah, eh, ee. Mix turns the sound into "
                                              "a choir");
                    if (juce::String(cellSpec.id) == ids::reverbShimmer)
                        cell.knob->setTooltip("An octave up inside the reverb: the tail rises, angelic");
                    if (juce::String(cellSpec.id) == ids::osc1Voices)
                        osc1Unison = cell.knob.get();
                    if (juce::String(cellSpec.id) == ids::osc2Voices)
                        osc2Unison = cell.knob.get();
                    if (juce::String(cellSpec.id) == ids::osc1Phase)
                        osc1Phase = cell.knob.get();
                    if (juce::String(cellSpec.id) == ids::osc2Phase)
                        osc2Phase = cell.knob.get();
                    if (juce::String(cellSpec.id) == ids::osc1PhaseRandom)
                        osc1Random = cell.knob.get();
                    if (juce::String(cellSpec.id) == ids::osc2PhaseRandom)
                        osc2Random = cell.knob.get();
                }
            }
        }
        return column;
    };

    addChildComponent(kickPanel);
    addChildComponent(duckPanel);
    addAndMakeVisible(gatePanel);
    addAndMakeVisible(modPanel);
    const auto table = columnTable();
    for (size_t i = 0; i < table.size(); ++i)
        columns.push_back(build(table[i], static_cast<int>(i) + 1));

    neverTakeFocusDeep(*this);
}

SynthView::~SynthView() = default;

void SynthView::refresh(const Frame& frame, bool animate)
{
    auto refreshColumn = [&frame, animate](Column& column)
    {
        for (auto& line : column.lines)
            for (auto& group : line)
            {
                if (group.waveMenu != nullptr)
                {
                    group.waveMenu->refresh(frame);
                    group.display->refresh(group.oscillator == 1 ? frame.effective.osc1
                                                                 : frame.effective.osc2);
                    if (group.level != nullptr)
                        group.level->refresh(frame);
                }
                if (group.envelope != nullptr)
                    group.envelope->refresh(frame);
                for (auto& cell : group.cells)
                {
                    if (cell.knob != nullptr)
                        cell.knob->refresh(frame, animate);
                    else
                        cell.menu->refresh(frame);
                }
            }
    };
    if (kickPage)
        kickPanel.refresh(frame, animate);
    if (duckShown)
        duckPanel.refresh(frame, animate);
    gatePanel.refresh(frame, animate);
    modPanel.refresh(frame, animate);
    for (auto& column : columns)
        refreshColumn(*column);

    // Supersaw is always seven voices: the Unison count does not apply.
    auto updateUnison = [](Knob* knob, const dsp::OscillatorSettings& osc)
    {
        if (knob == nullptr)
            return;
        const bool applies = osc.wave != choices::OscWave::supersaw;
        const juce::String tip = !applies ? "Supersaw always uses 7 voices"
                                          : "Voices: 1 to 10, unevenly spread for a smooth, tight stack";
        if (knob->isEnabled() != applies)
        {
            knob->setEnabled(applies);
            knob->setAlpha(applies ? 1.0f : 0.4f);
        }
        if (knob->getTooltip() != tip)
            knob->setTooltip(tip);
    };
    updateUnison(osc1Unison, frame.effective.osc1);
    updateUnison(osc2Unison, frame.effective.osc2);

    // Phase and Rand only matter when the oscillator resets.
    auto updatePhase = [](Knob* knob, bool resets, const char* tooltip)
    {
        if (knob != nullptr && knob->isEnabled() != resets)
        {
            knob->setEnabled(resets);
            knob->setAlpha(resets ? 1.0f : 0.4f);
            knob->setTooltip(resets ? tooltip : "Free-running: turn RESET on to choose the start phase");
        }
    };
    constexpr auto phaseTip = "Where in the wave every note starts (0 = rising through zero)";
    constexpr auto randomTip = "Moves each note's start by a random amount around Phase: 100% = anywhere";
    updatePhase(osc1Phase, frame.effective.osc1.resetPhase, phaseTip);
    updatePhase(osc2Phase, frame.effective.osc2.resetPhase, phaseTip);
    updatePhase(osc1Random, frame.effective.osc1.resetPhase, randomTip);
    updatePhase(osc2Random, frame.effective.osc2.resetPhase, randomTip);
}

void SynthView::paint(juce::Graphics& g)
{
    g.fillAll(colours::ink); // the rules between columns and rows

    for (const auto& column : columns)
    {
        g.setColour(column->colour);
        g.fillRect(column->bounds);

        auto header = column->bounds.reduced(columnPadding, 0).removeFromTop(columnHeaderHeight);
        const auto title = juce::String(column->number) + separator() + column->title;
        const auto tagWidth = static_cast<float>(textWidth(labelFont(11.5f), title) + 20);
        auto tag =
            header.toFloat().withSizeKeepingCentre(header.toFloat().getWidth(), 26.0f).withWidth(tagWidth);
        g.setColour(colours::ink);
        g.fillRect(tag);
        g.setColour(column->colour);
        g.setFont(labelFont(11.5f));
        g.drawText(title, tag, juce::Justification::centred);
        drawPanelLabel(g, column->trailer + " " + triangleRight(), header, juce::Justification::centredRight,
                       10.5f);

        for (size_t l = 0; l < column->lines.size(); ++l)
        {
            const auto& line = column->lines[l];
            for (size_t i = 0; i < line.size(); ++i)
            {
                const auto& group = line[i];
                if (group.name.isNotEmpty())
                {
                    auto nameArea = group.bounds.reduced(groupPadding, groupPadding);
                    if (group.inlineName)
                        drawPanelLabel(g, group.name,
                                       group.toggle != nullptr ? nameArea.removeFromLeft(inlineNameWidth)
                                                                     .removeFromTop(nameArea.getHeight() / 2)
                                                               : nameArea.removeFromLeft(inlineNameWidth),
                                       group.toggle != nullptr ? juce::Justification::bottomLeft
                                                               : juce::Justification::centredLeft,
                                       10.5f);
                    else
                        drawPanelLabel(g, group.name, nameArea.removeFromTop(groupTitleHeight - 4),
                                       juce::Justification::topLeft, 10.5f);
                }
                if (i > 0) // a short rule between groups sharing a line
                {
                    g.setColour(colours::ink);
                    g.fillRect(group.bounds.getX() - groupGap / 2 - 1, group.bounds.getY() + 6, sizes::rule,
                               group.bounds.getHeight() - 12);
                }
            }
            if (l + 1 < column->lines.size() && !line.empty())
            {
                const int y = line.front().bounds.getBottom() + groupGap / 2 - 1;
                g.setColour(colours::ink);
                g.fillRect(column->bounds.getX() + columnPadding, y,
                           column->bounds.getWidth() - 2 * columnPadding, sizes::rule);
            }
        }
    }
}

int SynthView::heightNeeded() const
{
    int tallest = 0;
    for (const auto& column : columns)
    {
        int height = columnHeaderHeight + columnPadding;
        for (const auto& line : column->lines)
        {
            int lineHeight = 0;
            for (const auto& group : line)
                lineHeight = juce::jmax(lineHeight, group.height());
            height += lineHeight + groupGap;
        }
        tallest = juce::jmax(tallest, height - groupGap);
    }
    if (kickPage)
        return KickPanel::preferredHeight;
    return (duckShown ? DuckPanel::preferredHeight + sizes::rule : 0) + modRowHeight + sizes::rule + tallest;
}

bool SynthView::setElementLayout(bool kick, bool duck)
{
    if (kick == kickPage && duck == duckShown)
        return false;
    kickPage = kick;
    duckShown = duck;
    kickPanel.setVisible(kick);
    duckPanel.setVisible(duck);
    if (kick)
        kickPanel.toFront(false);
    resized();
    return true;
}

void SynthView::resized()
{
    auto layoutColumn = [](Column& column, juce::Rectangle<int> bounds)
    {
        column.bounds = bounds;
        auto area = bounds.reduced(columnPadding, 0);
        area.removeFromTop(columnHeaderHeight);
        for (auto& line : column.lines)
        {
            int lineHeight = 0;
            for (const auto& group : line)
                lineHeight = juce::jmax(lineHeight, group.height());
            auto lineArea = area.removeFromTop(lineHeight);
            area.removeFromTop(groupGap);

            // Groups share the line; the last one takes the slack.
            for (size_t i = 0; i < line.size(); ++i)
            {
                auto& group = line[i];
                int width = group.width();
                if (i + 1 == line.size())
                    width = lineArea.getWidth();
                group.bounds = lineArea.removeFromLeft(width).withHeight(lineHeight);
                lineArea.removeFromLeft(groupGap);

                auto cells = group.bounds.reduced(groupPadding);
                if (group.toggle != nullptr && group.inlineName)
                    group.toggle->setBounds(cells.withWidth(inlineNameWidth - 6)
                                                .withTrimmedTop(cells.getHeight() / 2 + 4)
                                                .withHeight(24));
                else if (group.toggle != nullptr) // beside the title
                    group.toggle->setBounds(cells.getX() + textWidth(labelFont(10.5f), group.name) + 12,
                                            cells.getY() - 3, 64, groupTitleHeight);
                if (group.inlineName)
                    cells.removeFromLeft(inlineNameWidth);
                else if (group.name.isNotEmpty())
                    cells.removeFromTop(groupTitleHeight);
                if (group.display != nullptr)
                {
                    auto row =
                        cells.removeFromTop(displayRowHeight).withWidth(group.width() - 2 * groupPadding);
                    cells.removeFromTop(displayGap);
                    group.waveMenu->setBounds(
                        row.removeFromLeft(menuWidth).withSizeKeepingCentre(menuWidth, 28));
                    row.removeFromLeft(8);
                    if (group.level != nullptr)
                    {
                        group.level->setBounds(row.removeFromRight(levelBarWidth));
                        row.removeFromRight(8);
                    }
                    group.display->setBounds(row);
                }
                if (group.envelope != nullptr)
                {
                    group.envelope->setBounds(
                        cells.removeFromTop(envelopeRowHeight).withWidth(group.width() - 2 * groupPadding));
                    cells.removeFromTop(displayGap);
                }
                for (auto& cell : group.cells)
                {
                    cell.component().setBounds(
                        cells.removeFromLeft(cellWidth(cell.kind)).withHeight(cellHeight));
                    cells.removeFromLeft(cellGap);
                }
            }
        }
    };

    auto area = getLocalBounds();
    // v1.8: the Kick page covers the synth (opaque, on top); the rest stays laid out underneath.
    kickPanel.setBounds(getLocalBounds());
    if (duckShown)
    {
        duckPanel.setBounds(area.removeFromTop(DuckPanel::preferredHeight));
        area.removeFromTop(sizes::rule);
    }
    auto mod = area.removeFromTop(modRowHeight);
    area.removeFromTop(sizes::rule);

    // Natural widths, with any extra width shared out evenly.
    int natural = 0;
    for (const auto& column : columns)
        natural += column->width();
    const int count = static_cast<int>(columns.size());
    const int extra = (area.getWidth() - natural - sizes::rule * (count - 1)) / count;
    for (auto& column : columns)
    {
        layoutColumn(*column, area.removeFromLeft(column->width() + extra));
        area.removeFromLeft(sizes::rule);
    }
    if (!columns.empty()) // the last column takes any rounding remainder
        columns.back()->bounds.setRight(getWidth());

    // v1.6 (Saar): the trance gate over Oscillators and Filter, the modulators over Envelopes and
    // Effects, their border on the columns' own.
    const int split = columns.size() > 2 ? columns[1]->bounds.getRight() : mod.getWidth() * 52 / 100;
    gatePanel.setBounds(mod.withRight(split));
    modPanel.setBounds(mod.withLeft(split + sizes::rule));
}

} // namespace elementary::ui
