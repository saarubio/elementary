#include "ui/DevPanel.h"

#include "core/ParameterIds.h"
#include "ui/Theme.h"

namespace elementary::ui
{
namespace
{

struct ControlSpec
{
    const char* id;
    const char* label;
    bool sharedWithShape = false; // also lives in the Shape strip (from v0.3)
};

struct GroupSpec
{
    const char* name;
    std::vector<ControlSpec> controls;
};

struct RowSpec
{
    const char* title;
    juce::Colour colour;
    std::vector<GroupSpec> groups;
};

std::vector<RowSpec> rowTable()
{
    using namespace ids;
    std::vector<GroupSpec> lfoGroups;
    const char* lfoNames[numLfos] = {"LFO 1", "LFO 2", "LFO 3"};
    for (int i = 0; i < numLfos; ++i)
        lfoGroups.push_back({lfoNames[i],
                             {{lfoShape[i], "Shape"},
                              {lfoRate[i], "Rate"},
                              {lfoDepth[i], "Depth"},
                              {lfoTarget[i], "Target"}}});

    return {
        {"OSCILLATORS",
         colours::oscillators,
         {{"Osc 1",
           {{osc1Wave, "Wave"},
            {osc1Octave, "Octave"},
            {osc1Semi, "Semi"},
            {osc1Fine, "Fine"},
            {osc1Level, "Level"},
            {osc1Unison, "Unison"},
            {osc1Detune, "Detune"},
            {osc1Width, "Width"}}},
          {"Osc 2",
           {{osc2Wave, "Wave"},
            {osc2Octave, "Octave"},
            {osc2Semi, "Semi"},
            {osc2Fine, "Fine"},
            {osc2Level, "Level"}}},
          {"Sub", {{subWave, "Wave"}, {subOctave, "Octave"}, {subLevel, "Level"}}},
          {"Noise", {{noiseType, "Type"}, {noiseLevel, "Level"}, {noiseHighPass, "High-pass"}}}}},
        {"FILTER",
         colours::filter,
         {{"Filter",
           {{filterType, "Type"},
            {shapeCutoff, "Cutoff", true},
            {shapeResonance, "Resonance", true},
            {shapeEnvAmount, "Env amt", true},
            {filterDrive, "Drive"},
            {filterKeyTrack, "Key track"},
            {filterAccent, "Accent"}}},
          {"Filter envelope",
           {{filterEnvAttack, "Attack"},
            {filterEnvDecay, "Decay"},
            {filterEnvSustain, "Sustain"},
            {filterEnvRelease, "Release"}}}}},
        {"ENVELOPES",
         colours::envelopes,
         {{"Amp",
           {{shapeAttack, "Attack", true},
            {shapeDecay, "Decay", true},
            {shapeSustain, "Sustain", true},
            {shapeRelease, "Release", true}}},
          {"Mod envelope",
           {{modEnvAttack, "Attack"},
            {modEnvDecay, "Decay"},
            {modEnvAmount, "Amount"},
            {modEnvTarget, "Target"}}},
          {"Voice",
           {{voiceMode, "Mode"},
            {voiceGlide, "Glide"},
            {voicePolyphony, "Voices"},
            {voiceBendRange, "Bend"}}}}},
        {"LFOs", colours::lfos, lfoGroups},
        {"EFFECTS",
         colours::effects,
         {{"Drive", {{driveType, "Type"}, {driveAmount, "Amount"}}},
          {"Mobile", {{mobileAmount, "Amount"}}},
          {"Chorus", {{chorusRate, "Rate"}, {chorusDepth, "Depth"}, {chorusMix, "Mix"}}},
          {"Delay", {{delayTime, "Time"}, {delayFeedback, "Feedback"}, {delayMix, "Mix"}}},
          {"Reverb",
           {{reverbSize, "Size"},
            {reverbDamping, "Damping"},
            {reverbPreDelay, "Pre-delay"},
            {reverbMix, "Mix"}}},
          {"EQ", {{eqLow, "Low"}, {eqMid, "Mid"}, {eqHigh, "High"}}},
          {"Master", {{masterGain, "Gain"}}}}},
    };
}

constexpr int knobCellWidth = 60;
constexpr int menuCellWidth = 96;
constexpr int cellGap = 4;
constexpr int cellHeight = 76;
constexpr int groupPadding = 8;
constexpr int groupNameHeight = 16;
constexpr int groupGap = 8;
constexpr int groupHeight = groupPadding * 2 + groupNameHeight + cellHeight;
constexpr int titleWidth = 104;
constexpr int rowPadding = 10;
constexpr int rowGap = 8;

} // namespace

// One knob or menu with its label, attached to a host parameter.
class DevPanel::Control final : public juce::Component
{
public:
    Control(juce::AudioProcessorValueTreeState& parameters, const ControlSpec& spec)
        : sharedWithShape(spec.sharedWithShape)
    {
        label.setText(spec.label, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        label.setInterceptsMouseClicks(false, false);
        neverTakeFocus(*this);
        neverTakeFocus(label);
        addAndMakeVisible(label);

        auto* parameter = parameters.getParameter(spec.id);
        jassert(parameter != nullptr);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameter))
        {
            menu = std::make_unique<juce::ComboBox>();
            menu->addItemList(choice->choices, 1);
            menuAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                parameters, spec.id, *menu);
            neverTakeFocus(*menu);
            addAndMakeVisible(*menu);
            return;
        }

