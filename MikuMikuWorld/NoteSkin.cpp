#include "NoteSkin.h"
#include "File.h"
#include <Windows.h>
#include <wincrypt.h>
#include <algorithm>
#include <filesystem>

#pragma comment(lib, "crypt32.lib")

namespace MikuMikuWorld
{
	namespace
	{
		struct LegacySkin
		{
			const char* name;
			size_t requiredSprites;
			const char* imageHash;
			const char* layoutHash;
		};

		// Frozen SHA-256 fingerprints of v2.0.0 and v2.0.1, with LF for layouts.
		// Never regenerate these when replacing the bundled defaults.
		constexpr LegacySkin legacySkins[] = {
			{ "stage", 10,
			  "1ff0bd12981cc3b3821e7b926f8a94c680f1a94a95e2976e60ac5f4039cfce5a",
			  "c78d14671487123228003ddb84ddd93717298e6577ff6b9a4ba1b8dfcc7dd2a8" },
			{ "notes1", 37,
			  "44674af6f87b51f671cb719f817e482404faa3e16c66180c81895370a1380863",
			  "132a8bb39f4d330bcb4ba99fc94fa33c86a47af6585272e46690bc10f18f6082" },
			{ "notes2", 1,
			  "f847bab279ae8c9d09a8c5a3b6eb6dc1dbcb25277f6344ab01f6f9204eed86cf",
			  "6f660c638c5fb192d48be38e950bb452afecc7a12e643ba7ed872cd596b0180e" },
			{ "notes3", 1,
			  "9aaaa9d20601b8a74fe551cd294fb2bca31f339318159cffef31ab1f9ac29d0b",
			  "df4de74078891d88cf592a47828fb8346864f5394d0d242c81abd8f2ed5a75e6" },
			{ "longNoteLine", 4,
			  "f20337dc65ab7fa707e526e37e85e27ef543fef8710a076b0f3bc58a2748d1cc",
			  "5469f0edfb3305adebe5041fd0be021b1490656ec23e03a436819ddbbb126742" },
			{ "touchLine_eff", 4,
			  "7309f94c2ff604b3fbac9fb293db96def4f6321c88c6d5ccf9b681d73d94c27f",
			  "e39fe9970d0a773b0dac09b37bea8afb1eed1f41b3e2b7566454e1f65b7ff4c2" },
			{ "guideColors", 8,
			  "eaa23672d1bd1adfcb27c8547177ce14688ddd6abe9b139cf5864de728d3b5fd",
			  "a1e4b1ffb52cb47651075c780c77bda0f188f726cbb0e13433e9de78e52b2430" },
		};

		bool isOverride(const std::string& path, const char* original, bool layout)
		{
			std::error_code ec;
			auto size = std::filesystem::file_size(std::filesystem::u8path(path), ec);
			if (ec)
				return false;
			// Larger files cannot match any of the original assets.
			if (size > 2 * 1024 * 1024)
				return true;

			auto data = IO::File(path, IO::FileMode::ReadBinary).readAllBytes();
			if (layout)
				data.erase(std::remove(data.begin(), data.end(), '\r'), data.end());
			BYTE digest[32];
			DWORD length = sizeof(digest);
			if (!CryptHashCertificate2(L"SHA256", 0, nullptr, data.data(), static_cast<DWORD>(data.size()), digest, &length))
				return true;

			constexpr char hex[] = "0123456789abcdef";
			for (BYTE b : digest)
				if (hex[b >> 4] != *original++ || hex[b & 15] != *original++)
					return true;
			return false;
		}
	}

	std::vector<NoteSkinTexture> resolveNoteSkin(const std::string& texturesDir)
	{
		std::vector<NoteSkinTexture> result;
		for (const auto& skin : legacySkins)
		{
			std::string png = std::string(skin.name) + ".png";
			std::string spr = std::string("spr/") + skin.name + ".txt";
			auto image = texturesDir + png;
			auto layout = texturesDir + spr;
			auto defaultImage = texturesDir + "defaults/" + png;
			auto defaultLayout = texturesDir + "defaults/" + spr;
			// Keep the matching layout with a custom atlas, even if that layout was stock.
			bool custom = isOverride(image, skin.imageHash, false) || !IO::File::exists(defaultImage);
			bool useLayout = (custom && IO::File::exists(layout)) || isOverride(layout, skin.layoutHash, true)
			                 || !IO::File::exists(defaultLayout);
			result.push_back({ custom ? image : defaultImage, useLayout ? layout : defaultLayout,
			                   defaultImage, defaultLayout, skin.requiredSprites });
		}
		return result;
	}
}
