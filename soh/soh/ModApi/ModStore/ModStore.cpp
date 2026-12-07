#include "ModStore.h"
#include "StoreHttp.h"
#include "StoreInternal.h"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <thread>

#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <zip.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/GameRegistry.h>
#include <ship/window/Window.h>

#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ModApi/ModApi.h"
#include "soh/ModApi/ModTrust/ModTrust.h"
#include "soh/Notification/Notification.h"
#include "variables.h"

namespace {

using Json = nlohmann::json;
namespace fs = std::filesystem;

constexpr const char* CatalogUrl = "https://github.com/skijer/Shipwright/releases/download/mods/catalog.json";
constexpr const char* ReleaseUrl = "https://github.com/skijer/Shipwright/releases/latest/download/unbound-release.json";
constexpr size_t MaxDocumentBytes = 4 * 1024 * 1024;
constexpr size_t MaxPackageBytes = 512ull * 1024 * 1024;
constexpr const char* StateFileName = ".unbound-store.json";
constexpr const char* OperationsFileName = ".unbound-store-pending.json";
constexpr const char* PackageSuffix = ".o2r";
constexpr const char* PendingSuffix = ".pending";
constexpr const char* DisabledSuffix = ".disabled";
constexpr const char* DisableOperation = "disable";
constexpr const char* RemoveOperation = "remove";
constexpr const char* MigrateOperation = "migrate";
constexpr const char* AdoptOperation = "adopt";
constexpr const char* StoreFolderName = "neistore";
constexpr const char* ManifestFileName = "manifest.json";
#define CVAR_STORE_CHECK_AT_STARTUP CVAR_SETTING("ModStore.CheckAtStartup")
#define CVAR_STORE_SKIPPED_VERSION CVAR_SETTING("ModStore.SkippedVersion")

const std::regex ModId("^[a-z0-9_-]{1,64}$");

std::mutex sViewMutex;
StoreView sView;
bool sAnnounceNextRefresh = false;
bool sReleaseStaged = false;
std::vector<std::string> sAnnouncements;

class StoreWorker {
  public:
    ~StoreWorker() {
        {
            std::lock_guard<std::mutex> lock(mMutex);
            mStopping = true;
        }
        mWake.notify_all();
        if (mThread.joinable()) {
            mThread.join();
        }
    }

    void Post(std::function<void()> job) {
        Ship::GameServices* game = Ship::GameRegistry::GetCurrent();
        {
            std::lock_guard<std::mutex> lock(mMutex);
            mJobs.push_back([game, job = std::move(job)] {
                Ship::GameScope scope(game);
                job();
            });
            if (!mThread.joinable()) {
                mThread = std::thread([this] { Run(); });
            }
        }
        mWake.notify_one();
    }

  private:
    void Run() {
        while (true) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mMutex);
                mWake.wait(lock, [this] { return mStopping || !mJobs.empty(); });
                if (mStopping) {
                    return;
                }
                job = std::move(mJobs.front());
                mJobs.pop_front();
            }
            RunGuarded(job);
        }
    }

    static void RunGuarded(const std::function<void()>& job) {
        {
            std::lock_guard<std::mutex> lock(sViewMutex);
            sView.busy = true;
        }
        try {
            job();
        } catch (const std::exception& exception) {
            SPDLOG_ERROR("[ModStore] {}", exception.what());
            std::lock_guard<std::mutex> lock(sViewMutex);
            sView.status = std::string("Something went wrong: ") + exception.what();
        }
        std::lock_guard<std::mutex> lock(sViewMutex);
        sView.busy = false;
    }

    std::mutex mMutex;
    std::condition_variable mWake;
    std::deque<std::function<void()>> mJobs;
    std::thread mThread;
    bool mStopping = false;
};

StoreWorker& Worker() {
    static StoreWorker worker;
    return worker;
}

void SetStatus(const std::string& status) {
    std::lock_guard<std::mutex> lock(sViewMutex);
    sView.status = status;
}

