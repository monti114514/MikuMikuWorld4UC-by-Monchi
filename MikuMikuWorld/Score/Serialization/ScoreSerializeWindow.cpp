#include "../../Application.h"
#include "ScoreSerializeWindow.h"

#include "../../AudioTrackUtils.h"
#include "../../File.h"
#include "SusSerializer.h"

#include "../../Localization.h"
#include "../../ApplicationConfiguration.h"
#include "../../Colors.h"
#include "../../ScoreEditor/ScoreEditor.h"
#include <algorithm>

namespace MikuMikuWorld
{
	static bool selectFormat(const ScoreFormatInfo& info, SerializeFormat& selected, bool enabled)
	{
		const bool active = selected == info.format;
		if (active)
		{
			const ImVec4 color = UI::accentColors[config.accentColor];
			ImGui::PushStyleColor(ImGuiCol_Header, color);
			ImGui::PushStyleColor(ImGuiCol_HeaderHovered, generateDarkColor(color));
			ImGui::PushStyleColor(ImGuiCol_HeaderActive, generateHighlightColor(color));
		}
		ImGui::BeginDisabled(!enabled);
		const bool changed = ImGui::Selectable(info.displayName().c_str(), active) && !active;
		ImGui::EndDisabled();
		if (active)
		{
			ImGui::PopStyleColor(3);
			ImGui::SetItemDefaultFocus();
		}
		if (changed)
			selected = info.format;
		return changed;
	}

	static std::string formatSusIssue(const SusCompatibilityIssue& issue)
	{
		const char* text = getString(issue.textKey.c_str());
		return issue.count > 1 ? IO::formatString("%s (%d)", text, issue.count) : text;
	}

	static void drawSusIssueList(const std::vector<SusCompatibilityIssue>& issues)
	{
		for (const auto& issue : issues)
		{
			const std::string text = formatSusIssue(issue);
			ImGui::BulletText("%s", text.c_str());
		}
	}

	enum class SusCompatibilityPopupResult
	{
		None,
		Continue,
		Cancel,
	};

	static bool hasSusCompatibilityIssues(const SusCompatibilityReport& report)
	{
		return report.hasErrors() || report.hasWarnings();
	}

	static SusCompatibilityPopupResult drawSusCompatibilityPopup(
	    const SusCompatibilityReport& report)
	{
		SusCompatibilityPopupResult result = SusCompatibilityPopupResult::None;
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(),
		                        ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSizeConstraints({ 480, 0 }, { 720, FLT_MAX });
		ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);
		const std::string title = IO::formatString("%s###sus_export_compatibility",
		                                           getString("sus_export_compatibility_title"));
		if (ImGui::BeginPopupModal(title.c_str(), NULL, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextWrapped("%s", getString("sus_export_compatibility_message"));
			ImGui::Spacing();

			if (report.hasErrors())
			{
				ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.30f, 1.0f),
				                   "%s", getString("sus_export_errors"));
				drawSusIssueList(report.errors);
				ImGui::Spacing();
			}

