#include "ScoreSerializer.h"
#include "../../Localization.h"
#include "../../Constants.h"
#include "../../IO.h"
#include "../../File.h"
#include <array>
#include <algorithm>
#include <cctype>

namespace MikuMikuWorld
{
	SerializeFormat
	ScoreSerializeController::toSerializeFormat(const std::string_view& filename)
	{
		std::string lower(filename);
		std::transform(lower.begin(), lower.end(), lower.begin(),
		               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		const auto hasExtension = [&](std::string_view extension) { return IO::endsWith(lower, extension); };
		if (hasExtension(MCH_MMWS_EXTENSION))
		{
			return SerializeFormat::MonchiNativeFormat;
		}
		else if (hasExtension(UC_MMWS_EXTENSION))
		{
			return SerializeFormat::UntitledChartsNativeFormat;
		}
		else if (hasExtension(MMWS_EXTENSION) || hasExtension(CC_MMWS_EXTENSION))
		{
			return SerializeFormat::NativeFormat;
		}
		else if (hasExtension(SUS_EXTENSION))
		{
			return SerializeFormat::SusFormat;
		}
		else if (hasExtension(USC_EXTENSION))
		{
			return SerializeFormat::UscFormat;
		}
		else if (hasExtension(JSON_EXTENSION) || hasExtension(GZ_JSON_EXTENSION))
		{
			return SerializeFormat::LvlDataFormat;
		}
		return SerializeFormat::FormatCount;
	}

	bool ScoreSerializeController::isValidFormat(SerializeFormat format)
	{
		return static_cast<int>(format) >= 0 &&
		       static_cast<int>(format) < static_cast<int>(SerializeFormat::FormatCount);
	}

	IO::FileDialogFilter ScoreSerializeController::getFormatFilter(SerializeFormat format)
	{
		switch (format)
		{
		case SerializeFormat::MonchiNativeFormat:
			return IO::mchMmwsFilter;
		case SerializeFormat::UntitledChartsNativeFormat:
			return IO::ucMmwsFilter;
		case SerializeFormat::NativeFormat:
			return IO::mmwsFilter;
		case SerializeFormat::SusFormat:
			return IO::susFilter;
		case SerializeFormat::UscFormat:
			return IO::uscFilter;
		case SerializeFormat::LvlDataFormat:
			return IO::lvlDatFilter;
		default:
			return IO::allFilter;
		}
	}

	std::string ScoreSerializeController::getFormatDefaultExtension(SerializeFormat format)
	{
		switch (format)
		{
		case SerializeFormat::MonchiNativeFormat:
			return "mchmmws";
		case SerializeFormat::UntitledChartsNativeFormat:
			return "unchmmws";
		case SerializeFormat::NativeFormat:
			return "mchmmws";
		case SerializeFormat::SusFormat:
			return "sus";
		case SerializeFormat::UscFormat:
			return "usc";
		case SerializeFormat::LvlDataFormat:
			return "json.gz";
		default:
			return "";
		}
	}

	Score& ScoreSerializeController::getScore() { return score; }

	const std::string& ScoreSerializeController::getFilename() const { return filename; }

	const std::string& ScoreSerializeController::getScoreFilename() const { return scoreFilename; }

	const std::string& ScoreSerializeController::getErrorMessage() const { return errorMessage; }
}
