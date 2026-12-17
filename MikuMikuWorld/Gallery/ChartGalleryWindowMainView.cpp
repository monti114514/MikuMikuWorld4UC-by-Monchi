#include "ChartGalleryWindow.h"
#include "../Typography.h"
#include "../IconsFontAwesome5.h"
#include "../Localization.h"
#include "../Score/Serialization/ScoreSerializer.h"
#include <algorithm>
#include <cstring>
namespace
{
	std::string toLowerAscii(std::string s)
	{
		for (char& c : s) {
			if (c >= 'A' && c <= 'Z')
				c += ('a' - 'A');
		}
		return s;
	}
}

namespace MikuMikuWorld
{
void ChartGalleryWindow::drawMainContent()
{
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 0.0f));

	if (ImGui::BeginChild("MainContentChild", ImVec2(0, 0), false, ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_HorizontalScrollbar)) {
		pollFolderDialog();

		const float scale = Typography::scale();
		const float spacing = ImGui::GetStyle().ItemSpacing.x;
		const float rightEdge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
		auto continueRow = [&](float width) {
			if (ImGui::GetItemRectMax().x + spacing + width <= rightEdge)
				ImGui::SameLine();
		};

		std::string filterFolder = "";
		if (activeTab == 3) filterFolder = "Team Projects";
		else if (activeTab == 4) filterFolder = "Personal";
		else if (activeTab >= 5 && (activeTab - 5) < (int)customFolders.size()) filterFolder = customFolders[activeTab - 5];

		if (activeTab == 0 || activeTab == 1) {
			std::vector<std::shared_ptr<GalleryItem>> recentToDraw = recentItems;
			bool hasMore = (activeTab == 0 && recentToDraw.size() > 4);
			if (hasMore) recentToDraw.resize(4);

			ImGui::Spacing(); 
			{
				Typography::Scope section(Typography::Role::Section);
				ImGui::TextUnformatted(getString("gallery_recent_charts"));
			}
			ImGui::Separator();
			ImGui::Spacing();

			drawGrid(recentToDraw, "RecentGrid", true);

			if (hasMore) {
				const float moreWidth = std::max(100 * scale, ImGui::CalcTextSize(getString("gallery_more")).x + 16 * scale);
				const float moreHeight = ImGui::GetItemRectSize().y;
				continueRow(moreWidth);
				ImGui::BeginGroup();
				ImVec2 pos = ImGui::GetCursorScreenPos();
				ImDrawList* dl = ImGui::GetWindowDrawList();
				dl->AddRectFilled(pos, ImVec2(pos.x + moreWidth, pos.y + moreHeight), IM_COL32(50, 50, 50, 255), 5.0f);
				if (ImGui::InvisibleButton("ShowMoreBtn", ImVec2(moreWidth, moreHeight))) activeTab = 1;
				if (ImGui::IsItemHovered()) dl->AddRectFilled(pos, ImVec2(pos.x + moreWidth, pos.y + moreHeight), IM_COL32(255, 255, 255, 20), 5.0f);
				
				const char* iconTxt = ICON_FA_ARROW_RIGHT;
				const char* moreTxt = getString("gallery_more");
				ImVec2 iconSize = ImGui::CalcTextSize(iconTxt);
				ImVec2 textSize = ImGui::CalcTextSize(moreTxt);
				float centerX = pos.x + (moreWidth / 2.0f);
				dl->AddText(ImVec2(centerX - iconSize.x / 2.0f, pos.y + (moreHeight / 2.0f) - iconSize.y - 3 * scale), IM_COL32(200, 200, 200, 255), iconTxt);
				dl->AddText(ImVec2(centerX - textSize.x / 2.0f, pos.y + (moreHeight / 2.0f) + 3 * scale), IM_COL32(200, 200, 200, 255), moreTxt);
				ImGui::EndGroup();
			}
		}
		
		if (activeTab == 0)
		{
			ImGui::Dummy(ImVec2(0.0f, 20.0f));
			{
				Typography::Scope section(Typography::Role::Section);
				ImGui::TextUnformatted(getString("gallery_all_charts"));
			}
			ImGui::Separator();
			ImGui::Spacing();

			std::string toggleBtnText = isSearchPathsOpen ? (std::string(ICON_FA_CHEVRON_DOWN) + " " + getString("gallery_hide_search_paths")) : (std::string(ICON_FA_CHEVRON_RIGHT) + " " + getString("gallery_show_search_paths"));
			if (ImGui::Button(toggleBtnText.c_str()))
			{
				isSearchPathsOpen = !isSearchPathsOpen;
				saveGalleryData();
			}

			continueRow(ImGui::CalcTextSize(getString("gallery_rescan_paths")).x + 2 * ImGui::GetStyle().FramePadding.x);

			ImVec4 accentColor = ImGui::GetStyle().Colors[ImGuiCol_SliderGrab];
			ImVec4 accentHovered = accentColor; accentHovered.w = 0.8f; 
			ImVec4 accentActive = ImGui::GetStyle().Colors[ImGuiCol_SliderGrabActive]; 

			ImGui::PushStyleColor(ImGuiCol_Button, accentColor);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accentHovered);
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, accentActive);

			if (ImGui::Button(getString("gallery_rescan_paths")))
			{
				saveGalleryData();
				scanSearchPaths();
			}
			ImGui::PopStyleColor(3); 

			const float searchWidth = 220 * scale;
			const float sortModeWidth = 140 * scale;
			const float sortTargetWidth = 130 * scale;
			const float iconWidth = ImGui::CalcTextSize(ICON_FA_SEARCH).x;
			const std::string sortDirectionLabel = std::string(sortAscending ? ICON_FA_SORT_AMOUNT_UP : ICON_FA_SORT_AMOUNT_DOWN) + " " + getString(sortAscending ? "sort_ascending" : "sort_descending");
			const float sortDirectionWidth = ImGui::CalcTextSize(sortDirectionLabel.c_str()).x + 2 * ImGui::GetStyle().FramePadding.x;
			const float totalWidth = searchWidth + sortModeWidth + sortTargetWidth + sortDirectionWidth + 3 * spacing;
			if (ImGui::GetItemRectMax().x + spacing + totalWidth <= rightEdge)
			{
				ImGui::SameLine();
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - totalWidth);
			}

			ImGui::AlignTextToFramePadding();
			ImGui::TextDisabled(ICON_FA_SEARCH);
			ImGui::SameLine();
			ImGui::SetNextItemWidth(searchWidth - iconWidth - spacing);
			ImGui::InputText("##SearchBox", searchQuery, sizeof(searchQuery));

			continueRow(sortModeWidth);
			const char* sortModeOptions[] = {
				getString("gallery_modified"),
				getString("gallery_created"),
				getString("gallery_name_sort"),
				getString("gallery_combo")
			};
			ImGui::SetNextItemWidth(sortModeWidth);
			ImGui::Combo("##SortModeBox", &sortMode, sortModeOptions, 4);

			continueRow(sortTargetWidth);
			const char* nameSortTargetOptions[] = {
				getString("gallery_title"),
				getString("gallery_file"),
				getString("gallery_artist"),
				getString("gallery_author")
			};
			ImGui::BeginDisabled(sortMode != 2);
			ImGuiStyle& style = ImGui::GetStyle();
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x, style.ItemSpacing.y + 4.0f));
			ImGui::SetNextItemWidth(sortTargetWidth);
			ImGui::Combo("##NameSortTargetBox", &nameSortTarget, nameSortTargetOptions, 4);
			ImGui::PopStyleVar();
			ImGui::EndDisabled();

			continueRow(sortDirectionWidth);
			if (ImGui::Button(sortDirectionLabel.c_str(), ImVec2(sortDirectionWidth, 0.0f))) {
				sortAscending = !sortAscending;
			}
			ImGui::Spacing(); 

			if (isSearchPathsOpen) {
				ImGui::Dummy(ImVec2(0.0f, 4.0f));
				ImGui::Indent();

				int pathToDeleteIndex = -1;

				for (int pIdx = 0; pIdx < (int)searchPaths.size(); ++pIdx) {
					ImGui::PushID(pIdx);
					ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
					
					if (ImGui::Button(ICON_FA_TRASH)) {
						pathToDeleteIndex = pIdx; 
					}
					
					ImGui::PopStyleColor();
					ImGui::SameLine();
					ImGui::Text("%s", searchPaths[pIdx].c_str()); 
					ImGui::PopID();
				}

				if (pathToDeleteIndex != -1) {
					searchPaths.erase(searchPaths.begin() + pathToDeleteIndex);
					pathInputError.clear();
					saveGalleryData();
					scanSearchPaths();
				}

				ImGui::Dummy(ImVec2(0.0f, 4.0f));

				ImGui::Text("%s", getString("gallery_add_path"));
				ImGui::SetNextItemWidth(std::min(400 * scale, ImGui::GetContentRegionAvail().x));
				bool addTypedPath = ImGui::InputTextWithHint("##NewPath", getString("gallery_path_input_hint"), newPathBuffer, sizeof(newPathBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
				const std::string browseLabel = std::string(ICON_FA_FOLDER_OPEN) + " " + getString("gallery_browse_folder");
				continueRow(ImGui::CalcTextSize(browseLabel.c_str()).x + 2 * ImGui::GetStyle().FramePadding.x);
				ImGui::BeginDisabled(folderDialogInProgress);
				if (ImGui::Button(browseLabel.c_str()))
					startFolderDialog();
				ImGui::EndDisabled();

				if (folderDialogInProgress) {
					ImGui::SameLine();
					ImGui::TextDisabled("%s", getString("gallery_folder_dialog_open"));
				}

				if (addTypedPath)
				{
					if (addSearchPath(newPathBuffer))
						memset(newPathBuffer, 0, sizeof(newPathBuffer));
				}
				if (!pathInputError.empty()) {
					ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", pathInputError.c_str());
				}
				ImGui::Unindent();
				ImGui::Dummy(ImVec2(0.0f, 8.0f));
			}

			std::vector<std::shared_ptr<GalleryItem>> displayItems;
			std::string query = toLowerAscii(searchQuery);

			for (const auto& item : localItems) {
				if (query.empty()) {
					displayItems.push_back(item);
					continue;
				}
				
				std::string titleLower = toLowerAscii(item->title);
				std::string artistLower = toLowerAscii(item->artist);
				std::string filenameLower = toLowerAscii(item->filename);

				if (titleLower.find(query) != std::string::npos ||
					artistLower.find(query) != std::string::npos ||
					filenameLower.find(query) != std::string::npos) {
					displayItems.push_back(item);
				}
			}

			sortItems(displayItems);

			drawGrid(displayItems, "LocalGrid");
		}

		if (activeTab >= 2)
		{
			const bool favorites = activeTab == 2;
			std::vector<std::shared_ptr<GalleryItem>> items;
			std::unordered_set<std::string> included;
			auto matches = [&](const GalleryChartState& state) {
				return favorites ? state.isFavorite : state.folder == filterFolder;
			};
			for (const auto* source : { &recentItems, &localItems })
			{
				for (const auto& item : *source)
				{
					auto state = galleryStates.find(item->filepath);
					if (state != galleryStates.end() && matches(state->second) && included.insert(item->filepath).second)
						items.push_back(item);
				}
			}

			// Favorites and folder membership outlive Recent, including after a restart.
			for (const auto& [path, state] : galleryStates)
			{
				if (!matches(state) || included.count(path))
					continue;
				auto [entry, inserted] = filedItems.try_emplace(path);
				std::error_code ec;
				if (inserted && findScoreFormat(ScoreSerializeController::toSerializeFormat(path)) &&
				    std::filesystem::is_regular_file(std::filesystem::u8path(path), ec))
					entry->second = queueItem(path, false);
				if (entry->second)
					items.push_back(entry->second);
			}

			std::string title = favorites ? getString("gallery_favorites") : filterFolder;
			if (filterFolder == "Team Projects") title = getString("gallery_team_projects");
			else if (filterFolder == "Personal") title = getString("gallery_personal");
			ImGui::Spacing();
			ImGui::TextUnformatted(title.c_str());
			ImGui::Separator();
			ImGui::Spacing();
			drawGrid(items, favorites ? "FavoritesGrid" : "CustomGrid");
		}
		ImGui::Dummy(ImVec2(0.0f, 24.0f));
	}
	ImGui::EndChild();
	ImGui::PopStyleVar();
}
}
