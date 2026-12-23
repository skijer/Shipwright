// Reads only the wolf's files out of the disc the player picks; the game saves the result as one archive in mods/.
#include "wolf_extract.h"

#include "dome_model.h"
#include "j3d_anim.h"
#include "j3d_model.h"
#include "j3d_texture_anim.h"
#include "midna_model.h"
#include "rarc.h"
#include "stored_zip.h"
#include "tp_audio.h"
#include "tp_disc.h"
#include "wolf_blob.h"
#include "wolf_blob_layout.h"

#include <libultraship/bridge/resourcebridge.h>

#include <cstring>
#include <exception>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr const char* kDialogTitle = "Wolf Link";
constexpr const char* kArchiveName = "wolf_link_tp.o2r";
constexpr const char* kModelArchive = "res/Object/Wmdl.arc";
constexpr const char* kModelPath = "bmwr/wl.bmd";
constexpr const char* kAnimationArchive = "res/Object/AlAnm.arc";
// The Wii disc names its shared particle archive common-r.jpc; the GameCube disc, common.jpc.
constexpr const char* kCommonParticles[] = { "res/Particle/common-r.jpc", "res/Particle/common.jpc" };
constexpr const char* kAlwaysArchive = "res/Object/Always.arc";
constexpr const char* kScentTextureName = "moya.bti";
constexpr const char* kWolfClipPrefix = "bcks/wl_";
constexpr const char* kClipExtension = ".bck";
constexpr const char* kChainPath = "bmwr/wl_kusari.bmd";
constexpr const char* kChainClipName = "wl_kusari";
constexpr const char* kWolfTextureAnimationPrefixes[] = { "btp/wl_", "btk/wl_" };

const SOHModApi* sApi;

class OpenedDisc {
  public:
    OpenedDisc() {
        mFile.structSize = sizeof(mFile);
    }

    ~OpenedDisc() {
        sApi->CloseUserFile(&mFile);
    }

    bool Pick() {
        return sApi->OpenUserFile("Select your Twilight Princess disc", "Twilight Princess disc image",
                                  "*.iso *.gcm *.wbfs *.ciso", &mFile);
    }

    SOHUserFileStream& File() {
        return mFile;
    }

  private:
    SOHUserFileStream mFile = {};
};

bool ReadUserFileAt(void* context, uint64_t offset, void* buffer, uint64_t size) {
    return sApi->ReadUserFile(static_cast<SOHUserFileStream*>(context), offset, buffer, size);
}

std::string DescribeOpenError(TpDisc::OpenError error) {
    switch (error) {
        case TpDisc::OpenError::NotADisc:
            return "That file is not a GameCube or Wii disc image.";
        case TpDisc::OpenError::UnsupportedFormat:
            return "That disc image format is not supported yet. Convert it to ISO or WBFS, for example with "
                   "Dolphin's \"Convert File...\", and pick it again.";
        case TpDisc::OpenError::WrongGame:
            return "That disc is not The Legend of Zelda: Twilight Princess.";
        case TpDisc::OpenError::Damaged:
            return "That disc image is damaged or incomplete.";
        case TpDisc::OpenError::None:
        default:
            return "That disc could not be read.";
    }
}