fs::path PackagePath(const fs::path& modsDirectory, const std::string& id, const char* suffix = "") {
    return modsDirectory / (id + PackageSuffix + suffix);
}

fs::path StoreDirectory(const fs::path& modsDirectory) {
    return modsDirectory / StoreFolderName;
}

bool HasPackageFiles(const fs::path& directory, const std::string& id) {
    std::error_code error;
    for (const char* suffix : { "", PendingSuffix, DisabledSuffix }) {
        if (fs::exists(PackagePath(directory, id, suffix), error)) {
            return true;
        }
    }
    return false;
}

fs::path PackageDirectory(const fs::path& modsDirectory, const std::string& id) {
    const fs::path store = StoreDirectory(modsDirectory);
    if (HasPackageFiles(store, id) || !HasPackageFiles(modsDirectory, id)) {
        return store;
    }
    return modsDirectory;
}

Json LoadJsonFile(const fs::path& path) {
    std::ifstream input(path);
    if (!input) {
        return Json::object();
    }
    const Json object = Json::parse(input, nullptr, false);
    return object.is_object() ? object : Json::object();
}

void SaveJsonFile(const fs::path& path, const Json& object) {
    std::ofstream output(path, std::ios::trunc);
    output << object.dump(2) << '\n';
}

bool WriteFileReplacing(const fs::path& target, const std::vector<char>& data) {
    const fs::path temporary = target.string() + ".writing";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!output) {
            std::error_code ignored;
            fs::remove(temporary, ignored);
            return false;
        }
    }
    std::error_code error;
    fs::rename(temporary, target, error);
    return !error;
}

// Only the store worker reads files through it, so it takes no lock.
template <typename Value> class FileCache {
  public:
    template <typename Read> Value Get(const fs::path& path, Read read) {
        std::error_code error;
        const uintmax_t size = fs::file_size(path, error);
        if (error) {
            return {};
        }
        const fs::file_time_type time = fs::last_write_time(path, error);
        if (error) {
            return {};
        }
        auto cached = mEntries.find(path.string());
        if (cached != mEntries.end() && cached->second.size == size && cached->second.time == time) {
            return cached->second.value;
        }
        Value value = read(path);
        mEntries[path.string()] = { size, time, value };
        return value;
    }

  private:
    struct Entry {
        uintmax_t size;
        fs::file_time_type time;
        Value value;
    };
    std::map<std::string, Entry> mEntries;
};

