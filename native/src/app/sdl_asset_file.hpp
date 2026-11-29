#pragma once

#include <RmlUi/Core.h>

#include <string>

namespace waffle {

// Dev Android builds (WAFFLE_ASSET_OVERLAY) read a relative asset from the
// app's external files overlay when phone.ps1 or the updater has placed it
// there, then fall back to the APK. Other builds return the path unchanged.
std::string assetPath(const std::string& path);
// The overlay directory with a trailing slash, or empty when disabled.
const std::string& assetOverlayRoot();
std::string readAsset(const char* path);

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
