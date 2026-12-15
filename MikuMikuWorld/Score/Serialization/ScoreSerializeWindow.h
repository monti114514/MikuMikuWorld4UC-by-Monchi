#pragma once
#include "ScoreSerializer.h"
#include "SusCompatibilityReport.h"
#include "../../ScoreEditor/Context/ScoreContext.h"

namespace MikuMikuWorld
{
	class DefaultScoreSerializeController : public ScoreSerializeController
	{
		static bool isSerializable(SerializeFormat format, const Score& score);
		void createSerializer();
		void resetSusCompatibilityState();
		bool prepareSusCompatibilityReport();
		void openExportFileDialog();
		
	  public:
		DefaultScoreSerializeController(Score score);
		DefaultScoreSerializeController(Score score, const std::string& filename);

		SerializeResult update() override;

	  private:
		std::unique_ptr<ScoreSerializer> serializer;
		std::vector<bool> serializable;
		SerializeFormat selectedFormat{ -1 };
		SusCompatibilityReport susCompatibilityReport;
		bool susCompatibilityReportReady{ false };
		bool susCompatibilityAccepted{ false };
		bool pendingExportFileDialog{ false };
	};

	class DefaultScoreDeserializeController : public ScoreSerializeController
	{
		void createDeserializer();
	public:
		DefaultScoreDeserializeController(const std::string& filename);

		SerializeResult update() override;

	  private:
		std::unique_ptr<ScoreSerializer> deserializer;
		SerializeFormat selectedFormat{ -1 };
	};

	class ScoreEditor;
	class ScoreSerializeWindow
	{
	  public:
		ScoreSerializeWindow() = default;
		bool isBusy() const { return controller != nullptr; }
		void update(ScoreEditor& editor, ScoreContext& context, ScoreEditorTimeline& timeline);
		void serialize(const ScoreContext& context);
		void serialize(const ScoreContext& context, const std::string& filename);
		void deserialize(const std::string& filename, const std::string& music = {});

	  private:
		std::unique_ptr<ScoreSerializeController> controller{};
		std::string droppedMusic;
	};
}