std::string HashFile(const fs::path& path) {
    static FileCache<std::string> cache;
    return cache.Get(path, [](const fs::path& file) {
        std::ifstream input(file, std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        return ModTrust_HashBytes(bytes.data(), bytes.size());
    });
}

std::optional<std::string> ReadArchiveManifestName(const fs::path& package) {
    zip_t* archive = zip_open(package.string().c_str(), ZIP_RDONLY, nullptr);
    if (archive == nullptr) {
        return std::nullopt;
    }
    std::string text;
    zip_stat_t stat;
    const bool readable = zip_stat(archive, ManifestFileName, 0, &stat) == 0 && (stat.valid & ZIP_STAT_SIZE) != 0 &&
                          stat.size <= MaxDocumentBytes;
    if (readable) {
        text.resize(static_cast<size_t>(stat.size));
        zip_file_t* entry = zip_fopen(archive, ManifestFileName, 0);
        if (entry == nullptr || zip_fread(entry, text.data(), stat.size) != static_cast<zip_int64_t>(stat.size)) {
            text.clear();
        }
        if (entry != nullptr) {
            zip_fclose(entry);
        }
    }
    zip_close(archive);
    const Json manifest = Json::parse(text, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("name") || !manifest["name"].is_string()) {
        return std::nullopt;
    }
    return manifest["name"].get<std::string>();
}

std::optional<std::string> ReadManifestName(const fs::path& package) {
    static FileCache<std::optional<std::string>> cache;
    return cache.Get(package, ReadArchiveManifestName);
}

bool HasCatalogFileName(const fs::path& package, const StoreMod& mod) {
    const std::string stem = package.stem().string();
    return stem == mod.id || stem == fs::path(mod.build.file).stem().string();
}

// The manifest names a mod whatever the file was renamed to; only archives without one fall back to the file name.
std::optional<std::string> IdentifyCatalogMod(const fs::path& package, const StoreCatalog& catalog) {
    const std::optional<std::string> manifestName = ReadManifestName(package);
    if (manifestName && catalog.mods.count(*manifestName) != 0) {
        return manifestName;
    }
    for (const auto& [id, mod] : catalog.mods) {
        const bool matches = manifestName ? mod.name == *manifestName : HasCatalogFileName(package, mod);
        if (matches) {
            return id;
        }
    }
    return std::nullopt;
}

using UserCopies = std::map<std::string, std::vector<fs::path>>;

UserCopies FindUserCopies(const StoreCatalog& catalog) {
    const fs::path root = ModStore_ModsDirectory();
    const fs::path store = StoreDirectory(root);
    UserCopies copies;
    std::error_code error;
    auto entry = fs::recursive_directory_iterator(
        root, fs::directory_options::skip_permission_denied | fs::directory_options::follow_directory_symlink, error);
    for (; !error && entry != fs::recursive_directory_iterator(); entry.increment(error)) {
        std::error_code ignored;
        if (entry->path() == store) {
            entry.disable_recursion_pending();
            continue;
        }
        if (!entry->is_regular_file(ignored) || entry->path().extension() != PackageSuffix) {
            continue;
        }
        if (const auto id = IdentifyCatalogMod(entry->path(), catalog)) {
            copies[*id].push_back(entry->path());
        }
    }
    return copies;
}

const std::vector<fs::path>& CopiesOf(const UserCopies& copies, const std::string& id) {
    static const std::vector<fs::path> none;
    const auto found = copies.find(id);
    return found == copies.end() ? none : found->second;
}

std::string ToOperationPath(const fs::path& path) {
    return path.lexically_relative(ModStore_ModsDirectory()).generic_string();
}

std::optional<fs::path> FromOperationPath(const fs::path& modsDirectory, const std::string& entry) {
    const fs::path relative = fs::path(entry).lexically_normal();
    if (relative.empty() || relative.has_root_name() || relative.has_root_directory() || *relative.begin() == "..") {
        return std::nullopt;
    }
    return modsDirectory / relative;
}

std::set<std::string> ReadStrings(const Json& operations, const char* kind) {
    std::set<std::string> strings;
    for (const Json& value : operations.value(kind, Json::array())) {
        if (value.is_string()) {
            strings.insert(value.get<std::string>());
        }
    }
    return strings;
}

std::set<std::string> ReadOperation(const Json& operations, const char* kind) {
    std::set<std::string> ids;
    for (const std::string& id : ReadStrings(operations, kind)) {
        if (std::regex_match(id, ModId)) {
            ids.insert(id);
        }
    }
    return ids;
}

void SetOperation(const std::string& id, const char* kind) {
    const fs::path path = ModStore_ModsDirectory() / OperationsFileName;
    Json operations = LoadJsonFile(path);
    for (const char* other : { DisableOperation, RemoveOperation }) {
        std::set<std::string> ids = ReadOperation(operations, other);
        ids.erase(id);
        if (kind != nullptr && std::string(kind) == other) {
            ids.insert(id);
        }
        operations[other] = ids;
    }
    SaveJsonFile(path, operations);
}

StoreModState ReadCopiesState(const StoreMod& mod, const std::vector<fs::path>& copies) {
    const bool current = std::all_of(copies.begin(), copies.end(),
                                     [&mod](const fs::path& copy) { return HashFile(copy) == mod.build.hash; });
    return current ? StoreModState::Installed : StoreModState::Outdated;
}

StoreModState ReadState(const StoreMod& mod, const Json& operations, const std::vector<fs::path>& copies) {
    const fs::path mods = PackageDirectory(ModStore_ModsDirectory(), mod.id);
    std::error_code error;
    if (ReadOperation(operations, RemoveOperation).count(mod.id)) {
        return StoreModState::RemovedOnRestart;
    }
    if (ReadOperation(operations, DisableOperation).count(mod.id)) {
        return StoreModState::DisabledOnRestart;
    }
    if (fs::exists(PackagePath(mods, mod.id, PendingSuffix), error)) {
        return StoreModState::InstallsOnRestart;
    }
    if (fs::exists(PackagePath(mods, mod.id), error)) {
        const bool current = HashFile(PackagePath(mods, mod.id)) == mod.build.hash;
        return current ? StoreModState::Installed : StoreModState::Outdated;
    }
    if (!copies.empty()) {
        return ReadCopiesState(mod, copies);
    }
    if (fs::exists(PackagePath(mods, mod.id, DisabledSuffix), error)) {
        return StoreModState::Disabled;
    }
    return StoreModState::NotInstalled;
}

std::map<std::string, StoreModState> ReadStates(const StoreCatalog& catalog, const UserCopies& copies) {
    const Json operations = LoadJsonFile(ModStore_ModsDirectory() / OperationsFileName);
    std::map<std::string, StoreModState> states;
    for (const auto& [id, mod] : catalog.mods) {
        states[id] = ReadState(mod, operations, CopiesOf(copies, id));
    }
    return states;
}

void ScheduleCopyRemoval(const std::vector<fs::path>& copies) {
    if (copies.empty()) {
        return;
    }
    const fs::path path = ModStore_ModsDirectory() / OperationsFileName;
    Json operations = LoadJsonFile(path);
    std::set<std::string> entries = ReadStrings(operations, MigrateOperation);
    for (const fs::path& copy : copies) {
        entries.insert(ToOperationPath(copy));
    }
    operations[MigrateOperation] = entries;
    SaveJsonFile(path, operations);
}

// The copy is mounted while the game runs, so it can only move into the store at the next start.
void ScheduleAdoption(const std::string& id, const fs::path& copy) {
    const fs::path path = ModStore_ModsDirectory() / OperationsFileName;
    Json operations = LoadJsonFile(path);
    Json adoptions = operations.value(AdoptOperation, Json::object());
    adoptions[ToOperationPath(copy)] = id;
    operations[AdoptOperation] = adoptions;
    SaveJsonFile(path, operations);
}

// A store copy wins over the user's own: two archives of one mod make the loader drop one of them.
void ScheduleDuplicateRemoval(const UserCopies& copies) {
    const fs::path store = StoreDirectory(ModStore_ModsDirectory());
    for (const auto& [id, paths] : copies) {
        std::error_code error;
        const bool storeOwned =
            fs::exists(PackagePath(store, id), error) || fs::exists(PackagePath(store, id, PendingSuffix), error);
        if (storeOwned) {
            SPDLOG_INFO("[ModStore] {} has {} copy(ies) outside the store; they go at the next start", id,
                        paths.size());
            ScheduleCopyRemoval(paths);
        }
    }
}

StoreCatalog CopyCatalog() {
    std::lock_guard<std::mutex> lock(sViewMutex);
    return sView.catalog;
}

std::vector<fs::path> FindUserCopiesOf(const std::string& id) {
    return CopiesOf(FindUserCopies(CopyCatalog()), id);
}

bool IsRestartState(StoreModState state) {
    return state == StoreModState::InstallsOnRestart || state == StoreModState::DisabledOnRestart ||
           state == StoreModState::RemovedOnRestart;
}

void PublishStates() {
    const StoreCatalog catalog = CopyCatalog();
    auto states = ReadStates(catalog, FindUserCopies(catalog));
    const bool restartNeeded =
        std::any_of(states.begin(), states.end(), [](const auto& entry) { return IsRestartState(entry.second); });
    std::lock_guard<std::mutex> lock(sViewMutex);
    sView.states = std::move(states);
    sView.restartNeeded = sReleaseStaged || restartNeeded;
}

std::optional<std::string> DownloadSignedDocument(const char* url, SignedDocumentKind kind, std::string& error) {
    const StoreHttpResult download = ModStore_HttpsGet(url, MaxDocumentBytes);
    if (!download.error.empty()) {
        error = download.error;
        return std::nullopt;
    }
    auto payload = ModTrust_OpenSignedDocument(std::string(download.body.begin(), download.body.end()), kind);
    if (!payload) {
        error = "its signature does not match the key built into this Unbound";
    }
    return payload;
}

std::optional<StoreRelease> FetchNewerRelease(const std::string& skippedVersion) {
    std::string error;
    auto payload = DownloadSignedDocument(ReleaseUrl, SignedDocumentKind::Release, error);
    if (!payload) {
        SPDLOG_WARN("[ModStore] No release manifest: {}", error);
        return std::nullopt;
    }
    auto release = ModStore_ParseRelease(*payload);
    const bool wanted = release && ModStore_CompareVersions(release->version, gBuildForkVersion) > 0 &&
                        release->version != skippedVersion;
    return wanted ? release : std::nullopt;
}

void QueueAnnouncements(const StoreView& view) {
    if (view.newerRelease) {
        sAnnouncements.push_back("Unbound " + view.newerRelease->version + " is available");
    }
    const auto outdated = std::count_if(view.states.begin(), view.states.end(),
                                        [](const auto& entry) { return entry.second == StoreModState::Outdated; });
    if (outdated > 0) {
        sAnnouncements.push_back(std::to_string(outdated) + " mod update(s) available");
    }
}

void RefreshNow(const std::string& skippedVersion) {
    SetStatus("Checking for updates...");
    std::string error;
    auto payload = DownloadSignedDocument(CatalogUrl, SignedDocumentKind::Catalog, error);
    if (!payload) {
        SetStatus("Could not read the mod catalog: " + error);
        return;
    }
    auto catalog = ModStore_ParseCatalog(*payload);
    if (!catalog) {
        SetStatus("The mod catalog could not be read");
        return;
    }

    const fs::path statePath = ModStore_ModsDirectory() / StateFileName;
    Json state = LoadJsonFile(statePath);
    if (catalog->sequence < state.value("sequence", uint64_t(0))) {
        SetStatus("Ignored a mod catalog older than one already seen");
        return;
    }
    state["sequence"] = catalog->sequence;
    SaveJsonFile(statePath, state);

    const UserCopies copies = FindUserCopies(*catalog);
    ScheduleDuplicateRemoval(copies);
    auto states = ReadStates(*catalog, copies);
    auto release = FetchNewerRelease(skippedVersion);
    std::lock_guard<std::mutex> lock(sViewMutex);
    sView.catalog = std::move(*catalog);
    sView.states = std::move(states);
    sView.newerRelease = std::move(release);
    sView.hasCatalog = true;
    sView.status = "Up to date with the catalog";
    if (sAnnounceNextRefresh) {
        sAnnounceNextRefresh = false;
        QueueAnnouncements(sView);
    }
}

std::vector<std::string> ResolveInstallOrder(const StoreCatalog& catalog, const std::vector<std::string>& ids,
                                             std::string& error) {
    std::vector<std::string> order;
    std::set<std::string> visiting;
    std::function<void(const std::string&)> visit = [&](const std::string& id) {
        if (!error.empty() || visiting.count(id) != 0) {
            return;
        }
        visiting.insert(id);
        const auto mod = catalog.mods.find(id);
        if (mod == catalog.mods.end()) {
            error = "the store has no mod called " + id;
            return;
        }
        for (const std::string& dependency : mod->second.dependencies) {
            visit(dependency);
        }
        order.push_back(id);
    };
    for (const std::string& id : ids) {
        visit(id);
    }
    return order;
}

bool NeedsDownload(StoreModState state, bool requested) {
    switch (state) {
        case StoreModState::NotInstalled:
        case StoreModState::Outdated:
        case StoreModState::RemovedOnRestart:
            return true;
        case StoreModState::Installed:
        case StoreModState::InstallsOnRestart:
            return false;
        case StoreModState::Disabled:
        case StoreModState::DisabledOnRestart:
            return requested;
        default:
            SPDLOG_WARN("[ModStore] Unknown mod state {}", static_cast<int>(state));
            return false;
    }
}

bool DownloadPackage(const StoreMod& mod, const std::vector<fs::path>& copies, std::string& error) {
    const StoreHttpResult download = ModStore_HttpsGet(mod.build.url, MaxPackageBytes);
    if (!download.error.empty()) {
        error = download.error;
        return false;
    }
    if (download.body.size() != mod.build.size ||
        ModTrust_HashBytes(download.body.data(), download.body.size()) != mod.build.hash) {
        error = mod.name + " did not match the catalog; nothing was installed";
        return false;
    }

    const fs::path root = ModStore_ModsDirectory();
    const fs::path store = StoreDirectory(root);
    std::error_code ignored;
    fs::create_directories(store, ignored);
    if (!WriteFileReplacing(PackagePath(store, mod.id, PendingSuffix), download.body)) {
        error = "could not write " + PackagePath(store, mod.id, PendingSuffix).string();
        return false;
    }
    fs::remove(PackagePath(store, mod.id, DisabledSuffix), ignored);
    fs::remove(PackagePath(root, mod.id, PendingSuffix), ignored);
    fs::remove(PackagePath(root, mod.id, DisabledSuffix), ignored);
    ScheduleCopyRemoval(copies);
    SetOperation(mod.id, nullptr);
    return true;
}

void InstallNow(const std::vector<std::string>& ids) {
    const StoreCatalog catalog = CopyCatalog();
    std::map<std::string, StoreModState> states;
    {
        std::lock_guard<std::mutex> lock(sViewMutex);
        states = sView.states;
    }
    const UserCopies copies = FindUserCopies(catalog);
    std::string error;
    const std::vector<std::string> order = ResolveInstallOrder(catalog, ids, error);
    std::vector<std::string> downloads;
    for (const std::string& id : order) {
        if (NeedsDownload(states[id], true)) {
            downloads.push_back(id);
        }
    }

    for (size_t i = 0; i < downloads.size() && error.empty(); ++i) {
        const StoreMod& mod = catalog.mods.at(downloads[i]);
        SetStatus("Downloading " + mod.name + " (" + std::to_string(i + 1) + "/" + std::to_string(downloads.size()) +
                  ")...");
        DownloadPackage(mod, CopiesOf(copies, mod.id), error);
    }
    PublishStates();
    SetStatus(error.empty() ? std::to_string(downloads.size()) + " mod(s) ready: they load after a restart"
                            : "Stopped: " + error);
}

void EmitAnnouncements() {
    std::vector<std::string> announcements;
    {
        std::unique_lock<std::mutex> lock(sViewMutex, std::try_to_lock);
        if (!lock.owns_lock() || sAnnouncements.empty()) {
            return;
        }
        announcements.swap(sAnnouncements);
    }
    for (const std::string& message : announcements) {
        Notification::Emit({ .prefix = "NEI-Store", .message = message, .remainingTime = 10.0f });
    }
}

} // namespace

