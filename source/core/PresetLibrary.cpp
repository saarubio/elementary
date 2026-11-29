#include "core/PresetLibrary.h"

namespace elementary::presets
{

PresetLibrary::PresetLibrary(juce::File rootFolder)
    : root(std::move(rootFolder))
{
}

juce::File PresetLibrary::defaultRoot()
{
    return juce::File::getSpecialLocation(juce::File::userMusicDirectory)
        .getChildFile("Elementary")
        .getChildFile("Presets");
}

juce::File PresetLibrary::folderFor(const juce::String& element) const
{
    return root.getChildFile(element);
}

juce::Array<juce::File> PresetLibrary::list(const juce::String& element) const
{
    auto files =
        folderFor(element).findChildFiles(juce::File::findFiles, false, juce::String("*") + extension);
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
              { return nameOf(a).compareNatural(nameOf(b)) < 0; });
    return files;
}

juce::String PresetLibrary::cleanName(const juce::String& typed)
{
    return juce::File::createLegalFileName(typed.trim()).trim().substring(0, 64).trim();
}

juce::File PresetLibrary::fileFor(const juce::String& element, const juce::String& name) const
{
    return folderFor(element).getChildFile(cleanName(name) + extension);
}

juce::String PresetLibrary::nameOf(const juce::File& file)
{
    return file.getFileNameWithoutExtension();
}

bool PresetLibrary::save(const juce::File& file, const juce::ValueTree& wrappedState) const
{
    if (!file.getParentDirectory().createDirectory())
        return false;
    const auto xml = wrappedState.createXml();
    if (xml == nullptr)
        return false;
    juce::TemporaryFile temporary(file);
    if (!xml->writeTo(temporary.getFile()))
        return false;
    return temporary.overwriteTargetFileWithTemporary();
}

std::optional<juce::ValueTree> PresetLibrary::read(const juce::File& file)
{
    if (!file.existsAsFile())
        return std::nullopt;
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr)
        return std::nullopt;
    auto tree = juce::ValueTree::fromXml(*xml);
    if (!tree.isValid())
        return std::nullopt;
    return tree;
}

bool PresetLibrary::remove(const juce::File& file)
{
    return file.existsAsFile() && file.deleteFile();
}

} // namespace elementary::presets
