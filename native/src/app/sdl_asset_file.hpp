#pragma once

#include <RmlUi/Core.h>

#include "asset_overlay.hpp"

#include <string>

namespace waffle {

std::string readAsset(const char* path);
std::string gameAssetPath(const std::string& relative);
std::string readGameAsset(const std::string& relative);
void verifyGameAssets();

// SDL reads UTF-8 file paths on Windows and relative package assets on Android.
class SdlAssetFile final : public Rml::FileInterface {
public:
	Rml::FileHandle Open(const Rml::String& path) override;
	void Close(Rml::FileHandle file) override;
	size_t Read(void* buffer, size_t size, Rml::FileHandle file) override;
	bool Seek(Rml::FileHandle file, long offset, int origin) override;
	size_t Tell(Rml::FileHandle file) override;
};

} // namespace waffle
