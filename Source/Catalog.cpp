#include "Catalog.h"
#include <algorithm>
#include <map>
#include <future>
#include <chrono>
#include <set>
#include <windows.h>

namespace
{
juce::File moduleScanner()
{
    HMODULE module = nullptr;
    if (! GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              reinterpret_cast<LPCWSTR> (&moduleScanner), &module)) return {};
    std::array<wchar_t,32768> path {};
    const auto length = GetModuleFileNameW (module, path.data(), DWORD (path.size()));
    if (length == 0 || length >= path.size()) return {};
    const juce::File binary { juce::String (path.data()) };
    return binary.getParentDirectory().getParentDirectory()
                 .getChildFile ("Resources").getChildFile ("ChannelBrowserScanner.exe");
}
juce::int64 fileStamp(const juce::File& file)
{
    auto stamp=file.getLastModificationTime().toMilliseconds();
    if(file.isDirectory())
    {
        const auto binary=file.getChildFile("Contents").getChildFile("x86_64-win");
        for(const auto& child : binary.findChildFiles(juce::File::findFiles,false))
            stamp=std::max(stamp,child.getLastModificationTime().toMilliseconds());
        const auto metadata=file.getChildFile("Contents/Resources/moduleinfo.json");
        if(metadata.existsAsFile()) stamp=std::max(stamp,metadata.getLastModificationTime().toMilliseconds());
    }
    return stamp;
}
juce::File environmentFolder (const char* key, const char* fallback)
{
    return juce::File (juce::SystemStats::getEnvironmentVariable (key, fallback));
}
}

InstrumentCatalog::InstrumentCatalog()
    : Thread ("Channel Browser catalog"),
      directory (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("ChannelBrowser"))
{
    directory.createDirectory();
    directory.getChildFile ("Thumbnails").createDirectory();
    load();
}
InstrumentCatalog::~InstrumentCatalog() { stopThread (-1); }
juce::File InstrumentCatalog::scannerFile() const { return moduleScanner(); }

