#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include <atomic>
#include <functional>
#include <map>

struct InstrumentEntry
{
    juce::PluginDescription description;
    juce::int64 stamp = 0;
    bool favourite = false;
    juce::String note;
    int uses = 0;
    juce::String sourcePath;
    bool available = true;
    bool hidden = false;
    juce::String id() const { return description.createIdentifierString(); }
};

class InstrumentCatalog final : private juce::Thread
{
public:
    InstrumentCatalog();
    ~InstrumentCatalog() override;
    void scan (bool force = false);
    void addFolder (const juce::File&);
    void addPlugin (const juce::File&);
    std::vector<InstrumentEntry> entries() const;
    void update (const juce::String& id, const std::function<void(InstrumentEntry&)>&);
    juce::File thumbnail (const juce::String& id) const;
    juce::File dataDirectory() const { return directory; }
    juce::File scannerFile() const;
    bool scanning() const noexcept { return busy.load(); }
    juce::String status() const;
    int checked() const noexcept { return progress.load(); }
    int version() const noexcept { return revision.load(); }

private:
    void run() override;
    void load();
    void saveLocked() const;
    juce::Array<juce::File> roots() const;
    std::vector<InstrumentEntry> inspect (const juce::File&, bool& success);
    void setStatus (const juce::String&);

    const juce::File directory;
    mutable juce::CriticalSection lock;
    std::vector<InstrumentEntry> items;
    std::map<juce::String,juce::int64> checkedFiles;
    juce::Array<juce::File> customRoots;
    juce::String statusText { "À espera da deteção" };
    std::atomic<bool> busy { false }, forceScan { false };
    std::atomic<int> progress { 0 }, revision { 0 };
    bool pendingScan = false, pendingForce = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InstrumentCatalog)
};
