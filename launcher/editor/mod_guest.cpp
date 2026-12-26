#include "mod_guest.h"

#include <stdexcept>

#ifndef SLY_RUNTIME_BEHAVIOR

namespace cane::ui::modguest {
namespace {
[[noreturn]] void unavailable() { throw std::runtime_error("Mods with program code do not run on this device."); }
}
Review::~Review() = default;
bool supported() { return false; }
std::shared_ptr<Review> reviewArchive(const std::filesystem::path&, const std::filesystem::path&, const std::string&) { unavailable(); }
std::shared_ptr<Review> reviewInstalled(const std::filesystem::path&, const std::string&, const std::string&) { unavailable(); }
void approve(const std::filesystem::path&, Review&) { unavailable(); }
void disable(const std::filesystem::path&, const std::string&) { unavailable(); }
bool retire(const std::filesystem::path&, const std::string&, const std::string&) { unavailable(); }
std::map<std::string, State> list(const std::filesystem::path&, const std::string&) { return {}; }
}  // namespace cane::ui::modguest

#else

#include "mod_archive.h"
#include "../../Sly3-Release/runtime/library_reader.h"
#include "../../platform/install.h"

namespace cane::ui::modguest {
namespace {

namespace fs = std::filesystem;
namespace library = slyforge::library;
namespace config = cane::mods::config;
namespace zip = cane::mods::archive_detail;

// Program code, levels and private assets have their own, smaller limits. This only bounds the unpacking.
constexpr std::uintmax_t kUnpackedLimit = 64 * 1024 * 1024;
constexpr std::uintmax_t kCoverLimit = 4 * 1024 * 1024;
constexpr const char* kCover = "cover.png";

// The reader reports with plain strings.
template <class F> auto checked(F&& f) {
    try { return f(); }
    catch (const char* reason) { throw std::runtime_error(reason); }
}

fs::path libraryRoot(const fs::path& mods, bool create) {
#ifdef __SWITCH__
    if (!cane::sly3mods::sdPath(mods)) throw std::runtime_error("Invalid SD mod library.");
    const auto absolute = mods;
#else
    const auto absolute = fs::absolute(mods).lexically_normal();
#endif
    if (create) fs::create_directories(absolute);
    return config::realFolder(absolute);
}

fs::path stateFolder(const fs::path& root, const char* name) {
    config::ensureDirectory(root / ".slyforge");
    const auto folder = root / ".slyforge" / name;
    config::ensureDirectory(folder);
    return folder;
}

fs::path grantFile(const fs::path& root, const std::string& id) { return root / ".slyforge" / "grants" / (id + ".json"); }

// Serialize native changes with the SDK's own writer.
fs::path libraryLock(const fs::path& root) {
    config::ensureDirectory(root / ".slyforge");
    const auto path = root / ".slyforge" / "library.lock";
    if (fs::exists(fs::symlink_status(path))) {
        config::safePath(path);
        config::require(fs::is_regular_file(path) && fs::hard_link_count(path) == 1, "Invalid mod library lock.");
    }
    return path;
}

bool granted(const fs::path& root, const library::Contents& contents) {
    const auto file = grantFile(root, contents.package.id);
    return fs::exists(fs::symlink_status(file)) &&
           slyforge::GuestJson(slyforge::ReadGuestFile(file, 4096)) == library::grantFor(contents);
}

bool supportsLaunch(const library::Package& package, const std::string& region) {
    return !package.seaLaunch || region == "Europe" || region == "USA";
}

void fill(Review& review, const fs::path& folder, const std::string& region) {
    const auto contents = checked([&] { return library::readContents(folder, review.id, nullptr); });
    const auto& pkg = contents.package;
    const auto& manifest = contents.manifest;
    review.name = manifest.at("name").get<std::string>();
    review.version = pkg.version;
    review.author = manifest.at("author").get<std::string>();
    review.description = manifest.at("description").get<std::string>();
    review.digest = pkg.digest;
    review.permissions = manifest.at("permissions").get<std::vector<std::string>>();
    review.regions = contents.regions;
    review.runsHere = contents.runsOn(region) && supportsLaunch(pkg, region);
    for (const auto& part : pkg.levelParts) {
        const auto world = part.index.substr(0, part.index.rfind('/'));
        auto name = world.substr(world.rfind('/') + 1);
        if (!part.edition.empty()) name += " (" + part.edition + ")";
        if (std::find(review.levels.begin(), review.levels.end(), name) == review.levels.end()) review.levels.push_back(name);
    }
    if (!pkg.atmospheres.empty()) {
        for (const auto& edition : contents.regions) review.atmospheres.try_emplace(edition);
        for (const auto& entry : pkg.atmospheres)
            review.atmospheres.at(entry.edition).push_back(std::to_string(entry.record));
    }
    for (const auto& dependency : pkg.dependencies) review.needs.emplace_back(dependency.id, dependency.version);
}

// The folder of an installed format 3 package, or empty. A package of another format with this id is an error.
fs::path installedFolder(const fs::path& root, const std::string& id) {
    const auto packages = root / "Packages";
    if (!fs::exists(packages)) return {};
    const auto folder = packages / id;
    if (fs::exists(fs::symlink_status(folder))) {
        const auto manifest = checked([&] { return slyforge::GuestJson(slyforge::ReadGuestFile(folder / "mod.json", 65536)); });
        if (manifest.value("format_version", nlohmann::json()) == 3) return folder;
    }
    if (zip::idInstalled(packages, id)) throw std::runtime_error("A different mod package with ID " + id + " is already installed.");
    return {};
}

void removeGrant(const fs::path& root, const std::string& id) {
    const auto file = grantFile(root, id);
    if (!fs::exists(fs::symlink_status(file))) return;
    config::safePath(file.parent_path());
    fs::remove(file);
}

fs::path uniqueFolder(const fs::path& parent, const char* prefix) {
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned i = 0; i < 64; ++i) {
        const auto path = parent / (prefix + std::to_string(now) + "-" + std::to_string(i));
        if (fs::create_directory(path)) return path;
    }
    throw std::runtime_error("Cannot create a staging folder for the mod package.");
}

void verifyPackage(const fs::path& folder, const std::string& id, const std::string& digest) {
    checked([&] {
        const auto contents = library::readContents(folder, id, nullptr);
        config::require(contents.package.digest == digest, "The mod's files changed. Review it again.");
    });
}

// Each SDK rollback or interrupted update is empty or contains one complete
// package in a folder named after its digest. Never retire unrecognized data.
void verifySnapshot(const fs::path& path, const std::string& id) {
    config::safePath(path);
    bool found = false;
    for (const auto& entry : fs::directory_iterator(path)) {
        config::require(!found && entry.is_directory(), "Unexpected mod snapshot.");
        verifyPackage(entry.path(), id, entry.path().filename().string());
        found = true;
    }
}

bool validCover(const std::vector<uint8_t>& bytes) {
    constexpr uint8_t header[] = {137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R'};
    if (bytes.size() < 57 || !std::equal(std::begin(header), std::end(header), bytes.begin())) return false;
    const auto big = [&](size_t i) {
        return (uint32_t(bytes[i]) << 24) | (uint32_t(bytes[i+1]) << 16) | (uint32_t(bytes[i+2]) << 8) | bytes[i+3];
    };
    const auto w = big(16), h = big(20);
    if (!w || !h || w > 4096 || h > 4096 || w*h > 12*1024*1024) return false;
    bool pixels = false;
    for (size_t pos = 8; pos + 12 <= bytes.size();) {
        const auto size = big(pos);
        if (size > bytes.size() - pos - 12) return false;
        const std::string_view kind(reinterpret_cast<const char*>(bytes.data()+pos+4), 4);
        pos += 12 + size;
        if (kind == "IDAT" && size) pixels = true;
        if (kind == "IEND") return pixels && size == 0 && pos == bytes.size();
    }
    return false;
}

void install(const fs::path& root, Review& review) {
    const auto packages = root / "Packages";
    config::ensureDirectory(packages);
    const auto old = installedFolder(root, review.id);
    const auto live = packages / review.id;
    // An approval belongs to the exact files. It goes first: whatever happens next, no unreviewed files run.
    removeGrant(root, review.id);
    fs::path retired;
    if (!old.empty()) {
        retired = uniqueFolder(stateFolder(root, "stage"), "old-") / review.id;
        fs::rename(old, retired);
    }
    std::error_code failed;
    fs::rename(review.staged, live, failed);
    if (failed) {
        std::error_code ignored;
        if (!retired.empty()) fs::rename(retired, live, ignored);
        throw std::runtime_error("Cannot install the mod package: " + failed.message());
    }
    std::error_code ignored;
    fs::remove(review.staged.parent_path(), ignored);
    review.staged.clear();
    if (!retired.empty()) fs::remove_all(retired.parent_path(), ignored);
    if (!review.cover.empty()) {
        const auto file = stateFolder(root, "covers") / (review.id + ".png");
        config::writeAtomic(file, {review.cover.data(), review.cover.size()});
    }
}

}  // namespace

Review::~Review() {
    if (staged.empty()) return;
    std::error_code ignored;
    fs::remove_all(staged.parent_path(), ignored);
}

bool supported() { return true; }

std::shared_ptr<Review> reviewArchive(const fs::path& archive, const fs::path& mods, const std::string& region) {
    zip::Contents contents;
    zip::open(contents, archive);
    if (contents.total > kUnpackedLimit) throw std::runtime_error("The mod package is too large.");
    const auto manifest = checked([&] {
        return slyforge::GuestJson({contents.manifest.begin(), contents.manifest.end()});
    });
    auto review = std::make_shared<Review>();
    review->id = manifest.at("id").get<std::string>();
    if (!library::validId(review->id)) throw std::runtime_error("Invalid mod id.");

    const auto root = libraryRoot(mods, true);
    const auto installed = installedFolder(root, review->id);
    review->staged = uniqueFolder(stateFolder(root, "stage"), "new-") / review->id;
    fs::create_directory(review->staged);
    zip::unpack(contents, review->staged);
    // The picture belongs to the launcher. It is no part of the package the game checks.
    const auto cover = review->staged / kCover;
    if (fs::exists(cover)) {
        const auto bytes = checked([&] { return slyforge::ReadGuestFile(cover, kCoverLimit); });
        config::require(validCover(bytes), "Invalid mod picture.");
        review->cover.assign(bytes.begin(), bytes.end());
        fs::remove(cover);
    }
    fill(*review, review->staged, region);
    review->replaces = !installed.empty();
    return review;
}

std::shared_ptr<Review> reviewInstalled(const fs::path& mods, const std::string& id, const std::string& region) {
    if (!library::validId(id)) throw std::runtime_error("Invalid mod id.");
    auto review = std::make_shared<Review>();
    review->id = id;
    const auto folder = installedFolder(libraryRoot(mods, false), id);
    if (folder.empty()) throw std::runtime_error("The mod is no longer installed.");
    fill(*review, folder, region);
    return review;
}

void approve(const fs::path& mods, Review& review) {
    config::require(library::validId(review.id) && review.runsHere, "Invalid mod or region.");
    const auto root = libraryRoot(mods, false);
    const FileLock lock(libraryLock(root));
    if (!review.staged.empty()) {
        const auto stage = review.staged.parent_path();
        config::require(stage.parent_path() == root / ".slyforge" / "stage" &&
                        review.staged.filename() == review.id, "The mod library changed. Review it again.");
        // The SD card or package may have changed while the review was open.
        verifyPackage(review.staged, review.id, review.digest);
        if (!review.replaces && !installedFolder(root, review.id).empty())
            throw std::runtime_error("The mod was installed while you were reviewing it. Review it again.");
        install(root, review);
    }
    const auto contents = checked([&] { return library::readContents(root / "Packages" / review.id, review.id, nullptr); });
    if (contents.package.digest != review.digest) throw std::runtime_error("The mod's files changed. Review it again.");
    const auto file = stateFolder(root, "grants") / (review.id + ".json");
    config::writeAtomic(file, library::grantFor(contents).dump());
}

void disable(const fs::path& mods, const std::string& id) {
    if (!library::validId(id)) throw std::runtime_error("Invalid mod id.");
    const auto root = libraryRoot(mods, false);
    const FileLock lock(libraryLock(root));
    removeGrant(root, id);
}

std::map<std::string, State> list(const fs::path& mods, const std::string& region) {
    std::map<std::string, State> states;
    const auto root = libraryRoot(mods, false);
    const auto packages = root / "Packages";
    if (!fs::exists(packages)) return states;
    config::safePath(packages);
    // Removal has no selected disc. It still needs every approved dependent.
    const auto approvals = region.empty() ? library::Approvals{} : library::reviewApprovals(root, region.c_str());
    for (const auto& entry : fs::directory_iterator(packages)) {
        const auto id = cane::mods::utf8Of(entry.path().filename());
        if (!entry.is_directory() || !library::validId(id)) continue;
        auto& state = states[id];
        try {
            // Disabled and other-disc packages also need a verified digest for removal.
            const auto contents = library::readContents(entry.path(), id, nullptr);
            const auto& pkg = contents.package;
            state.digest = pkg.digest;
            if (!granted(root, contents)) continue;
            for (const auto& dep : pkg.dependencies) state.dependencies.push_back(dep.id);
            const auto found = approvals.find(id);
            state.approved = found != approvals.end() && supportsLaunch(pkg, region);
            state.runs = state.approved && found->second;
            state.sea = state.runs && pkg.seaLaunch;
        } catch (const char*) {  // Unknown, damaged or changed packages never count as approved.
        } catch (const std::exception&) {
        }
    }
    return states;
}

bool retire(const fs::path& mods, const std::string& id, const std::string& digest) {
    config::require(library::validId(id), "Invalid mod id.");
    const auto root = libraryRoot(mods, false);
    const FileLock lock(libraryLock(root));
    const auto live = root / "Packages" / id;
    verifyPackage(live, id, digest);
    for (const auto& [other, state] : list(root, {}))
        if (std::find(state.dependencies.begin(), state.dependencies.end(), id) != state.dependencies.end())
            throw std::runtime_error("Disable " + other + " before removing this mod.");

    // Match the SDK's removal transaction. Keep saves, settings and progress.
    const auto metadata = root / ".slyforge";
    std::vector<std::pair<fs::path, std::string>> moves;
    const auto grant = grantFile(root, id);
    if (fs::exists(fs::symlink_status(grant))) {
        checked([&] {
            config::require(slyforge::GuestJson(slyforge::ReadGuestFile(grant, 4096)).at("id") == id,
                            "Unexpected approval owner.");
        });
        moves.emplace_back(grant, "grant.json");
    }
    const auto cover = metadata / "covers" / (id + ".png");
    if (fs::exists(fs::symlink_status(cover))) {
        checked([&] { config::require(validCover(slyforge::ReadGuestFile(cover, kCoverLimit)), "Invalid mod picture."); });
        moves.emplace_back(cover, kCover);
    }
    for (const auto* bucket : {"rollback", "pending"}) {
        const auto path = metadata / bucket / id;
        if (!fs::exists(fs::symlink_status(path))) continue;
        verifySnapshot(path, id);
        moves.emplace_back(path, bucket);
    }
    moves.emplace_back(live, "package");
    const auto retired = uniqueFolder(metadata, "retired-");
    size_t moved = 0;
    try {
        for (const auto& [from, to] : moves) {
            fs::rename(from, retired / to);
            ++moved;
        }
        verifyPackage(retired / "package", id, digest);
    } catch (...) {
        // Restore the approval last, after restoring the package itself.
        while (moved) {
            const auto& [from, to] = moves[--moved];
            fs::rename(retired / to, from);
        }
        fs::remove(retired);
        throw;
    }
    std::error_code pending;
    fs::remove_all(retired, pending);
    return bool(pending);
}

}  // namespace cane::ui::modguest
#endif
