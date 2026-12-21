#include "Catalog.h"
#include <algorithm>
#include <map>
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
    auto copy = items;
    for (auto& entry : copy)
        if (entry.sourcePath.isNotEmpty()) entry.available = juce::File (entry.sourcePath).exists();
    return copy;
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
        if (item.id() == id) { fn (item); saveLocked(); break; }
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
    if (! folder.isDirectory()) return;
    {
        const juce::ScopedLock guard (lock);
        customRoots.addIfNotAlreadyThere (folder); saveLocked();
    }
    scan (true);
}
void InstrumentCatalog::scan (bool force)
{
    if (busy.exchange (true)) return;
    forceScan.store (force);
    if (! startThread()) { busy.store (false); setStatus ("Não foi possível iniciar a deteção"); }
}
std::vector<InstrumentEntry> InstrumentCatalog::inspect (const juce::File& file, bool& success)
{
    std::vector<InstrumentEntry> result;
    success=false;
    const auto scanner = scannerFile();
    if (! scanner.existsAsFile()) return result;
    const auto output = directory.getNonexistentChildFile ("scan", ".xml");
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
                if (entry.description.loadFromXml (*node) && entry.description.numOutputChannels > 0)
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
    setStatus ("A procurar instrumentos"); progress.store (0);
    if (! scannerFile().existsAsFile())
    {
        setStatus ("Scanner em falta no pacote VST3"); busy.store (false); return;
    }
    juce::Array<juce::File> candidates;
    for (const auto& root : roots())
    {
        if (threadShouldExit()) break;
        if (! root.isDirectory()) continue;
        juce::Array<juce::File> found;
        root.findChildFiles (found, juce::File::findFilesAndDirectories, true, "*.vst3");
       #if CHANNEL_BROWSER_VST2
        root.findChildFiles (found, juce::File::findFiles, true, "*.dll");
       #endif
        for (const auto& f : found)
        {
            // A VST3 bundle contains a binary with the same extension.
            // Inspect the bundle once, rather than its internal binary as well.
            bool insideBundle = false;
            for (auto parent = f.getParentDirectory(); parent != root && parent != parent.getParentDirectory(); parent = parent.getParentDirectory())
                if (parent.getFileExtension().equalsIgnoreCase (".vst3")) { insideBundle = true; break; }
            if (! insideBundle) candidates.addIfNotAlreadyThere (f);
        }
    }
    const auto previous = entries();
    std::map<juce::String,juce::int64> previousFiles, nextFiles;
    { const juce::ScopedLock guard(lock); previousFiles=checkedFiles; }
    std::vector<InstrumentEntry> found;
    const bool force = forceScan.load();
    int failures = 0;
    for (const auto& file : candidates)
    {
        if (threadShouldExit()) break;
        const auto path=file.getFullPathName();
        setStatus ("A verificar " + juce::String (progress.load()+1) + "/" + juce::String (candidates.size()) + ": " + file.getFileNameWithoutExtension());
        const auto stamp=fileStamp(file);
        const auto cached=previousFiles.find(path);
        if (!force && cached!=previousFiles.end() && cached->second==stamp)
        {
            for(const auto& entry : previous)
                if(entry.sourcePath==path || (entry.sourcePath.isEmpty() && entry.description.fileOrIdentifier==path)) found.push_back(entry);
            nextFiles[path]=stamp;
        }
        else
        {
            bool success=false;
            auto inspected=inspect(file,success);
            found.insert(found.end(),inspected.begin(),inspected.end());
            if(success) nextFiles[path]=stamp;
            else ++failures;
            if (! inspected.empty())
            {
                const juce::ScopedLock guard (lock);
                for (auto entry : inspected)
                {
                    auto existing = std::find_if (items.begin(), items.end(),
                        [&] (const InstrumentEntry& other) { return other.id() == entry.id(); });
                    if (existing != items.end())
                    {
                        entry.favourite = existing->favourite;
                        entry.note = existing->note;
                        entry.uses = existing->uses;
                        *existing = entry;
                    }
                    else items.push_back (entry);
                }
                saveLocked();
            }
        }
        ++progress;
    }
    if (! threadShouldExit())
    {
        const juce::ScopedLock guard (lock);
        // Preserve edits made while the scan was running and collapse duplicate IDs.
        std::map<juce::String,InstrumentEntry> old;
        for (const auto& entry : items) old[entry.id()] = entry;
        std::map<juce::String,InstrumentEntry> unique;
        for (auto entry : found)
        {
            const auto id = entry.id();
            if (auto it = old.find (id); it != old.end())
            { entry.favourite = it->second.favourite; entry.note = it->second.note; entry.uses = it->second.uses; }
            unique[id] = entry;
        }
        // Retain previously discovered entries when a plug-in is removed or
        // its inspection fails. This also preserves notes and favourites.
        for (auto& pair : old)
        {
            if (unique.find (pair.first) != unique.end()) continue;
            auto entry = pair.second;
            if (entry.sourcePath.isEmpty()) entry.sourcePath = entry.description.fileOrIdentifier;
            entry.available = juce::File (entry.sourcePath).exists();
            unique[pair.first] = entry;
        }
        for (auto& pair : unique)
        {
            auto& entry = pair.second;
            if (entry.sourcePath.isEmpty()) entry.sourcePath = entry.description.fileOrIdentifier;
            entry.available = juce::File (entry.sourcePath).exists();
        }
        checkedFiles=std::move(nextFiles);
        items.clear();
        for (const auto& pair : unique) items.push_back (pair.second);
        int availableCount = 0;
        for (const auto& entry : items) if (entry.available) ++availableCount;
        statusText = juce::String (availableCount) + " plugins disponíveis · " +
                     juce::String (int(items.size())-availableCount) + " em falta · " +
                     juce::String (failures) + " não verificados";
        saveLocked();
    }
    busy.store (false);
}
