#include "ChartGalleryWindow.h"
#include "../Typography.h"
#include "../IconsFontAwesome5.h"
#include "../Localization.h"
#include <algorithm>

namespace MikuMikuWorld
{
	void ChartGalleryWindow::drawGrid(std::vector<std::shared_ptr<GalleryItem>>& itemsToDraw, const char* gridId, bool recent)
	{
		if (itemsToDraw.empty()) {
			ImGui::TextDisabled("%s", (std::string("  ") + getString("gallery_no_charts")).c_str());
			return;
		}

		const float line = ImGui::GetTextLineHeight();
		const float scale = Typography::scale();
		const float rowHeight = line + 2 * scale;
		const float padding = 8 * scale;
		const float spacing = 20 * scale;
		const float button = std::max(24 * scale, ImGui::GetFrameHeight());
		const float gap = 10 * scale;
		const float windowVisibleX = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
		const char* labels[] = { getString("gallery_file"), getString("gallery_format"), getString("gallery_title"), getString("gallery_artist"), getString("gallery_author"), getString("gallery_time"), getString("gallery_combo") };
		float labelWidth = 0;
		for (const char* label : labels)
			labelWidth = std::max(labelWidth, ImGui::CalcTextSize(label).x);

		const float rowsHeight = IM_ARRAYSIZE(labels) * rowHeight;
		const float fixedWidth = 2 * padding + labelWidth + 3 * gap;
		const float available = ImGui::GetContentRegionAvail().x;
		const float imageSize = std::clamp(available - fixedWidth - 96 * scale, 64 * scale, rowsHeight);
		const float cardWidth = fixedWidth + imageSize +
		    std::clamp(available - fixedWidth - imageSize, 72 * scale, 128 * scale);
		const float cardHeight = 3 * padding + rowsHeight + button;

		for (int i = 0; i < (int)itemsToDraw.size(); ++i)
		{
			auto& item = itemsToDraw[i];
			if (galleryStates.count(item->filepath)) {
				item->isFavorite = galleryStates[item->filepath].isFavorite;
				item->folder = galleryStates[item->filepath].folder;
			}

			ImGui::PushID(gridId); 
			ImGui::PushID(item->filepath.c_str());

			ImGui::BeginGroup(); 
			ImVec2 cursorPos = ImGui::GetCursorScreenPos();
			ImGui::Dummy(ImVec2(cardWidth, cardHeight));
			if (ImGui::IsItemVisible() && !loadedJacketThisFrame && !item->texture && item->jacketModifiedTime)
			{
				loadedJacketThisFrame = true;
				try
				{
					item->texture = std::make_shared<Texture>(item->jacketPath);
				}
				catch (const std::exception& e)
				{
					item->jacketModifiedTime = 0;
					item->loadError = e.what();
				}
			}
			ImDrawList* drawList = ImGui::GetWindowDrawList();

			drawList->AddRectFilled(cursorPos, ImVec2(cursorPos.x + cardWidth, cursorPos.y + cardHeight), IM_COL32(35, 35, 35, 255), 5.0f);

			ImVec2 imgPos = ImVec2(cursorPos.x + padding, cursorPos.y + padding);
			if (item->texture) {

				ImVec2 uv0 = ImVec2(0.0f, 0.0f);
				ImVec2 uv1 = ImVec2(1.0f, 1.0f);
				float texW = (float)item->texture->getWidth();
				float texH = (float)item->texture->getHeight();
				
				if (texW > texH) {

					float offset = (texW - texH) / 2.0f;
					uv0.x = offset / texW;
					uv1.x = (offset + texH) / texW;
				} else if (texH > texW) {

					float offset = (texH - texW) / 2.0f;
					uv0.y = offset / texH;
					uv1.y = (offset + texW) / texH;
				}
				

				drawList->AddImageRounded((void*)(intptr_t)item->texture->getID(), imgPos, ImVec2(imgPos.x + imageSize, imgPos.y + imageSize), uv0, uv1, IM_COL32(255, 255, 255, 255), 4.0f);

			} else if (defaultIcon) {
				drawList->AddImageRounded((void*)(intptr_t)defaultIcon->getID(), imgPos, ImVec2(imgPos.x + imageSize, imgPos.y + imageSize), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), 4.0f);
			}

			ImVec2 heartBtnPos = ImVec2(imgPos.x + 4 * scale, imgPos.y + 4 * scale);
			drawList->AddRectFilled(heartBtnPos, ImVec2(heartBtnPos.x + button, heartBtnPos.y + button), IM_COL32(0, 0, 0, 120), 4.0f);
			
			ImGui::SetCursorScreenPos(heartBtnPos);
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0.0f));
			ImGui::PushStyleColor(ImGuiCol_Text, item->isFavorite ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 0.7f));
			if (ImGui::Button(ICON_FA_HEART, ImVec2(button, button))) {
				item->isFavorite = !item->isFavorite;
				galleryStates[item->filepath].isFavorite = item->isFavorite;
				saveGalleryData();
			}
			bool favHovered = ImGui::IsItemHovered();
			ImGui::PopStyleColor(2);

			const float textStartX = imgPos.x + imageSize + gap;
			const float textStartY = imgPos.y;
			const float separatorX = textStartX + labelWidth + gap;
			const float valueStartX = separatorX + gap;
			drawList->AddLine(ImVec2(separatorX, textStartY), ImVec2(separatorX, textStartY + rowsHeight), IM_COL32(80, 80, 80, 255));

			std::string values[] = { item->filename, item->extension, item->title, item->artist, item->author, item->lengthStr, std::to_string(item->totalCombo) };
			for (int row = 0; row < IM_ARRAYSIZE(labels); ++row) {
				float rowY = textStartY + row * rowHeight;
				drawList->AddText(ImVec2(textStartX, rowY), IM_COL32(160, 160, 160, 255), labels[row]);
				ImVec2 clipMin(valueStartX, rowY);
				ImVec2 clipMax(cursorPos.x + cardWidth - padding, rowY + rowHeight);
				drawList->PushClipRect(clipMin, clipMax, true);
				drawList->AddText(clipMin, IM_COL32(230, 230, 230, 255), values[row].c_str());
				drawList->PopClipRect();
			}

			float bottomY = imgPos.y + rowsHeight + padding;
			ImVec2 titleBarStart(imgPos.x, bottomY);
			ImVec2 titleBarEnd(imgPos.x + imageSize, bottomY + button);
			drawList->AddRectFilled(titleBarStart, titleBarEnd, IM_COL32(45, 45, 45, 255));

			ImVec2 textSize = ImGui::CalcTextSize(item->title.c_str());
			float textX = titleBarStart.x + (imageSize - textSize.x) * 0.5f;
			if (textX < titleBarStart.x + padding * 0.5f) textX = titleBarStart.x + padding * 0.5f;

			drawList->PushClipRect(titleBarStart, titleBarEnd, true);
			drawList->AddText(ImVec2(textX, bottomY + (button - line) * 0.5f), IM_COL32(255, 255, 255, 255), item->title.c_str());
			drawList->PopClipRect();
			

			std::string displayFolderName = item->folder;
			if (displayFolderName == "Team Projects") displayFolderName = getString("gallery_team_projects");
			else if (displayFolderName == "Personal") displayFolderName = getString("gallery_personal");
			else if (displayFolderName == "-") displayFolderName = getString("gallery_uncategorized");
			
			std::string tagText = std::string(ICON_FA_TAG " ") + displayFolderName;
			ImVec2 tagPos = ImVec2(textStartX, bottomY + (button - line) * 0.5f);

			float trashButtonStartX = cursorPos.x + cardWidth - padding - button;
			ImVec2 clipMin = tagPos;
			ImVec2 clipMax = ImVec2(trashButtonStartX - padding, tagPos.y + rowHeight);

			drawList->PushClipRect(clipMin, clipMax, true);
			drawList->AddText(tagPos, IM_COL32(153, 153, 153, 255), tagText.c_str());
			drawList->PopClipRect();

			ImGui::SetCursorScreenPos(ImVec2(trashButtonStartX, bottomY));
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
			auto requestDelete = [&] {
				itemToDelete = item->filepath;
				openDeletePopup = true;
			};
			if (ImGui::Button(recent ? ICON_FA_TIMES : ICON_FA_TRASH, ImVec2(button, button)))
			{
				if (recent)
				{
					config.removeRecentFile(item->filepath);
					saveGalleryData();
				}
				else
					requestDelete();
			}
			const bool actionHovered = ImGui::IsItemHovered();
			if (actionHovered)
				ImGui::SetTooltip("%s", getString(recent ? "gallery_remove_recent" : "gallery_delete_file"));
			ImGui::PopStyleColor();

			ImGui::EndGroup();

			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 12.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 6.0f));

			if (ImGui::BeginPopupContextItem("ChartContextMenu"))
			{
					if (ImGui::BeginMenu(getString("gallery_move_to_folder")))
					{
					if (ImGui::MenuItem(getString("gallery_uncategorized"), NULL, item->folder == "-")) {
						item->folder = "-";
						galleryStates[item->filepath].folder = "-";
						saveGalleryData();
					}
					
					ImGui::Dummy(ImVec2(0.0f, 2.0f));
					ImGui::Separator();
					ImGui::Dummy(ImVec2(0.0f, 2.0f));

					std::vector<std::string> displayFolders = { "Team Projects", "Personal" };
					for (const auto& f : customFolders) {
						if (f != "Team Projects" && f != "Personal") displayFolders.push_back(f);
					}

					for (const auto& folderName : displayFolders) {

						std::string menuDisplayName = folderName;
						if (folderName == "Team Projects") menuDisplayName = getString("gallery_team_projects");
						else if (folderName == "Personal") menuDisplayName = getString("gallery_personal");
						
						if (ImGui::MenuItem(menuDisplayName.c_str(), NULL, item->folder == folderName)) {
							item->folder = folderName;
							galleryStates[item->filepath].folder = folderName;
							saveGalleryData();
						}
					}
					ImGui::EndMenu();
				}
				if (recent)
				{
					ImGui::Separator();
					if (ImGui::MenuItem(getString("gallery_delete_file")))
						requestDelete();
				}
				ImGui::EndPopup();
			}

			ImGui::PopStyleVar(3); 

			if (ImGui::IsItemHovered())
				drawList->AddRectFilled(cursorPos, ImVec2(cursorPos.x + cardWidth, cursorPos.y + cardHeight), IM_COL32(255, 255, 255, 15), 5.0f);

			if (!item->loadError.empty() && ImGui::IsItemHovered())
				ImGui::SetTooltip("%s\n%s", getString("error_load_score_file"), item->loadError.c_str());

			if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0) && !favHovered && !actionHovered) {
				pendingLoadScore = item->filepath;
			}

			float lastGroupX = ImGui::GetItemRectMax().x;
			float nextGroupX = lastGroupX + spacing + cardWidth;
			if (i + 1 < (int)itemsToDraw.size()) {
				if (nextGroupX <= windowVisibleX) ImGui::SameLine(0, spacing);
				else ImGui::Dummy(ImVec2(0, gap));
			}

		ImGui::PopID();
		ImGui::PopID();
		}
	}
}