void InstrumentCatalog::load()
{
    if (auto xml = juce::XmlDocument::parse (directory.getChildFile ("catalog.xml")))
    {
        for (auto* child : xml->getChildIterator())
        {
            if (child->hasTagName("FILE"))
            {
                checkedFiles[child->getStringAttribute("path")]=child->getStringAttribute("stamp").getLargeIntValue();
                continue;
            }
            InstrumentEntry entry;
            if (auto* desc = child->getFirstChildElement())
                if (entry.description.loadFromXml (*desc))
                {
                    entry.stamp = child->getStringAttribute ("stamp").getLargeIntValue();
                    entry.favourite = child->getBoolAttribute ("favourite");
                    entry.hidden = child->getBoolAttribute ("hidden");
                    entry.note = child->getStringAttribute ("note");
                    entry.uses = child->getIntAttribute ("uses");
                    entry.sourcePath = child->getStringAttribute ("source", entry.description.fileOrIdentifier);
                    entry.available = juce::File (entry.sourcePath).exists();
                    items.push_back (entry);
                }
        }
        if (xml->getIntAttribute ("version", 0) < 2) checkedFiles.clear();
    }
    if (auto xml = juce::XmlDocument::parse (directory.getChildFile ("folders.xml")))
        for (auto* child : xml->getChildIterator())
            customRoots.addIfNotAlreadyThere (juce::File (child->getStringAttribute ("path")));
}
void InstrumentCatalog::saveLocked() const
{
    juce::XmlElement root ("CATALOG");
    root.setAttribute ("version", 2);
    for (const auto& entry : items)
    {
        auto* child = root.createNewChildElement ("ENTRY");
        child->setAttribute ("stamp", juce::String (entry.stamp));
        child->setAttribute ("favourite", entry.favourite);
        child->setAttribute ("hidden", entry.hidden);
        child->setAttribute ("note", entry.note);
        child->setAttribute ("uses", entry.uses);
        child->setAttribute ("source", entry.sourcePath);
        if (auto desc = entry.description.createXml()) child->addChildElement (desc.release());
    }
    for(const auto& file : checkedFiles)
    {
        auto* node=root.createNewChildElement("FILE");
        node->setAttribute("path",file.first);
        node->setAttribute("stamp",juce::String(file.second));
    }
    root.writeTo (directory.getChildFile ("catalog.xml"));
    juce::XmlElement folders ("FOLDERS");
    for (const auto& folder : customRoots)
        folders.createNewChildElement ("FOLDER")->setAttribute ("path", folder.getFullPathName());
    folders.writeTo (directory.getChildFile ("folders.xml"));
}
std::vector<InstrumentEntry> InstrumentCatalog::entries() const
{
    const juce::ScopedLock guard (lock);
    return items;
}
juce::String InstrumentCatalog::status() const
{
    const juce::ScopedLock guard (lock); return statusText;
}
void InstrumentCatalog::setStatus (const juce::String& text)
{
    const juce::ScopedLock guard (lock); statusText = text;
}
void InstrumentCatalog::update (const juce::String& id, const std::function<void(InstrumentEntry&)>& fn)
{
    const juce::ScopedLock guard (lock);
    for (auto& item : items)
        if (item.id() == id) { fn (item); saveLocked(); ++revision; break; }
}
juce::File InstrumentCatalog::thumbnail (const juce::String& id) const
{
    return directory.getChildFile ("Thumbnails").getChildFile (juce::String::toHexString (id.hashCode64()) + ".png");
}
juce::Array<juce::File> InstrumentCatalog::roots() const
{
    const auto program = environmentFolder ("ProgramFiles", "C:\\Program Files");
    const auto common = environmentFolder ("CommonProgramFiles", "C:\\Program Files\\Common Files");
    juce::Array<juce::File> result {
        common.getChildFile ("VST3"), program.getChildFile ("VSTPlugins"),
        program.getChildFile ("Steinberg").getChildFile ("VstPlugins"),
        common.getChildFile ("VST2")
    };
    const juce::ScopedLock guard (lock);
    for (const auto& root : customRoots) result.addIfNotAlreadyThere (root);
    return result;
}
void InstrumentCatalog::addFolder (const juce::File& folder)
{
    if (folder.getFileExtension().equalsIgnoreCase (".vst3")) { addPlugin (folder); return; }
    if (! folder.isDirectory()) return;
    {
        const juce::ScopedLock guard (lock);
        customRoots.addIfNotAlreadyThere (folder); saveLocked();
    }
    scan();
}
void InstrumentCatalog::addPlugin (const juce::File& selected)
{
    auto file = selected;
    // Selecting the binary inside a bundle also selects the bundle itself.
    for (auto parent = file.getParentDirectory(); parent != parent.getParentDirectory(); parent = parent.getParentDirectory())
        if (parent.getFileExtension().equalsIgnoreCase (".vst3")) { file = parent; break; }
    if (! file.exists() || ! file.getFileExtension().equalsIgnoreCase (".vst3")) return;
    {
        const juce::ScopedLock guard (lock);
        customRoots.addIfNotAlreadyThere (file);
        for (auto& entry : items)
            if (entry.sourcePath == file.getFullPathName()) entry.hidden = false;
        saveLocked(); ++revision;
    }
    scan();
}
void InstrumentCatalog::scan (bool force)
{
    const juce::ScopedLock guard (lock);
    if (busy.load()) { pendingScan = true; pendingForce = pendingForce || force; return; }
    busy.store (true);
    forceScan.store (force);
    if (! startThread()) { busy.store (false); statusText = "Não foi possível iniciar a procura"; }
}
std::vector<InstrumentEntry> InstrumentCatalog::inspect (const juce::File& file, bool& success)
{
    std::vector<InstrumentEntry> result;
    success=false;
    const auto scanner = scannerFile();
    if (! scanner.existsAsFile()) return result;
    const auto output = directory.getChildFile ("scan-" + juce::Uuid().toString() + ".xml");
    juce::ChildProcess child;
    if (! child.start (juce::StringArray { scanner.getFullPathName(), file.getFullPathName(), output.getFullPathName() }, 0))
        return result;
    const auto deadline = juce::Time::getMillisecondCounterHiRes() + 30000.0;
    while (! child.waitForProcessToFinish (100))
        if (threadShouldExit() || juce::Time::getMillisecondCounterHiRes() > deadline)
        { child.kill(); output.deleteFile(); return result; }
    if (child.getExitCode() == 0)
        if (auto xml = juce::XmlDocument::parse (output))
        {
            success=xml->hasTagName("SCAN");
            for (auto* node : xml->getChildIterator())
            {
                InstrumentEntry entry;
                if (entry.description.loadFromXml (*node))
                {
                    entry.stamp = fileStamp(file);
                    entry.sourcePath = file.getFullPathName();
                    result.push_back (entry);
                }
            }
        }
    output.deleteFile();
    return result;
}
void InstrumentCatalog::run()
{
    do
    {
        setStatus ("A procurar plugins"); progress.store (0);
        if (! scannerFile().existsAsFile())
        {
            const juce::ScopedLock guard (lock);
            statusText = "Scanner em falta no pacote VST3";
            busy.store (false);
            return;
        }

        juce::Array<juce::File> candidates;
        std::function<void(const juce::File&)> visit = [&] (const juce::File& folder)
        {
            if (threadShouldExit()) return;
            if (folder.getFileExtension().equalsIgnoreCase (".vst3"))
            {
                if (folder.exists()) candidates.addIfNotAlreadyThere (folder);
                return;
            }
           #if CHANNEL_BROWSER_VST2
            if (folder.isFile() && folder.getFileExtension().equalsIgnoreCase (".dll"))
            { candidates.addIfNotAlreadyThere (folder); return; }
           #endif
            if (! folder.isDirectory()) return;
            for (const auto& child : folder.findChildFiles (juce::File::findFilesAndDirectories, false))
            {
                if (child.getFileExtension().equalsIgnoreCase (".vst3")) candidates.addIfNotAlreadyThere (child);
               #if CHANNEL_BROWSER_VST2
                else if (child.getFileExtension().equalsIgnoreCase (".dll")) candidates.addIfNotAlreadyThere (child);
               #endif
                else if (child.isDirectory() && ! child.isSymbolicLink()) visit (child);
            }
        };
        for (const auto& root : roots()) visit (root);

        std::map<juce::String,juce::int64> cache;
        {
            const juce::ScopedLock guard (lock);
            cache = checkedFiles;
            bool changed = false;
            for (auto& entry : items)
            {
                const bool available = juce::File (entry.sourcePath).exists();
                if (entry.available != available) { entry.available = available; changed = true; }
            }
            if (changed) ++revision;
        }

        struct Result { juce::File file; juce::int64 stamp; bool ok; std::vector<InstrumentEntry> entries; };
        std::vector<std::future<Result>> workers;
        std::map<juce::String,juce::int64> nextCache;
        const bool force = forceScan.load();
        int failed = 0, saved = 0;
        size_t next = 0;
        while ((next < size_t(candidates.size()) || ! workers.empty()) && ! threadShouldExit())
        {
            while (next < size_t(candidates.size()) && workers.size() < 4)
            {
                const auto file = candidates[int(next++)];
                const auto path = file.getFullPathName();
                const auto stamp = fileStamp (file);
                const auto cached = cache.find (path);
                if (! force && cached != cache.end() && cached->second == stamp)
                {
                    nextCache[path] = stamp; ++progress;
                    continue;
                }
                setStatus ("A verificar " + file.getFileNameWithoutExtension() + " · " +
                           juce::String (progress.load()) + "/" + juce::String (candidates.size()));
                workers.push_back (std::async (std::launch::async, [this,file,stamp]
                {
                    Result result { file, stamp, false, {} };
                    result.entries = inspect (file, result.ok);
                    return result;
                }));
            }
            bool completed = false;
            for (size_t i = 0; i < workers.size();)
            {
                if (workers[i].wait_for (std::chrono::milliseconds (0)) != std::future_status::ready) { ++i; continue; }
                auto result = workers[i].get();
                workers.erase (workers.begin() + i);
                completed = true;
                ++progress;
                if (! result.ok) { ++failed; continue; }
                nextCache[result.file.getFullPathName()] = result.stamp;
                const juce::ScopedLock guard (lock);
                for (auto entry : result.entries)
                {
                    auto existing = std::find_if (items.begin(), items.end(),
                        [&] (const InstrumentEntry& other) { return other.id() == entry.id(); });
                    if (existing != items.end())
                    {
                        entry.favourite = existing->favourite;
                        entry.hidden = existing->hidden;
                        entry.note = existing->note;
                        entry.uses = existing->uses;
                        *existing = entry;
                    }
                    else items.push_back (entry);
                }
                if (! result.entries.empty()) ++revision;
                if (++saved % 10 == 0) saveLocked();
            }
            if (! completed && ! workers.empty()) juce::Thread::sleep (25);
        }
        // Futures finish before the catalog can be destroyed.
        workers.clear();
        {
            const juce::ScopedLock guard (lock);
            if (! threadShouldExit())
            {
                checkedFiles = std::move (nextCache);
                int available = 0;
                for (const auto& entry : items) if (entry.available) ++available;
                statusText = juce::String (available) + " plugins disponíveis · " +
                             juce::String (int(items.size())-available) + " em falta · " +
                             juce::String (failed) + " não verificados";
                saveLocked(); ++revision;
            }
            if (pendingScan && ! threadShouldExit())
            {
                forceScan.store (pendingForce);
                pendingScan = pendingForce = false;
            }
            else { busy.store (false); return; }
        }
    } while (! threadShouldExit());
    busy.store (false);
}
