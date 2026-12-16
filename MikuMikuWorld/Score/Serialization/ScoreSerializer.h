#pragma once

#include "../../Score.h"
#include "../../File.h"
#include <array>
#include <memory>
#include <stdexcept>
#include <string>

namespace MikuMikuWorld
{
	class ScoreSerializer
	{
	  public:
		virtual void serialize(const Score& score, std::string filename) = 0;
		virtual Score deserialize(std::string filename) = 0;

		ScoreSerializer() {}
		virtual ~ScoreSerializer() {};
	};

	enum class SerializeFormat
	{
		MonchiNativeFormat,
		UntitledChartsNativeFormat,
		NativeFormat,
		SusFormat,
		UscFormat,
		LvlDataFormat,
		FormatCount
	};

	struct ScoreFormatInfo
	{
		SerializeFormat format;
		const IO::FileDialogFilter& filter;
		const char* defaultExtension;
		const char* alternateExtension;
		bool native;
		bool showInExport;
		bool (*canSerialize)(const Score&);
		std::unique_ptr<ScoreSerializer> (*create)(bool minify);

		std::string displayName() const;
	};

	using ScoreFormats = std::array<ScoreFormatInfo, static_cast<size_t>(SerializeFormat::FormatCount)>;
	const ScoreFormats& scoreFormats();
	const ScoreFormatInfo* findScoreFormat(SerializeFormat format);

	enum class SerializeResult
	{
		None,
		Cancel,
		SerializeSuccess,
		DeserializeSuccess,
		Error,
		PartialSerializeSuccess,
		PartialDeserializeSuccess,
	};

	class ScoreSerializeController
	{
	  protected:
		ScoreSerializeController() = default;

	  public:
		Score& getScore();
		const std::string& getFilename() const;
		const std::string& getScoreFilename() const;
		const std::string& getErrorMessage() const;

		virtual SerializeResult update() = 0;
		virtual ~ScoreSerializeController() {};

		static SerializeFormat toSerializeFormat(const std::string_view& filename);
		static bool isValidFormat(SerializeFormat format);
		static IO::FileDialogFilter getFormatFilter(SerializeFormat format);
		static std::string getFormatDefaultExtension(SerializeFormat format);
	  protected:
		std::string errorMessage;
		std::string filename;
		std::string scoreFilename;
		Score score;
	};

	class PartialScoreDeserializeError : public std::runtime_error
	{
	  public:
		PartialScoreDeserializeError(Score score, const std::string& message)
		    : partialScore(std::move(score)), std::runtime_error(message)
		{
		}

		inline const Score& getScore() const { return partialScore; }

	  private:
		Score partialScore;
	};
}
