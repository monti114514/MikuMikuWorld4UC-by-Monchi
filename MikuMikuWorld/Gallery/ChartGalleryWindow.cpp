#include "ChartGalleryWindow.h"
#include "../Typography.h"
#include "../Application.h"
#include "../File.h"
#include "../UI.h"
#include "../Localization.h"
#include <algorithm>

namespace MikuMikuWorld
{
	void ChartGalleryWindow::update(const std::string& workingFile)
	{
		if (!open)
		{
			if (scanIterator != std::filesystem::recursive_directory_iterator{})
			{
				scanIterator = {};
				hasAutoScanned = false;
			}
			refreshOnOpen = true;
			return;
		}
	
		if (!recentLoaded) {
			loadGalleryData();
			std::string iconPath = Application::getAppDir() + "res\\textures\\gallery\\placeholder.png";
			if (IO::File::exists(iconPath)) defaultIcon = std::make_unique<Texture>(iconPath);
			std::string appIconPath = Application::getAppDir() + "res\\mmw_icon.png";
			if (IO::File::exists(appIconPath)) {
				appIcon = std::make_unique<Texture>(appIconPath);
			}
			recentLoaded = true;
		}
		loadedJacketThisFrame = false;
		refreshRecentItems(config.recentFiles);
	
		if (!hasAutoScanned && !searchPaths.empty()) {
			scanSearchPaths();
		}
		advanceLoading();
	
		ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport->WorkPos);
		ImGui::SetNextWindowSize(viewport->WorkSize);
		ImGui::SetNextWindowViewport(viewport->ID);
	
		if (ImGui::Begin("GalleryScreen", &open, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove))
		{
			if (openDeletePopup) { ImGui::OpenPopup(MODAL_TITLE("gallery_delete_file")); openDeletePopup = false; }
			
			if (ImGui::BeginTable("GalleryLayout", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
				const float scale = Typography::scale();
				const float buttonWidth = ImGui::CalcTextSize(getString("gallery_create_new_chart")).x + 112 * scale;
				const float returnWidth = ImGui::CalcTextSize(getString("gallery_return_to_editor")).x + 76 * scale;
				const float sidebarWidth = std::max({ 200 * scale, buttonWidth, returnWidth });
				ImGui::TableSetupColumn("Sidebar", ImGuiTableColumnFlags_WidthFixed,
				                        std::min(sidebarWidth, viewport->WorkSize.x * 0.38f));
				ImGui::TableSetupColumn("Main", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableNextRow();
	
				ImGui::TableSetColumnIndex(0);
				drawSidebar();
	
				ImGui::TableSetColumnIndex(1);
				drawMainContent();
	
				ImGui::EndTable();
			}
	
			drawDeletePopup(workingFile);
		}
		ImGui::End();
	}
}
