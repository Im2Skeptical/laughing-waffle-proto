#include "sdl_asset_file.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace waffle {
namespace {

SDL_IOStream* Stream(Rml::FileHandle file) {
	return reinterpret_cast<SDL_IOStream*>(static_cast<uintptr_t>(file));
}

} // namespace

const std::string& assetOverlayRoot() {
#if defined(WAFFLE_ASSET_OVERLAY) && defined(SDL_PLATFORM_ANDROID)
	static const std::string root = [] {
		const char* external = SDL_GetAndroidExternalStoragePath();
		return external ? std::string(external) + "/overlay/" : std::string();
	}();
#else
	static const std::string root;
#endif
	return root;
}

std::string assetPath(const std::string& path) {
	const auto& root = assetOverlayRoot();
	if (root.empty() || path.empty() || path.front() == '/') return path;
	std::string candidate = root + path;
	SDL_PathInfo info{};
	if (SDL_GetPathInfo(candidate.c_str(), &info) && info.type == SDL_PATHTYPE_FILE) return candidate;
	return path;
}

std::string readAsset(const char* source) {
	const std::string path = assetPath(source);
	std::size_t size = 0;
	const std::unique_ptr<void, decltype(&SDL_free)> data(SDL_LoadFile(path.c_str(), &size), SDL_free);
	if (!data) throw std::runtime_error("Could not read " + path + ": " + SDL_GetError());
	return {static_cast<const char*>(data.get()), size};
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