std::unique_lock<std::mutex> ModStore_LockView() {
    return std::unique_lock<std::mutex>(sViewMutex);
}

StoreView& ModStore_View() {
    return sView;
}

fs::path ModStore_ModsDirectory() {
    return ModLoader_GetModsDirectory();
}

bool ModStore_IsInstalled(StoreModState state) {
    return state == StoreModState::Installed || state == StoreModState::Outdated ||
           state == StoreModState::InstallsOnRestart;
}

std::vector<std::string> ModStore_FindDependents(const StoreView& view, const std::string& id) {
    std::vector<std::string> dependents;
    for (const auto& [otherId, mod] : view.catalog.mods) {
        const auto state = view.states.find(otherId);
        const bool active = state != view.states.end() && ModStore_IsInstalled(state->second);
        if (active && std::find(mod.dependencies.begin(), mod.dependencies.end(), id) != mod.dependencies.end()) {
            dependents.push_back(mod.name);
        }
    }
    return dependents;
}

void ModStore_Refresh() {
    // CVars belong to the game thread; the worker only gets a copy.
    std::string skippedVersion = CVarGetString(CVAR_STORE_SKIPPED_VERSION, "");
    Worker().Post([skippedVersion] { RefreshNow(skippedVersion); });
}

void ModStore_Install(const std::vector<std::string>& ids) {
    Worker().Post([ids] { InstallNow(ids); });
}

