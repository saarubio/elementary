#include "ui/SynthView.h"

#include "core/ParameterIds.h"

namespace elementary::ui
{
namespace
{

constexpr int knobWidth = 44;
constexpr int menuWidth = 74;
constexpr int cellHeight = 60;
constexpr int cellGap = 4;
constexpr int groupPadding = 8;
constexpr int groupTitleHeight = 16;
constexpr int inlineNameWidth = 54;
constexpr int groupGap = 6;
constexpr int columnPadding = 10;
constexpr int columnHeaderHeight = 30;
constexpr int columnGap = 8;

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
    bool inlineName = false; // name at the left instead of on top (effects)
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
         "into filter",
         colours::oscillators,
         {{{"Osc 1",
            {{osc1Wave, "Wave", menu},
             {osc1Octave, "Octave"},
             {osc1Semi, "Semi"},
             {osc1Fine, "Fine"},
             {osc1Level, "Level"},
             {osc1Unison, "Unison"},
             {osc1Detune, "Detune"},
             {osc1Width, "Width"}}}},
          {{"Osc 2",
            {{osc2Wave, "Wave", menu},
             {osc2Octave, "Octave"},
             {osc2Semi, "Semi"},
             {osc2Fine, "Fine"},
             {osc2Level, "Level"},
             {osc2Unison, "Unison"},
             {osc2Detune, "Detune"},
             {osc2Width, "Width"}}}},
          {{"Sub", {{subWave, "Wave", menu}, {subOctave, "Octave", menu}, {subLevel, "Level"}}},
           {"Noise", {{noiseType, "Type", menu}, {noiseLevel, "Level"}, {noiseHighPass, "High-pass"}}}}}},
        {"FILTER",
         "",
         colours::filter,
         {{{"Filter", {{filterType, "Type", menu}, {shapeCutoff, "Cutoff"}, {shapeResonance, "Reso"}}}},
          {{"",
            {{shapeEnvAmount, "Env amt"},
             {filterDrive, "Drive"},
             {filterKeyTrack, "Key trk"},
             {filterAccent, "Accent"}}}},
          {{"Filter envelope",
            {{filterEnvAttack, "Attack"},
             {filterEnvDecay, "Decay"},
             {filterEnvSustain, "Sustain"},
             {filterEnvRelease, "Release"}}}}}},
        {"ENVELOPES",
         "",
         colours::envelopes,
         {{{"Amp",
            {{shapeAttack, "Attack"},
             {shapeDecay, "Decay"},
             {shapeSustain, "Sustain"},
             {shapeRelease, "Release"}}}},
          {{"Mod envelope",
            {{modEnvAttack, "Attack"},
             {modEnvDecay, "Decay"},
             {modEnvAmount, "Amount"},
             {modEnvTarget, "Target", menu}}}},
          {{"Voice",
            {{voiceMode, "Mode", menu},
             {voiceGlide, "Glide"},
             {voicePolyphony, "Voices"},
             {voiceBendRange, "Bend"}}}}}},
        {"EFFECTS",
         "out",
         colours::effects,
         {{{"Drive", {{driveType, "Type", menu}, {driveAmount, "Amount"}}, true}},
          {{"Chorus", {{chorusRate, "Rate"}, {chorusDepth, "Depth"}, {chorusMix, "Mix"}}, true}},
          {{"Delay", {{delayTime, "Time", menu}, {delayFeedback, "Fdbk"}, {delayMix, "Mix"}}, true}},
          {{"Reverb",
            {{reverbSize, "Size"}, {reverbDamping, "Damp"}, {reverbPreDelay, "Pre-dly"}, {reverbMix, "Mix"}},
            true}},
          {{"EQ", {{eqLow, "Low"}, {eqMid, "Mid"}, {eqHigh, "High"}}, true}},
          {{"Mobile", {{mobileAmount, "Amount"}}, true}, {"Master", {{masterGain, "Gain"}}, true}}}},
    };
}

ColumnSpec modTable()
{
    using namespace ids;
    std::vector<GroupSpec> lfos;
    const char* names[numLfos] = {"LFO 1", "LFO 2", "LFO 3"};
    for (int i = 0; i < numLfos; ++i)
        lfos.push_back({names[i],
                        {{lfoShape[i], "Shape", Kind::menu},
                         {lfoRate[i], "Rate", Kind::menu},
                         {lfoDepth[i], "Depth"},
                         {lfoTarget[i], "Target", Kind::menu}},
                        true});
    return {"LFOs", "tempo-synced", colours::lfos, {lfos}};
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
        return groupPadding * 2 + cellHeight + (inlineName || name.isEmpty() ? 0 : groupTitleHeight);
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
                for (const auto& cellSpec : groupSpec.cells)
                {
                    auto& cell = group.cells.emplace_back();
                    cell.kind = cellSpec.kind;
                    if (cellSpec.kind == Kind::menu)
                        cell.menu = std::make_unique<Menu>(parameters, cellSpec.id, cellSpec.label);
                    else
                        cell.knob = std::make_unique<Knob>(parameters, cellSpec.id, cellSpec.label);
                    addAndMakeVisible(cell.component());

                    if (juce::String(cellSpec.id) == ids::osc1Unison)
                        osc1Unison = cell.knob.get();
                    if (juce::String(cellSpec.id) == ids::osc2Unison)
                        osc2Unison = cell.knob.get();
                }
            }
        }
        return column;
    };

    modRow = build(modTable(), 0);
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
                for (auto& cell : group.cells)
                {
                    if (cell.knob != nullptr)
                        cell.knob->refresh(frame, animate);
                    else
                        cell.menu->refresh(frame);
                }
    };
    refreshColumn(*modRow);
    for (auto& column : columns)
        refreshColumn(*column);

    // Supersaw is always seven voices: the Unison count does not apply.
    auto updateUnison = [](Knob* knob, choices::OscWave wave)
    {
        const bool applies = wave != choices::OscWave::supersaw;
        if (knob != nullptr && knob->isEnabled() != applies)
        {
            knob->setEnabled(applies);
            knob->setAlpha(applies ? 1.0f : 0.4f);
            knob->setTooltip(applies ? juce::String() : "Supersaw always uses 7 voices");
        }
    };
    updateUnison(osc1Unison, frame.effective.osc1.wave);
    updateUnison(osc2Unison, frame.effective.osc2.wave);
}

