#include "Typography.h"
#include "File.h"
#include "IconsFontAwesome5.h"
#include "Localization.h"
#include <array>
#include <cmath>
#include <stdexcept>
#include <ShlObj.h>

namespace MikuMikuWorld::Typography
{
	namespace
	{
		std::array<ImFont*, static_cast<size_t>(Role::Count)> faces{};
		float dpiScale = 1.0f;

		std::string systemFont(const char* name)
		{
			wchar_t folder[MAX_PATH];
			if (FAILED(SHGetFolderPathW(nullptr, CSIDL_FONTS, nullptr, SHGFP_TYPE_CURRENT, folder)))
				return {};
			auto path = (std::filesystem::path(folder) / name).u8string();
			return IO::File::exists(path) ? path : std::string{};
		}

		// Labels can come from external translations as well as the built-in fallback.
		// Only the body font also needs the full repertoire for arbitrary chart data.
		void buildRanges(ImFontAtlas& atlas, ImVector<ImWchar>& body, ImVector<ImWchar>& labels)
		{
			ImFontGlyphRangesBuilder builder;
			builder.AddRanges(atlas.GetGlyphRangesDefault());
			builder.AddText(u8"…×−↑↓←→");
			static constexpr ImWchar latinExtended[] = { 0x0100, 0x017f, 0 };
			builder.AddRanges(latinExtended);
			for (const auto& language : Localization::languages)
				for (const auto& entry : language.second->translations())
					builder.AddText(entry.second.c_str());
			builder.BuildRanges(&labels);

			builder.AddRanges(atlas.GetGlyphRangesJapanese());
			builder.AddRanges(atlas.GetGlyphRangesKorean());
			builder.AddRanges(atlas.GetGlyphRangesCyrillic());
			builder.AddRanges(atlas.GetGlyphRangesVietnamese());
			builder.AddRanges(atlas.GetGlyphRangesChineseFull());
			builder.BuildRanges(&body);
		}
	}

	float scale() { return dpiScale; }

	ImFont* font(Role role)
	{
		return faces[static_cast<size_t>(role)];
	}

	void build(const std::string& directory, float dpi)
	{
		ImGuiIO& io = ImGui::GetIO();
		auto& atlas = *io.Fonts;
		auto regular = directory + "NotoSansCJK-Regular.ttc";
		auto bold = directory + "NotoSansCJK-Bold.ttc";
		const auto icons = directory + "fa-solid-900.ttf";
		const auto latin = systemFont("segoeui.ttf");
		const auto latinBold = systemFont("segoeuib.ttf");
		// Support portable installations with older or incomplete resource folders.
		if (!IO::File::exists(regular)) regular = systemFont("YuGothM.ttc");
		if (!IO::File::exists(bold)) bold = systemFont("YuGothB.ttc");
		if (regular.empty()) regular = latin;
		if (bold.empty()) bold = regular;

		dpiScale = dpi;
		io.FontDefault = nullptr;
		faces.fill(nullptr);
		atlas.Clear();
		atlas.Flags |= ImFontAtlasFlags_NoPowerOfTwoHeight;
		ImVector<ImWchar> body, labels;
		buildRanges(atlas, body, labels);
		const ImWchar iconRange[] = { ICON_MIN_FA, ICON_MAX_FA, 0 };
		ImFontGlyphRangesBuilder fileBuilder;
		ImVector<ImWchar> fileIcon;
		fileBuilder.AddText(ICON_FA_FILE);
		fileBuilder.BuildRanges(&fileIcon);
		ImFontGlyphRangesBuilder toolBuilder;
		ImVector<ImWchar> toolIcons;
		toolBuilder.AddText(ICON_FA_OBJECT_GROUP ICON_FA_LAYER_GROUP ICON_FA_ERASER ICON_FA_BOOKMARK);
		toolBuilder.BuildRanges(&toolIcons);

		ImFontConfig text;
		text.OversampleH = 1;
		text.PixelSnapH = true;
		text.RasterizerMultiply = 1.05f;
		auto load = [&](Role role, const std::string& path, float size, const ImWchar* ranges,
		                const std::string& fallback) {
			const float pixels = std::round(size * dpi);
			auto* face = atlas.AddFontFromFileTTF(path.c_str(), pixels, &text, ranges);
			if (!face) throw std::runtime_error("Failed to load font: " + path);
			faces[static_cast<size_t>(role)] = face;

			// ImGui only merges missing glyphs, e.g. Turkish letters absent in Noto Sans CJK.
			if (!fallback.empty() && fallback != path)
			{
				auto merge = text;
				merge.MergeMode = true;
				atlas.AddFontFromFileTTF(fallback.c_str(), pixels, &merge, ranges);
			}
		};
		if (!regular.empty())
			load(Role::Body, regular, 18, body.Data, latin);
		else
			faces[static_cast<size_t>(Role::Body)] = atlas.AddFontDefault();
		io.FontDefault = font(Role::Body);

		if (IO::File::exists(icons))
		{
			ImFontConfig icon;
			icon.MergeMode = true;
			icon.GlyphMinAdvanceX = std::round(13 * dpi);
			icon.OversampleH = 1;
			atlas.AddFontFromFileTTF(icons.c_str(), std::round(12 * dpi), &icon, iconRange);
			load(Role::FileIcon, icons, 36, fileIcon.Data, {});
			load(Role::ToolIcon, icons, 18, toolIcons.Data, {});
		}
		if (!regular.empty())
		{
			load(Role::Caption, regular, 16, labels.Data, latin);
			load(Role::Emphasis, bold, 18, labels.Data, latinBold);
			load(Role::Section, bold, 22, labels.Data, latinBold);
			load(Role::Title, bold, 24, labels.Data, latinBold);
		}
		for (auto& face : faces)
			if (!face) face = io.FontDefault;

		// All ranges are alive through the single build. Drop source files and range
		// references now, and let the renderer release pixel data after upload.
		if (!atlas.Build()) throw std::runtime_error("Failed to build the UI font atlas.");
		atlas.ClearInputData();
	}
}