void ModStore_Disable(const std::string& id) {
    Worker().Post([id] {
        const fs::path mods = PackageDirectory(ModStore_ModsDirectory(), id);
        std::error_code ignored;
        fs::remove(PackagePath(mods, id, PendingSuffix), ignored);
        if (fs::exists(PackagePath(mods, id), ignored)) {
            SetOperation(id, DisableOperation);
            PublishStates();
            return;
        }
        const std::vector<fs::path> copies = FindUserCopiesOf(id);
        if (!copies.empty()) {
            ScheduleAdoption(id, copies.front());
            ScheduleCopyRemoval({ copies.begin() + 1, copies.end() });
            SetOperation(id, DisableOperation);
        }
        PublishStates();
    });
}

void ModStore_Enable(const std::string& id) {
    Worker().Post([id] {
        const fs::path mods = PackageDirectory(ModStore_ModsDirectory(), id);
        SetOperation(id, nullptr);
        std::error_code error;
        if (fs::exists(PackagePath(mods, id, DisabledSuffix), error)) {
            fs::rename(PackagePath(mods, id, DisabledSuffix), PackagePath(mods, id, PendingSuffix), error);
        }
        PublishStates();
    });
}

void ModStore_Remove(const std::string& id) {
    Worker().Post([id] {
        const fs::path mods = PackageDirectory(ModStore_ModsDirectory(), id);
        std::error_code ignored;
        fs::remove(PackagePath(mods, id, PendingSuffix), ignored);
        fs::remove(PackagePath(mods, id, DisabledSuffix), ignored);
        const std::vector<fs::path> copies = FindUserCopiesOf(id);
        ScheduleCopyRemoval(copies);
        const bool installed = fs::exists(PackagePath(mods, id), ignored) || !copies.empty();
        SetOperation(id, installed ? RemoveOperation : nullptr);
        PublishStates();
    });
}