			if (report.hasWarnings())
			{
				ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.30f, 1.0f),
				                   "%s", getString("sus_export_warnings"));
				drawSusIssueList(report.warnings);
				ImGui::Spacing();
			}

			ImGui::Separator();
			const ImGuiStyle& style = ImGui::GetStyle();
			const float buttonWidth = 160.0f;
			const float spacing = style.ItemSpacing.x;
			const bool canContinue = !report.hasErrors();
			const float totalButtonWidth =
			    canContinue ? buttonWidth * 2.0f + spacing : buttonWidth;
			const float availableWidth = ImGui::GetContentRegionAvail().x;
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
			                     std::max(0.0f, availableWidth - totalButtonWidth));

			if (canContinue)
			{
				if (ImGui::Button(getString("sus_export_continue"), { buttonWidth, 0 }))
				{
					result = SusCompatibilityPopupResult::Continue;
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
			}
			if (ImGui::Button(getString("cancel"), { buttonWidth, 0 }))
			{
				result = SusCompatibilityPopupResult::Cancel;
				ImGui::CloseCurrentPopup();
			}

			ImGui::EndPopup();
		}
		return result;
	}

	DefaultScoreSerializeController::DefaultScoreSerializeController(Score score)
	{
		this->score = std::move(score);
	}

	DefaultScoreSerializeController::DefaultScoreSerializeController(Score score,
	                                                                 const std::string& filename)
	    : DefaultScoreSerializeController(std::move(score))
	{
		this->filename = filename;
		createSerializer();
	}

	void DefaultScoreSerializeController::createSerializer()
	{
		selectedFormat = toSerializeFormat(filename);
		const auto* info = findScoreFormat(selectedFormat);
		if (!info)
		{
			errorMessage = "No serializer found!";
			serializer.reset();
			return;
		}
		serializer = info->create(config.minifyOutput);
		if (info->native)
			scoreFilename = filename;
	}

	void DefaultScoreSerializeController::resetSusCompatibilityState()
	{
		susCompatibilityReport = {};
		susCompatibilityReportReady = false;
		susCompatibilityAccepted = false;
		pendingExportFileDialog = false;
	}

	bool DefaultScoreSerializeController::prepareSusCompatibilityReport()
	{
		if (selectedFormat != SerializeFormat::SusFormat)
			return true;
		if (!susCompatibilityReportReady)
		{
			susCompatibilityReport = SusSerializer::getCompatibilityReport(score);
			susCompatibilityReportReady = true;
			susCompatibilityAccepted = !hasSusCompatibilityIssues(susCompatibilityReport);
		}
		return susCompatibilityAccepted;
	}

	void DefaultScoreSerializeController::openExportFileDialog()
	{
		IO::FileDialog fileDialog{};
		fileDialog.title = "Export Chart";
		fileDialog.filters = { getFormatFilter(selectedFormat) };
		fileDialog.defaultExtension = getFormatDefaultExtension(selectedFormat);
		fileDialog.parentWindowHandle = Application::windowState.windowHandle;

		if (fileDialog.saveFile() == IO::FileDialogResult::OK)
		{
			this->filename = fileDialog.outputFilename;
			createSerializer();
			ImGui::CloseCurrentPopup();
		}
	}

	SerializeResult DefaultScoreSerializeController::update()
	{
		if (serializer && !filename.empty())
		{
			if (!prepareSusCompatibilityReport())
			{
				if (!ImGui::IsPopupOpen("###sus_export_compatibility"))
					ImGui::OpenPopup("###sus_export_compatibility");
				switch (drawSusCompatibilityPopup(susCompatibilityReport))
				{
				case SusCompatibilityPopupResult::Continue:
					susCompatibilityAccepted = true;
					break;
				case SusCompatibilityPopupResult::Cancel:
					return SerializeResult::Cancel;
				case SusCompatibilityPopupResult::None:
					break;
				}
				return SerializeResult::None;
			}

			try
			{
				if (selectedFormat == SerializeFormat::LvlDataFormat && AudioTrackUtils::hasAudioTrackEdits(score))
				{
					score.metadata.musicOffset =
					    AudioTrackUtils::getRenderedTimelineStartMs(score, score.metadata.musicOffset);
					const auto audioPath = AudioTrackUtils::editedAudioFilename(score, filename);
					const bool overwrite = std::filesystem::exists(std::filesystem::u8path(audioPath));
					if (overwrite &&
					    IO::messageBox(APP_NAME, std::string(getString("confirm_replace_file")) + "\n" + audioPath,
					                   IO::MessageBoxButtons::YesNo, IO::MessageBoxIcon::Warning,
					                   Application::windowState.windowHandle) != IO::MessageBoxResult::Yes)
						return SerializeResult::Cancel;
					IO::StagedFile chart(std::filesystem::u8path(filename));
					IO::StagedFile audio(std::filesystem::u8path(audioPath), true);
					serializer->serialize(score, chart.path().u8string());
					Result audioResult = AudioTrackUtils::exportEditedAudio(score, audio.path().u8string());
					if (!audioResult.isOk())
					{
						errorMessage = IO::formatString("%s\n%s: %s",
						                                "Failed to export edited audio",
						                                getString("error"),
						                                audioResult.getMessage().c_str());
						return SerializeResult::Error;
					}
					chart.commitWith(audio, overwrite);
				}
				else
					serializer->serialize(score, filename);
				serializer.reset();
				return SerializeResult::SerializeSuccess;
			}
			catch (const std::exception& err)
			{
				errorMessage = IO::formatString("%s\n"
				                                "%s: %s",
				                                getString("error_save_score_file"),
				                                getString("error"), err.what());
				return SerializeResult::Error;
			}
		}
		else if (filename.empty())
		{
			SerializeResult result = SerializeResult::None;
			if (!ImGui::IsPopupOpen("###serializer_picker"))
				ImGui::OpenPopup("###serializer_picker");

			ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Always,
			                        ImVec2(0.5f, 0.5f));
			ImGui::SetNextWindowSize({ 560, 260 }, ImGuiCond_Always);
			ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);
			if (ImGui::BeginPopupModal(APP_NAME "###serializer_picker", NULL,
			                           ImGuiWindowFlags_NoResize))
			{
				const ImGuiStyle& style = ImGui::GetStyle();
				ImGui::Text(getString("export_as_file_format"));
				const bool canMinify = selectedFormat != SerializeFormat::SusFormat;
				bool minifyOutput = canMinify && config.minifyOutput;
				ImGui::BeginDisabled(!canMinify);
				if (ImGui::Checkbox(getString("minify"), &minifyOutput) && canMinify)
					config.minifyOutput = minifyOutput;
				ImGui::EndDisabled();
				ImVec2 avail = ImGui::GetContentRegionAvail();
				float btnWidth = avail.x / 2 - style.ItemSpacing.x * 2,
				      btnHeight = ImGui::GetFrameHeight();

				if (ImGui::BeginListBox("###score_format_list",
				                        { avail.x, avail.y - btnHeight - style.ItemSpacing.y * 2 }))
				{
					for (const auto& info : scoreFormats())
					{
						if (!info.showInExport)
							continue;
						// Let the SUS dialog explain incompatibilities instead of disabling the entry.
						const bool enabled = info.format == SerializeFormat::SusFormat || info.canSerialize(score);
						if (selectFormat(info, selectedFormat, enabled))
							resetSusCompatibilityState();
					}
					ImGui::EndListBox();
				}

				ImGui::BeginDisabled(!isValidFormat(selectedFormat));
				if (ImGui::Button(getString("select"), { btnWidth, btnHeight }))
				{
					if (selectedFormat == SerializeFormat::SusFormat &&
					    !prepareSusCompatibilityReport())
					{
						pendingExportFileDialog = true;
						ImGui::OpenPopup("###sus_export_compatibility");
					}
					else
						pendingExportFileDialog = true;
				}
				ImGui::EndDisabled();
				ImGui::SameLine(0, ImGui::GetStyle().ItemSpacing.x * 2);
				if (ImGui::Button(getString("cancel"), { btnWidth, btnHeight }))
				{
					ImGui::CloseCurrentPopup();
					result = SerializeResult::Cancel;
				}

				switch (drawSusCompatibilityPopup(susCompatibilityReport))
				{
				case SusCompatibilityPopupResult::Continue:
					susCompatibilityAccepted = true;
					break;
				case SusCompatibilityPopupResult::Cancel:
					pendingExportFileDialog = false;
					break;
				case SusCompatibilityPopupResult::None:
					break;
				}

				if (pendingExportFileDialog &&
				    !ImGui::IsPopupOpen("###sus_export_compatibility"))
				{
					pendingExportFileDialog = false;
					openExportFileDialog();
				}
				ImGui::EndPopup();
			}
			return result;
		}
		else
			// Has filename but no valid serializer
			return SerializeResult::Error;
	}

	DefaultScoreDeserializeController::DefaultScoreDeserializeController(
	    const std::string& filename)
	{
		this->filename = filename;
		SerializeFormat format = toSerializeFormat(filename);
		if (isValidFormat(format))
		{
			selectedFormat = format;
			createDeserializer();
		}
	}

	void DefaultScoreDeserializeController::createDeserializer()
	{
		const auto* info = findScoreFormat(selectedFormat);
		if (!info)
		{
			deserializer.reset();
			filename.clear();
			errorMessage = "No deserializer found!";
			return;
		}
		deserializer = info->create(true);
		if (info->native)
			scoreFilename = filename;
	}

	SerializeResult DefaultScoreDeserializeController::update()
	{
		if (deserializer && !filename.empty())
		{
			try
			{
				score = deserializer->deserialize(filename);
				return SerializeResult::DeserializeSuccess;
			}
			catch (PartialScoreDeserializeError& partialError)
			{
				score = partialError.getScore();
				errorMessage = partialError.what();
				return SerializeResult::PartialDeserializeSuccess;
			}
			catch (std::exception& error)
			{
				errorMessage =
				    IO::formatString("%s\n"
				                     "%s: %s\n"
				                     "%s: %s",
				                     getString("error_load_score_file"), getString("score_file"),
				                     filename.c_str(), getString("error"), error.what());
				return SerializeResult::Error;
			}
		}
		else if (!filename.empty())
		{
			SerializeResult result = SerializeResult::None;
			if (!ImGui::IsPopupOpen("###deserializer_picker"))
				ImGui::OpenPopup("###deserializer_picker");

			ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Always,
			                        ImVec2(0.5f, 0.5f));
			ImGui::SetNextWindowSize({ 560, 260 }, ImGuiCond_Always);
			ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);
			if (ImGui::BeginPopupModal(APP_NAME "###deserializer_picker", NULL,
			                           ImGuiWindowFlags_NoResize))
			{
				const ImGuiStyle& style = ImGui::GetStyle();
				ImGui::Text("%s '%s'\n%s", getString("unknown_file_format"), filename.c_str(),
				            getString("open_as_file_format"));
				ImVec2 avail = ImGui::GetContentRegionAvail();
				float btnWidth = avail.x / 2 - style.ItemSpacing.x * 2,
				      btnHeight = ImGui::GetFrameHeight();

				if (ImGui::BeginListBox("###score_format_list",
				                        { avail.x, avail.y - btnHeight - style.ItemSpacing.y * 2 }))
				{
					for (const auto& info : scoreFormats())
						selectFormat(info, selectedFormat, true);
					ImGui::EndListBox();
				}

				ImGui::BeginDisabled(!isValidFormat(selectedFormat));
				if (ImGui::Button(getString("select"), { btnWidth, btnHeight }))
				{
					createDeserializer();
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndDisabled();
				ImGui::SameLine(0, ImGui::GetStyle().ItemSpacing.x * 2);
				if (ImGui::Button(getString("cancel"), { btnWidth, btnHeight }))
				{
					result = SerializeResult::Cancel;
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}
			return result;
		}
		else
			return SerializeResult::Error;
	}

	void ScoreSerializeWindow::update(ScoreEditor& editor, ScoreContext& context,
	                                  ScoreEditorTimeline& timeline)
	{
		if (!controller)
			return;
		switch (controller->update())
		{
		case SerializeResult::PartialSerializeSuccess:
			IO::messageBox(APP_NAME, controller->getErrorMessage(), IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Warning, Application::windowState.windowHandle);
			controller.reset();
			break;
		case SerializeResult::SerializeSuccess:
			IO::messageBox(APP_NAME, IO::formatString(getString("export_successful")),
			               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Information,
			               Application::windowState.windowHandle);
			controller.reset();
			break;
		case SerializeResult::PartialDeserializeSuccess:
			IO::messageBox(APP_NAME, controller->getErrorMessage(), IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Warning, Application::windowState.windowHandle);
			[[fallthrough]];
		case SerializeResult::DeserializeSuccess:
			context.clearSelection();
			context.history.clear();
			context.score = std::move(controller->getScore());
			context.scorePreviewDrawData.clear();
			context.selectedLayer = 0;
			context.workingData =
			    EditorScoreData(context.score.metadata, controller->getScoreFilename());

			editor.loadMusic(context.workingData.musicFilename);

			context.scoreStats.calculateStats(context.score);
			timeline.calculateMaxOffsetFromScore(context.score);

			UI::setWindowTitle((context.workingData.filename.size()
			                        ? IO::File::getFilename(context.workingData.filename)
			                        : windowUntitled));
			if (!controller->getFilename().empty())
				editor.updateRecentFilesList(controller->getFilename());
			if (!droppedMusic.empty() && droppedMusic != context.workingData.musicFilename)
				editor.loadMusic(droppedMusic);

			controller.reset();
			break;
		default:
		case SerializeResult::Error:
			IO::messageBox(APP_NAME, controller->getErrorMessage(), IO::MessageBoxButtons::Ok,
			               IO::MessageBoxIcon::Error, Application::windowState.windowHandle);
			controller.reset();
			break;
		case SerializeResult::Cancel:
			controller.reset();
			break;
		case SerializeResult::None:
			break;
		}
	}

	void ScoreSerializeWindow::serialize(const ScoreContext& context)
	{
		Score score = context.score;
		score.metadata = context.workingData.toScoreMetadata();
		controller = std::make_unique<DefaultScoreSerializeController>(std::move(score));
	}

	void ScoreSerializeWindow::serialize(const ScoreContext& context, const std::string& filename)
	{
		Score score = context.score;
		score.metadata = context.workingData.toScoreMetadata();
		controller = std::make_unique<DefaultScoreSerializeController>(std::move(score), filename);
	}

	void ScoreSerializeWindow::deserialize(const std::string& filename, const std::string& music)
	{
		droppedMusic = music;
		controller.reset();
		controller = std::make_unique<DefaultScoreDeserializeController>(filename);
	}
}
