#include "ScoreSerializer.h"
#include "NativeScoreSerializer.h"
#include "SonolusSerializer.h"
#include "SusSerializer.h"
#include "UscSerializer.h"
#include "../../Constants.h"
#include "../../IO.h"
#include "../../File.h"
#include <array>
#include <algorithm>
#include <cctype>

namespace MikuMikuWorld
{
	const ScoreFormats& scoreFormats()
	{
		// Resolve the file dialog filters on first use, after global initialization.
		using Format = SerializeFormat;
		using Serializer = std::unique_ptr<ScoreSerializer>;
		static const ScoreFormats formats{{
			{ Format::MonchiNativeFormat, IO::mchMmwsFilter, MCH_MMWS_EXTENSION, nullptr, true, false,
			  NativeScoreSerializer::canSerialize, [](bool) -> Serializer {
				  return std::make_unique<NativeScoreSerializer>(NativeScoreFormat::Monchi);
			  } },
			{ Format::UntitledChartsNativeFormat, IO::ucMmwsFilter, UC_MMWS_EXTENSION, nullptr, true, false,
			  NativeScoreSerializer::canSerialize, [](bool) -> Serializer {
				  return std::make_unique<NativeScoreSerializer>(NativeScoreFormat::UntitledCharts);
			  } },
			{ Format::NativeFormat, IO::mmwsFilter, MMWS_EXTENSION, CC_MMWS_EXTENSION, true, false,
			  NativeScoreSerializer::canSerialize, [](bool) -> Serializer {
				  return std::make_unique<NativeScoreSerializer>();
			  } },
			{ Format::SusFormat, IO::susFilter, SUS_EXTENSION, nullptr, false, true,
			  SusSerializer::canSerialize, [](bool) -> Serializer {
				  return std::make_unique<SusSerializer>();
			  } },
			{ Format::UscFormat, IO::uscFilter, USC_EXTENSION, nullptr, false, false,
			  UscSerializer::canSerialize, [](bool minify) -> Serializer {
				  return std::make_unique<UscSerializer>(minify);
			  } },
			{ Format::LvlDataFormat, IO::lvlDatFilter, GZ_JSON_EXTENSION, JSON_EXTENSION, false, true,
			  PySekaiEngine::canSerialize, [](bool minify) -> Serializer {
				  return std::make_unique<SonolusSerializer>(
				      std::make_unique<PySekaiEngine>(), minify, !minify);
			  } },
		}};
		return formats;
	}

	std::string ScoreFormatInfo::displayName() const
	{
		return filter.filterName + " (" + filter.filterType + ")";
	}

	const ScoreFormatInfo* findScoreFormat(SerializeFormat format)
	{
		for (const auto& info : scoreFormats())
			if (info.format == format)
				return &info;
		return nullptr;
	}

	SerializeFormat ScoreSerializeController::toSerializeFormat(const std::string_view& filename)
	{
		std::string lower(filename);
		std::transform(lower.begin(), lower.end(), lower.begin(),
		               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		for (const auto& info : scoreFormats())
			if (IO::endsWith(lower, info.defaultExtension) ||
			    (info.alternateExtension && IO::endsWith(lower, info.alternateExtension)))
				return info.format;
		return SerializeFormat::FormatCount;
	}

	bool ScoreSerializeController::isValidFormat(SerializeFormat format)
	{
		return findScoreFormat(format) != nullptr;
	}

	IO::FileDialogFilter ScoreSerializeController::getFormatFilter(SerializeFormat format)
	{
		const auto* info = findScoreFormat(format);
		return info ? info->filter : IO::allFilter;
	}

	std::string ScoreSerializeController::getFormatDefaultExtension(SerializeFormat format)
	{
		const auto* info = findScoreFormat(format);
		if (!info)
			return {};
		// Legacy files are read-only. Default new saves to the current native format.
		return (format == SerializeFormat::NativeFormat ? MCH_MMWS_EXTENSION : info->defaultExtension) + 1;
	}

	Score& ScoreSerializeController::getScore() { return score; }

	const std::string& ScoreSerializeController::getFilename() const { return filename; }

	const std::string& ScoreSerializeController::getScoreFilename() const { return scoreFilename; }

	const std::string& ScoreSerializeController::getErrorMessage() const { return errorMessage; }
}