void ModStore_SkipRelease(const std::string& version) {
    CVarSetString(CVAR_STORE_SKIPPED_VERSION, version.c_str());
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    std::lock_guard<std::mutex> lock(sViewMutex);
    sView.newerRelease.reset();
}

void ModStore_InstallRelease() {
    Worker().Post([] {
        std::optional<StoreRelease> release;
        {
            std::lock_guard<std::mutex> lock(sViewMutex);
            release = sView.newerRelease;
        }
        if (!release) {
            return;
        }
        SetStatus("Downloading Unbound " + release->version + "...");
        std::string error;
        if (!ModStore_StageRelease(*release, error)) {
            SetStatus("Unbound was not updated: " + error);
            return;
        }
        {
            std::lock_guard<std::mutex> lock(sViewMutex);
            sReleaseStaged = true;
        }
        PublishStates();
        std::lock_guard<std::mutex> lock(sViewMutex);
        sView.newerRelease.reset();
        sView.status = "Unbound " + release->version + " is ready: close Unbound and open it again";
    });
}

// Collected first: renaming while a recursive iterator walks the folder invalidates it.
static std::vector<fs::path> ListPendingPackages(const fs::path& storeDirectory) {
    std::vector<fs::path> pending;
    std::error_code error;
    auto entry = fs::recursive_directory_iterator(storeDirectory, fs::directory_options::skip_permission_denied, error);
    for (; !error && entry != fs::recursive_directory_iterator(); entry.increment(error)) {
        if (entry->is_regular_file() && entry->path().extension() == PendingSuffix) {
            pending.push_back(entry->path());
        }
    }
    return pending;
}