        knob = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                              juce::Slider::TextBoxBelow);
        knob->setColour(juce::Slider::textBoxTextColourId, colours::text);
        knob->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        knob->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        knob->setTextBoxStyle(juce::Slider::TextBoxBelow, true, knobCellWidth, 14);
        knobAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            parameters, spec.id, *knob);
        knob->setDoubleClickReturnValue(true, parameter->convertFrom0to1(parameter->getDefaultValue()));
        neverTakeFocus(*knob);
        addAndMakeVisible(*knob);
    }

    int preferredWidth() const noexcept { return menu != nullptr ? menuCellWidth : knobCellWidth; }

    void paint(juce::Graphics& g) override
    {
        if (!sharedWithShape)
            return;
        // Small blue dot: this control also lives in the Shape strip.
        g.setColour(colours::title);
        g.fillEllipse(static_cast<float>(getWidth()) - 7.0f, 3.0f, 5.0f, 5.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        label.setBounds(area.removeFromTop(14));
        if (menu != nullptr)
        {
            area.removeFromTop(16);
            menu->setBounds(area.removeFromTop(26));
        }
        else
        {
            knob->setBounds(area.removeFromTop(cellHeight - 14));
        }
    }

private:
    bool sharedWithShape;
    juce::Label label;
    std::unique_ptr<juce::Slider> knob;
    std::unique_ptr<juce::ComboBox> menu;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> menuAttachment;
};

// A named cluster of controls on a light card, such as "Osc 1".
class DevPanel::Group final : public juce::Component
{
public:
    Group(juce::AudioProcessorValueTreeState& parameters, const GroupSpec& spec)
        : name(spec.name)
    {
        neverTakeFocus(*this);
        for (const auto& controlSpec : spec.controls)
        {
            controls.push_back(std::make_unique<Control>(parameters, controlSpec));
            addAndMakeVisible(*controls.back());
        }
    }

    int preferredWidth() const noexcept
    {
        int width = groupPadding * 2;
        for (const auto& control : controls)
            width += control->preferredWidth() + cellGap;
        return width - cellGap;
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(juce::Colours::white.withAlpha(0.6f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 10.0f);
        g.setColour(colours::title);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(name,
                   getLocalBounds().reduced(groupPadding, groupPadding / 2).removeFromTop(groupNameHeight),
                   juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(groupPadding);
        area.removeFromTop(groupNameHeight);
        for (auto& control : controls)
        {
            control->setBounds(area.removeFromLeft(control->preferredWidth()));
            area.removeFromLeft(cellGap);
        }
    }

private:
    juce::String name;
    std::vector<std::unique_ptr<Control>> controls;
};

struct DevPanel::Row
{
    juce::String title;
    juce::Colour colour;
    std::vector<std::unique_ptr<Group>> groups;
    juce::Rectangle<int> bounds;
};

DevPanel::DevPanel(juce::AudioProcessorValueTreeState& parameters)
{
    neverTakeFocus(*this);
    for (const auto& rowSpec : rowTable())
    {
        auto row = std::make_unique<Row>();
        row->title = rowSpec.title;
        row->colour = rowSpec.colour;
        for (const auto& groupSpec : rowSpec.groups)
        {
            row->groups.push_back(std::make_unique<Group>(parameters, groupSpec));
            addAndMakeVisible(*row->groups.back());
        }
        rows.push_back(std::move(row));
    }
}

DevPanel::~DevPanel() = default;

int DevPanel::layoutForWidth(int width)
{
    int y = 0;
    for (auto& row : rows)
    {
        const int left = titleWidth + rowPadding;
        const int right = width - rowPadding;
        int x = left;
        int lineTop = y + rowPadding;

        for (auto& group : row->groups)
        {
            const int groupWidth = group->preferredWidth();
            if (x > left && x + groupWidth > right) // wrap to the next line
            {
                x = left;
                lineTop += groupHeight + groupGap;
            }
            group->setBounds(x, lineTop, groupWidth, groupHeight);
            x += groupWidth + groupGap;
        }

        const int rowBottom = lineTop + groupHeight + rowPadding;
        row->bounds = {0, y, width, rowBottom - y};
        y = rowBottom + rowGap;
    }
    return y - rowGap;
}

void DevPanel::paint(juce::Graphics& g)
{
    for (const auto& row : rows)
    {
        g.setColour(row->colour);
        g.fillRoundedRectangle(row->bounds.toFloat(), 12.0f);
        g.setColour(colours::text);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(row->title, row->bounds.withWidth(titleWidth).reduced(14, 12).removeFromTop(20),
                   juce::Justification::centredLeft);
    }
}

void DevPanel::resized()
{
    layoutForWidth(getWidth());
}

} // namespace elementary::ui
