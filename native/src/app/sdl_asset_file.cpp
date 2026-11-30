#include "sdl_asset_file.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <stdexcept>

#if defined(_WIN32)
#include "required_assets.hpp"
#endif

namespace waffle {
namespace {

SDL_IOStream* Stream(Rml::FileHandle file) {
	return reinterpret_cast<SDL_IOStream*>(static_cast<uintptr_t>(file));
}

} // namespace

std::string readAsset(const char* source) {
	const std::string path = assetPath(source);
	std::size_t size = 0;
	const std::unique_ptr<void, decltype(&SDL_free)> data(SDL_LoadFile(path.c_str(), &size), SDL_free);
	if (!data) throw std::runtime_error("Could not read " + path + ": " + SDL_GetError());
	return {static_cast<const char*>(data.get()), size};
}

std::string gameAssetPath(const std::string& relative) {
#if WAFFLE_DEVELOPMENT
	if (relative == "ui/LatoLatin-Regular.ttf") return WAFFLE_DEV_FONT;
	if (relative == "ui/FONT-LICENSE.txt") return WAFFLE_DEV_FONT_LICENSE;
	if (relative == "game/opening.json") return WAFFLE_DEV_NATIVE_ROOT "reference/fixtures/seed-1/state-0.json";
	if (relative.starts_with("ui/")) return WAFFLE_DEV_NATIVE_ROOT "assets/" + relative;
	return WAFFLE_DEV_NATIVE_ROOT "../" + relative;
#elif defined(_WIN32)
	const auto* base = SDL_GetBasePath();
	if (!base) throw std::runtime_error("Could not locate the game folder: " + std::string(SDL_GetError()));
	return std::string(base) + "assets/" + relative;
#else
	// SDL opens relative paths through the Android asset manager.
	return relative;
#endif
}

std::string readGameAsset(const std::string& relative) {
	return readAsset(gameAssetPath(relative).c_str());
}

void verifyGameAssets() {
#if defined(_WIN32)
	for (const auto* relative : requiredGameAssets) {
		const auto path = gameAssetPath(relative);
		SDL_PathInfo info{};
		if (!SDL_GetPathInfo(path.c_str(), &info) || info.type != SDL_PATHTYPE_FILE || info.size == 0)
			throw std::runtime_error(
#if WAFFLE_DEVELOPMENT
				"The development assets are incomplete. Missing or empty file: " + path);
#else
				"The game package is incomplete. Re-extract the entire ZIP. Missing or empty file: " + path);
#endif
	}
#endif
}

Rml::FileHandle SdlAssetFile::Open(const Rml::String& path) {
	SDL_IOStream* stream = SDL_IOFromFile(assetPath(path).c_str(), "rb");
	if (!stream) {
		return 0;
	}
	return static_cast<Rml::FileHandle>(reinterpret_cast<uintptr_t>(stream));
}

void SdlAssetFile::Close(Rml::FileHandle file) {
	if (SDL_IOStream* stream = Stream(file)) {
		SDL_CloseIO(stream);
	}
}

size_t SdlAssetFile::Read(void* buffer, size_t size, Rml::FileHandle file) {
	SDL_IOStream* stream = Stream(file);
	if (!stream || !buffer || size == 0) {
		return 0;
	}
	const Sint64 read = SDL_ReadIO(stream, buffer, size);
	if (read < 0) {
		return 0;
	}
	return static_cast<size_t>(read);
}

bool SdlAssetFile::Seek(Rml::FileHandle file, long offset, int origin) {
	SDL_IOStream* stream = Stream(file);
	if (!stream) {
		return false;
	}
	SDL_IOWhence whence = SDL_IO_SEEK_SET;
	if (origin == SEEK_CUR) {
		whence = SDL_IO_SEEK_CUR;
	} else if (origin == SEEK_END) {
		whence = SDL_IO_SEEK_END;
	}
	return SDL_SeekIO(stream, static_cast<Sint64>(offset), whence) >= 0;
}

size_t SdlAssetFile::Tell(Rml::FileHandle file) {
	SDL_IOStream* stream = Stream(file);
	if (!stream) {
		return 0;
	}
	const Sint64 tell = SDL_TellIO(stream);
	if (tell < 0) {
		return 0;
	}
	return static_cast<size_t>(tell);
}

} // namespace waffle