// Older builds listed mod ids here instead of paths; an id stands for its package at the top of mods.
static std::optional<fs::path> ResolveCopy(const fs::path& modsDirectory, const std::string& entry) {
    if (std::regex_match(entry, ModId)) {
        return PackagePath(modsDirectory, entry);
    }
    return FromOperationPath(modsDirectory, entry);
}

static bool IsStillThere(const fs::path& path) {
    std::error_code ignored;
    return fs::exists(path, ignored);
}

// Returns the entries whose file could not be removed, to retry at the next start.
static std::vector<std::string> RemoveCopies(const fs::path& modsDirectory, const std::set<std::string>& entries) {
    std::vector<std::string> failed;
    for (const std::string& entry : entries) {
        const std::optional<fs::path> copy = ResolveCopy(modsDirectory, entry);
        std::error_code error;
        if (copy && !fs::remove(*copy, error) && IsStillThere(*copy)) {
            failed.push_back(entry);
        }
    }
    return failed;
}

// Returns the adoptions whose file could not be moved, to retry at the next start.
static Json AdoptCopies(const fs::path& modsDirectory, const Json& adoptions) {
    const fs::path store = StoreDirectory(modsDirectory);
    Json failed = Json::object();
    for (const auto& [entry, id] : adoptions.items()) {
        const std::optional<fs::path> copy = FromOperationPath(modsDirectory, entry);
        const bool valid = id.is_string() && std::regex_match(id.get<std::string>(), ModId);
        if (!valid || !copy || !IsStillThere(*copy)) {
            continue;
        }
        std::error_code error;
        fs::create_directories(store, error);
        if (HasPackageFiles(store, id.get<std::string>())) {
            fs::remove(*copy, error);
        } else {
            fs::rename(*copy, PackagePath(store, id.get<std::string>()), error);
        }
        if (IsStillThere(*copy)) {
            failed[entry] = id;
        }
    }
    return failed;
}