bool HasSuffix(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool ReadArchive(WolfAssets::DiscReader& disc, const char* path, std::vector<Rarc::File>& files, std::string& error) {
    std::vector<uint8_t> archive;
    if (disc.ReadFile(path, archive) && Rarc::ReadArchive(archive, files)) {
        return true;
    }
    error = std::string("cannot read ") + path;
    return false;
}

bool ReadModel(const std::vector<Rarc::File>& files, WolfAssets::Model& model, std::string& error) {
    const Rarc::File* file = Rarc::FindFile(files, kModelPath);
    if (file == nullptr) {
        error = std::string(kModelArchive) + " has no " + kModelPath;
        return false;
    }
    J3dModel::ScaleCompensation compensation;
    if (!J3dModel::Read(file->data, model, compensation, error)) {
        return false;
    }
    for (size_t joint = 0; joint < model.joints.size() && joint < compensation.size(); joint++) {
        model.joints[joint].hasScaleCompensation = compensation[joint];
    }
    return true;
}

// The runtime moves the actor itself, so the root keeps only its height: TP turns the rest into actor motion.
void LockRootFootprint(WolfAssets::Clip& clip, size_t jointCount) {
    if (clip.framesByJoint.empty()) {
        return;
    }
    const WolfAssets::BoneFrame first = clip.framesByJoint[0];
    for (size_t frame = 0; frame < clip.frameCount; frame++) {
        WolfAssets::BoneFrame& root = clip.framesByJoint[frame * jointCount];
        root.tx = first.tx;
        root.tz = first.tz;
    }
}

bool ReadClips(const std::vector<Rarc::File>& files, const WolfAssets::Model& model,
               const std::map<uint32_t, std::string>& soundNames, std::vector<WolfAssets::Clip>& clips,
               std::string& error) {
    for (const Rarc::File& file : files) {
        if (file.path.rfind(kWolfClipPrefix, 0) != 0 || !HasSuffix(file.path, kClipExtension)) {
            continue;
        }
        const size_t nameStart = file.path.find('/') + 1;
        const std::string name = file.path.substr(nameStart, file.path.size() - nameStart - strlen(kClipExtension));
        // The runtime compensates scale itself, so the clip keeps the file's own values.
        static const J3dModel::ScaleCompensation kRawValues;
        WolfAssets::Clip clip;
        if (!J3dAnim::ReadClip({ file.data, name, model, kRawValues }, clip, error)) {
            error = name + ": " + error;
            return false;
        }
        LockRootFootprint(clip, model.joints.size());
        J3dTextureAnim::ReadClipSounds(file.data, soundNames, clip.sounds);
        clips.push_back(std::move(clip));
    }
    return !clips.empty();
}

// The wolf's face: eye blinks (BTP) and eye movements (BTK), keyed by file name, e.g. "wl_fmaba01.btp".
void ReadWolfTextureAnimations(const std::vector<Rarc::File>& files, WolfAssets::Model& model) {
    for (const Rarc::File& file : files) {
        const bool isWolfs = file.path.rfind(kWolfTextureAnimationPrefixes[0], 0) == 0 ||
                             file.path.rfind(kWolfTextureAnimationPrefixes[1], 0) == 0;
        if (!isWolfs) {
            continue;
        }
        WolfAssets::TextureAnimation animation;
        std::string error;
        if (!J3dTextureAnim::Read(file.data, file.path.substr(file.path.find('/') + 1), model, animation, error)) {
            sApi->Log(("wolf_link: wolf face animation skipped: " + error).c_str());
            continue;
        }
        model.textureAnimations.push_back(std::move(animation));
    }
}

// The broken shackle on the wolf's left foreleg, one joint drawn four times; its clip is its rest pose.
bool ReadChain(const std::vector<Rarc::File>& files, WolfAssets::Model& chain, std::vector<WolfAssets::Clip>& clips,
               std::string& error) {
    const Rarc::File* file = Rarc::FindFile(files, kChainPath);
    if (file == nullptr) {
        error = std::string(kModelArchive) + " has no " + kChainPath;
        return false;
    }
    J3dModel::ScaleCompensation compensation;
    if (!J3dModel::Read(file->data, chain, compensation, error)) {
        error = std::string(kChainPath) + ": " + error;
        return false;
    }
    WolfAssets::Clip rest{ kChainClipName, 1, {}, {} };
    rest.framesByJoint.assign(chain.joints.size(), { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f });
    clips.push_back(std::move(rest));
    return true;
}

// Without names the clips keep no sounds; the wolf still walks, silently.
std::map<uint32_t, std::string> ReadSoundNames(WolfAssets::DiscReader& disc) {
    std::map<uint32_t, std::string> names;
    std::string error;
    if (!TpAudio::ReadSoundNames(disc, names, error)) {
        sApi->Log(("wolf_link: the sound names were not read: " + error).c_str());
    }
    return names;
}

std::vector<std::string> ListClipSounds(const std::vector<WolfAssets::Clip>& clips) {
    std::set<std::string> names;
    for (const WolfAssets::Clip& clip : clips) {
        for (const WolfAssets::ClipSound& sound : clip.sounds) {
            names.insert(sound.sound);
        }
    }
    return { names.begin(), names.end() };
}

// Sounds are optional: a wolf without its voice still plays.
WolfAssets::SoundData ReadSounds(WolfAssets::DiscReader& disc, const std::vector<std::string>& extraNames) {
    WolfAssets::SoundData sounds;
    std::string error;
    if (!TpAudio::ReadWolfSounds(disc, extraNames, sounds, error)) {
        sApi->Log(("wolf_link: the wolf's sounds were not read: " + error).c_str());
        sounds = {};
    }
    return sounds;
}

bool ReadMidna(const MidnaModel::Archives& archives, MidnaModel::Midna& midna, std::string& error) {
    if (!MidnaModel::Read(archives, midna, error)) {
        error = "Midna: " + error;
        return false;
    }
    for (const std::string& skipped : midna.skippedClips) {
        sApi->Log(("wolf_link: Midna clip skipped: " + skipped).c_str());
    }
    return true;
}

// Always.arc keeps its textures in a folder of its own; the scent puff is found by its file name.
const Rarc::File* FindByFileName(const std::vector<Rarc::File>& files, const std::string& name) {
    for (const Rarc::File& file : files) {
        if (file.path == name || HasSuffix(file.path, "/" + name)) {
            return &file;
        }
    }
    return nullptr;
}

bool ReadDome(WolfAssets::DiscReader& disc, const std::vector<Rarc::File>& alAnmFiles, DomeModel::Dome& dome,
              std::string& error) {
    std::vector<uint8_t> particles;
    if (!disc.ReadFile(kCommonParticles[0], particles) && !disc.ReadFile(kCommonParticles[1], particles)) {
        error = std::string("cannot read ") + kCommonParticles[1];
        return false;
    }
    std::vector<Rarc::File> alwaysFiles;
    if (!ReadArchive(disc, kAlwaysArchive, alwaysFiles, error)) {
        return false;
    }
    const Rarc::File* scent = FindByFileName(alwaysFiles, kScentTextureName);
    std::vector<uint8_t> scentTexture;
    if (scent == nullptr || !Rarc::DecodeYaz0(scent->data.data(), scent->data.size(), scentTexture)) {
        error = std::string(kAlwaysArchive) + " has no readable " + kScentTextureName;
        return false;
    }
    if (!DomeModel::Read({ alAnmFiles, particles, scentTexture }, dome, error)) {
        error = "Midna's dome: " + error;
        return false;
    }
    return true;
}

bool BuildArchive(WolfAssets::DiscReader& disc, std::vector<uint8_t>& archive, const char* blobPath) {
    std::vector<Rarc::File> wmdlFiles;
    std::vector<Rarc::File> alAnmFiles;
    WolfAssets::Model wolf;
    std::vector<WolfAssets::Clip> wolfClips;
    WolfAssets::Model chain;
    std::vector<WolfAssets::Clip> chainClips;
    MidnaModel::Midna midna;
    DomeModel::Dome dome;
    std::string error;
    const std::map<uint32_t, std::string> soundNames = ReadSoundNames(disc);
    const bool isRead = ReadArchive(disc, kModelArchive, wmdlFiles, error) &&
                        ReadArchive(disc, kAnimationArchive, alAnmFiles, error) && ReadModel(wmdlFiles, wolf, error) &&
                        ReadClips(alAnmFiles, wolf, soundNames, wolfClips, error) &&
                        ReadChain(wmdlFiles, chain, chainClips, error) &&
                        ReadMidna({ wmdlFiles, alAnmFiles }, midna, error) && ReadDome(disc, alAnmFiles, dome, error);
    if (!isRead) {
        sApi->Log(("wolf_link: " + error).c_str());
        return false;
    }
    ReadWolfTextureAnimations(alAnmFiles, wolf);
    const WolfAssets::SoundData sounds = ReadSounds(disc, ListClipSounds(wolfClips));
    const WolfAssets::SoundData noSounds;
    const std::vector<uint8_t> wolfBlob = WolfBlob::Build({ &wolf, &wolfClips, &sounds, nullptr });
    const std::vector<uint8_t> midnaBlob = WolfBlob::Build({ &midna.model, &midna.clips, &noSounds, nullptr });
    const std::vector<uint8_t> chainBlob = WolfBlob::Build({ &chain, &chainClips, &noSounds, nullptr });
    const std::vector<uint8_t> domeBlob =
        WolfBlob::Build({ &dome.model, &dome.clips, &noSounds, &dome.materialAnimations });
    archive = StoredZip::Build({ { blobPath, WolfBlob::WrapAsResource(wolfBlob) },
                                 { WOLF_MIDNA_BLOB_PATH, WolfBlob::WrapAsResource(midnaBlob) },
                                 { WOLF_CHAIN_BLOB_PATH, WolfBlob::WrapAsResource(chainBlob) },
                                 { WOLF_DOME_BLOB_PATH, WolfBlob::WrapAsResource(domeBlob) } });
    return true;
}

// A malformed disc can still exhaust memory while it is parsed; that must not take the game down.
bool ExtractFromDisc(const char* blobPath) {
    OpenedDisc opened;
    if (!opened.Pick()) {
        return false;
    }
    std::string gameId;
    TpDisc::OpenError openError = TpDisc::OpenError::None;
    std::vector<uint8_t> archive;
    try {
        std::unique_ptr<WolfAssets::DiscReader> disc =
            TpDisc::Open(ReadUserFileAt, &opened.File(), opened.File().size, gameId, openError);
        if (disc == nullptr) {
            sApi->TellPlayer(kDialogTitle, DescribeOpenError(openError).c_str());
            return false;
        }
        sApi->Log(("wolf_link: reading the wolf out of " + gameId).c_str());
        if (!BuildArchive(*disc, archive, blobPath)) {
            sApi->TellPlayer(kDialogTitle, "The wolf could not be read from that disc. The log says why.");
            return false;
        }
    } catch (const std::exception& exception) {
        sApi->Log((std::string("wolf_link: extraction stopped: ") + exception.what()).c_str());
        return false;
    }
    return sApi->SaveToModsFolder(kArchiveName, archive.data(), archive.size());
}

// A blob from an older extraction lacks what this version draws and plays, so it is read again.
bool IsBlobCurrent(const char* path) {
    if (!sApi->HasResource(path)) {
        return false;
    }
    const auto* blob = static_cast<const uint8_t*>(ResourceGetDataByName(path));
    uint32_t version = 0;
    if (blob == nullptr || std::memcmp(blob, WOLF_BLOB_MAGIC, 8) != 0) {
        return false;
    }
    std::memcpy(&version, blob + 8, sizeof(version));
    return version == WOLF_BLOB_VERSION;
}

} // namespace

extern "C" void WolfExtract_OfferIfMissing(const SOHModApi* api, const char* blobPath) {
    sApi = api;
    const bool hasEveryBlob = IsBlobCurrent(blobPath) && IsBlobCurrent(WOLF_MIDNA_BLOB_PATH) &&
                              IsBlobCurrent(WOLF_CHAIN_BLOB_PATH) && IsBlobCurrent(WOLF_DOME_BLOB_PATH);
    if (hasEveryBlob) {
        return;
    }
    if (!SOH_MOD_API_HAS(sApi, CloseUserFile)) {
        sApi->Log("wolf_link: this Unbound is too old to read a Twilight Princess disc");
        return;
    }
    if (!sApi->AskPlayer(kDialogTitle,
                         "Wolf Link's and Midna's models, animations and sounds come from your own Twilight Princess "
                         "disc (GameCube or Wii; ISO, GCM, WBFS or CISO).\n\nRead them now? Only the "
                         "wolf's files are read from the disc, which takes a few seconds.")) {
        return;
    }
    if (!ExtractFromDisc(blobPath)) {
        return;
    }
    sApi->RequestRestart("Wolf Link is ready and loads on the next start");
}
