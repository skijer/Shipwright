// Opens the data partition of a Twilight Princess disc image (GameCube ISO, Wii ISO, WBFS or CISO).
// The mod never opens the file itself: the host reads the byte ranges the reader asks for.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "wolf_assets.h"

namespace TpDisc {

using ReadAtFunc = bool (*)(void* context, uint64_t offset, void* buffer, uint64_t size);

enum class OpenError { None, NotADisc, UnsupportedFormat, WrongGame, Damaged };

// gameId receives the disc's id, e.g. "RZDP01", whenever the header could be read, even for WrongGame.
std::unique_ptr<WolfAssets::DiscReader> Open(ReadAtFunc readAt, void* context, uint64_t fileSize, std::string& gameId,
                                             OpenError& error);

} // namespace TpDisc