void ModStore_ApplyPending(const fs::path& modsDirectory) {
    const fs::path path = modsDirectory / OperationsFileName;
    const Json operations = LoadJsonFile(path);
    std::error_code error;
    for (const fs::path& pending : ListPendingPackages(StoreDirectory(modsDirectory))) {
        fs::remove(pending.parent_path() / pending.stem(), error);
        fs::rename(pending, pending.parent_path() / pending.stem(), error);
    }
    const std::vector<std::string> failedRemovals =
        RemoveCopies(modsDirectory, ReadStrings(operations, MigrateOperation));
    const Json failedAdoptions = AdoptCopies(modsDirectory, operations.value(AdoptOperation, Json::object()));
    for (const std::string& id : ReadOperation(operations, DisableOperation)) {
        const fs::path directory = PackageDirectory(modsDirectory, id);
        fs::remove(PackagePath(directory, id, DisabledSuffix), error);
        fs::rename(PackagePath(directory, id), PackagePath(directory, id, DisabledSuffix), error);
    }
    for (const std::string& id : ReadOperation(operations, RemoveOperation)) {
        fs::remove(PackagePath(PackageDirectory(modsDirectory, id), id), error);
    }
    if (failedRemovals.empty() && failedAdoptions.empty()) {
        fs::remove(path, error);
        return;
    }
    SaveJsonFile(path, Json{ { MigrateOperation, failedRemovals }, { AdoptOperation, failedAdoptions } });
}

void ModStore_Init() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameFrameUpdate>(EmitAnnouncements);
    if (CVarGetInteger(CVAR_STORE_CHECK_AT_STARTUP, 0) == 1 && ModStore_HasHttps()) {
        sAnnounceNextRefresh = true;
        ModStore_Refresh();
    }
}