void SynthView::paint(juce::Graphics& g)
{
    auto paintColumn = [&g](const Column& column)
    {
        g.setColour(column.colour);
        g.fillRoundedRectangle(column.bounds.toFloat(), 14.0f);

        auto header = column.bounds.reduced(columnPadding, 0).removeFromTop(columnHeaderHeight);
        if (column.number > 0)
        {
            const auto badge = header.removeFromLeft(18).withSizeKeepingCentre(18, 18).toFloat();
            g.setColour(colours::text);
            g.fillEllipse(badge);
            g.setColour(juce::Colours::white);
            g.setFont(numberFont(10.5f, true));
            g.drawText(juce::String(column.number), badge, juce::Justification::centred);
            header.removeFromLeft(8);
        }
        else
        {
            const auto badge = header.removeFromLeft(34).withSizeKeepingCentre(34, 16).toFloat();
            g.setColour(colours::text);
            g.fillRoundedRectangle(badge, 4.0f);
            g.setColour(juce::Colours::white);
            g.setFont(numberFont(9.0f, true));
            g.drawText("MOD", badge, juce::Justification::centred);
            header.removeFromLeft(8);
        }
        g.setColour(colours::text);
        g.setFont(uiFont(11.0f, true).withExtraKerningFactor(0.1f));
        g.drawText(column.title, header, juce::Justification::centredLeft);
        g.setColour(colours::text.withAlpha(0.7f));
        g.setFont(uiFont(10.5f));
        const auto trailer = column.number > 0 && column.trailer != "out"
                                 ? column.trailer + juce::String::fromUTF8(" \xe2\x86\x92")
                                 : column.trailer;
        g.drawText(trailer, header, juce::Justification::centredRight);

        for (const auto& line : column.lines)
            for (const auto& group : line)
            {
                g.setColour(juce::Colours::white.withAlpha(0.55f));
                g.fillRoundedRectangle(group.bounds.toFloat(), 10.0f);
                if (group.name.isEmpty())
                    continue;
                g.setColour(colours::title);
                g.setFont(uiFont(11.0f, true));
                auto nameArea = group.bounds.reduced(groupPadding, groupPadding);
                if (group.inlineName)
                    g.drawText(group.name, nameArea.removeFromLeft(inlineNameWidth),
                               juce::Justification::centredLeft);
                else
                    g.drawText(group.name, nameArea.removeFromTop(groupTitleHeight - 2),
                               juce::Justification::topLeft);
            }
    };

    paintColumn(*modRow);
    for (const auto& column : columns)
        paintColumn(*column);
}

void SynthView::resized()
{
    auto layoutColumn = [](Column& column, juce::Rectangle<int> bounds, bool spreadLine)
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

            // Groups share the line; the last one (or each one, when spreading) takes the slack.
            const int count = static_cast<int>(line.size());
            int natural = 0;
            for (const auto& group : line)
                natural += group.width();
            const int slack = juce::jmax(0, lineArea.getWidth() - natural - groupGap * (count - 1));
            for (size_t i = 0; i < line.size(); ++i)
            {
                auto& group = line[i];
                int width = group.width();
                if (spreadLine)
                    width += slack / count;
                else if (i + 1 == line.size())
                    width = lineArea.getWidth();
                group.bounds = lineArea.removeFromLeft(width).withHeight(lineHeight);
                lineArea.removeFromLeft(groupGap);

                auto cells = group.bounds.reduced(groupPadding);
                if (group.inlineName)
                    cells.removeFromLeft(inlineNameWidth);
                else if (group.name.isNotEmpty())
                    cells.removeFromTop(groupTitleHeight);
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
    const int modHeight = columnHeaderHeight + groupPadding * 2 + cellHeight + columnPadding;
    layoutColumn(*modRow, area.removeFromTop(modHeight), true);
    area.removeFromTop(columnGap);

    // Natural widths, with any extra width shared out evenly.
    int natural = 0;
    for (const auto& column : columns)
        natural += column->width();
    const int count = static_cast<int>(columns.size());
    const int extra = juce::jmax(0, area.getWidth() - natural - columnGap * (count - 1)) / count;
    for (auto& column : columns)
    {
        layoutColumn(*column, area.removeFromLeft(column->width() + extra), false);
        area.removeFromLeft(columnGap);
    }
}

} // namespace elementary::ui
