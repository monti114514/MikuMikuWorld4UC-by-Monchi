#include "Application.h"
#include "ApplicationConfiguration.h"
#include "ImGui/imgui_impl_glfw.h"
#include "ImGui/imgui_impl_opengl3.h"
#include "../Depends/glad/include/glad/glad.h"
#include "../Depends/GLFW/include/GLFW/glfw3.h"
#include "File.h"
#include "UI.h"
#include "Utilities.h"
#include "Typography.h"
#include <algorithm>
#include "Colors.h"
#include "IO.h"

namespace MikuMikuWorld
{
	ImGuiManager::ImGuiManager() {}

	Result ImGuiManager::initialize(GLFWwindow* window)
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();

		configFilename = Application::getAppDir() + IMGUI_CONFIG_FILENAME;


		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable |
		                  ImGuiConfigFlags_DpiEnableScaleViewports;

		io.ConfigWindowsMoveFromTitleBarOnly = true;
		io.ConfigViewportsNoDefaultParent = false;
		io.ConfigViewportsNoAutoMerge = true;
		io.IniFilename = configFilename.c_str();

		if (!ImGui_ImplGlfw_InitForOpenGL(window, true))
			return Result(ResultStatus::Error, "Failed to initialize ImGui GLFW implementation.");

		if (!ImGui_ImplOpenGL3_Init("#version 150"))
			return Result(ResultStatus::Error, "Failed to initialize ImGui OpenGL implementation.");

		// Keep size metrics independent of theme changes after DPI scaling.
		ImGuiStyle* style = &ImGui::GetStyle();
		style->FramePadding.x = 4;
		style->FramePadding.y = 2;
		style->ItemSpacing.x = 2;
		style->ItemSpacing.y = 4;
		style->WindowPadding.x = 6;
		style->WindowRounding = 8;
		style->WindowBorderSize = 1;
		style->FrameBorderSize = 0;
		style->FrameRounding = 4;
		style->ScrollbarRounding = 6;
		style->ChildRounding = 5;
		style->PopupRounding = 6;
		style->GrabRounding = 4;
		style->TabRounding = 6;
		style->WindowMenuButtonPosition = ImGuiDir_None;
		style->ScrollbarSize = 12;
		style->GrabMinSize = 8;
		baseStyle = *style;

		setBaseTheme(BaseTheme::DARK);
		return Result::Ok();
	}

	void ImGuiManager::setBaseTheme(BaseTheme theme)
	{
		ImVec4* colors = ImGui::GetStyle().Colors;

		if (theme == BaseTheme::LIGHT)
		{
			ImGui::StyleColorsLight();
			colors[ImGuiCol_Text] = ImVec4(0.05f, 0.05f, 0.05f, 1.00f);
			colors[ImGuiCol_WindowBg] = ImVec4(1.0f, 1.0f, 1.0f, 1.00f);
			colors[ImGuiCol_Border] = ImVec4(0.80f, 0.80f, 0.80f, 0.85f);
			colors[ImGuiCol_BorderShadow] = ImVec4(0.80f, 0.80f, 0.80f, 0.35f);
			colors[ImGuiCol_FrameBg] = ImVec4(0.85f, 0.85f, 0.85f, 1.00f);
			colors[ImGuiCol_FrameBgHovered] = ImVec4(0.85f, 0.85f, 0.85f, 0.78f);
			colors[ImGuiCol_FrameBgActive] = ImVec4(0.85f, 0.85f, 0.85f, 0.67f);
			colors[ImGuiCol_TitleBgActive] = ImVec4(0.9f, 0.9f, 0.9f, 1.00f);
			colors[ImGuiCol_MenuBarBg] = ImVec4(0.85f, 0.85f, 0.85f, 1.00f);
			colors[ImGuiCol_CheckMark] = ImVec4(0.69f, 0.69f, 0.69f, 1.00f);
			colors[ImGuiCol_Button] = ImVec4(0.75f, 0.75f, 0.75f, 1.00f);
			colors[ImGuiCol_ButtonHovered] = ImVec4(0.7f, 0.7f, 0.7f, 1.00f);
			colors[ImGuiCol_ButtonActive] = ImVec4(0.66f, 0.84f, 0.95f, 1.00f);
			colors[ImGuiCol_PlotHistogram] = ImVec4(0.66f, 0.84f, 0.95f, 1.00f);
			colors[ImGuiCol_Header] = ImVec4(0.97f, 0.97f, 0.97f, 1.00f);
			colors[ImGuiCol_HeaderHovered] = ImVec4(0.97f, 0.97f, 0.97f, 1.00f);
			colors[ImGuiCol_HeaderActive] = ImVec4(0.97f, 0.97f, 0.97f, 1.00f);
			colors[ImGuiCol_Separator] = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
			colors[ImGuiCol_SeparatorActive] = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
			colors[ImGuiCol_Tab] = ImVec4(0.96f, 0.96f, 0.96f, 1.00f);
			colors[ImGuiCol_TabHovered] = ImVec4(0.99f, 0.48f, 0.88f, 0.80f);
			colors[ImGuiCol_TabActive] = ImVec4(0.16f, 0.44f, 0.75f, 1.00f);
			colors[ImGuiCol_TabUnfocused] = ImVec4(0.80f, 0.80f, 0.80f, 1.00f);
			colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.80f, 0.80f, 0.80f, 1.00f);
			colors[ImGuiCol_ChildBg] = ImVec4(0.9f, 0.9f, 0.9f, 1.00f);
			colors[ImGuiCol_PopupBg] = ImVec4(0.9f, 0.9f, 0.9f, 1.00f);
			colors[ImGuiCol_TitleBg] = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
			colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
			colors[ImGuiCol_ScrollbarBg] = ImVec4(0.9f, 0.9f, 0.9f, 1.00f);
			colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.60f);
			colors[ImGuiCol_TableHeaderBg] = ImVec4(0.9f, 0.9f, 0.9f, 1.00f);
			colors[ImGuiCol_TableRowBg] = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);
			colors[ImGuiCol_TableRowBgAlt] = ImVec4(0.91f, 0.91f, 0.91f, 1.00f);
		}
		else
		{
			ImGui::StyleColorsDark();
			colors[ImGuiCol_WindowBg] = ImVec4(0.196f, 0.196f, 0.196f, 1.00f);
			colors[ImGuiCol_Border] = ImVec4(0.10f, 0.10f, 0.10f, 0.85f);
			colors[ImGuiCol_BorderShadow] = ImVec4(0.10f, 0.10f, 0.10f, 0.35f);
			colors[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
			colors[ImGuiCol_FrameBgHovered] = ImVec4(0.15f, 0.15f, 0.15f, 0.78f);
			colors[ImGuiCol_FrameBgActive] = ImVec4(0.15f, 0.15f, 0.15f, 0.67f);
			colors[ImGuiCol_TitleBgActive] = ImVec4(0.13f, 0.13f, 0.13f, 1.00f);
			colors[ImGuiCol_MenuBarBg] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
			colors[ImGuiCol_CheckMark] = ImVec4(0.69f, 0.69f, 0.69f, 1.00f);
			colors[ImGuiCol_Button] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
			colors[ImGuiCol_ButtonHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
			colors[ImGuiCol_ButtonActive] = ImVec4(0.16f, 0.44f, 0.75f, 1.00f);
			colors[ImGuiCol_PlotHistogram] = ImVec4(0.16f, 0.44f, 0.75f, 1.00f);
			colors[ImGuiCol_Header] = ImVec4(0.17f, 0.17f, 0.17f, 1.00f);
			colors[ImGuiCol_HeaderHovered] = ImVec4(0.17f, 0.17f, 0.17f, 1.00f);
			colors[ImGuiCol_HeaderActive] = ImVec4(0.17f, 0.17f, 0.17f, 1.00f);
			colors[ImGuiCol_Separator] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
			colors[ImGuiCol_SeparatorActive] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
			colors[ImGuiCol_Tab] = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
			colors[ImGuiCol_TabHovered] = ImVec4(0.19f, 0.48f, 0.88f, 0.80f);
			colors[ImGuiCol_TabActive] = ImVec4(0.16f, 0.44f, 0.75f, 1.00f);
			colors[ImGuiCol_TabUnfocused] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
			colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
			colors[ImGuiCol_ChildBg] = ImVec4(0.196f, 0.196f, 0.196f, 1.00f);
			colors[ImGuiCol_PopupBg] = ImVec4(0.196f, 0.196f, 0.196f, 1.00f);
			colors[ImGuiCol_TitleBg] = ImVec4(0.13f, 0.13f, 0.13f, 1.00f);
			colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
			colors[ImGuiCol_ScrollbarBg] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
			colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.60f);
			colors[ImGuiCol_TableHeaderBg] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
			colors[ImGuiCol_TableRowBg] = ImVec4(0.2f, 0.2f, 0.2f, 1.00f);
			colors[ImGuiCol_TableRowBgAlt] = ImVec4(0.21f, 0.21f, 0.21f, 1.00f);
		}

		this->theme = theme;
		applyAccentColor(config.accentColor);
	}

	void ImGuiManager::shutdown()
	{
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
	}

	void ImGuiManager::begin(GLFWwindow* window)
	{
		// Use the monitor containing the editor, including when it moves between displays.
		float scale = 1.0f;
		glfwGetWindowContentScale(window, &scale, nullptr);
		if (scale <= 0) scale = 1.0f;
		auto& io = ImGui::GetIO();
		const bool rebuild = styleScale != scale;
		if (rebuild)
		{
			ImGui_ImplOpenGL3_DestroyFontsTexture();
			Typography::build(Application::getAppDir() + "res/fonts/", scale);

			// Scale from the original metrics, avoiding cumulative rounding on monitor changes.
			auto& style = ImGui::GetStyle();
			auto scaled = baseStyle;
			scaled.ScaleAllSizes(scale);
			std::copy_n(style.Colors, ImGuiCol_COUNT, scaled.Colors);
			style = scaled;
			styleScale = scale;
			UI::updateBtnSizesDpiScaling(scale);
		}

		// The backend uploads the first texture when creating its device objects.
		ImGui_ImplOpenGL3_NewFrame();
		if (rebuild)
		{
			if (!io.Fonts->TexID) ImGui_ImplOpenGL3_CreateFontsTexture();
			io.Fonts->ClearTexData();
		}
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
		ImGui::GetMainViewport()->DpiScale = scale;
	}

	void ImGuiManager::draw(GLFWwindow* window)
	{
		// ImGui emits the dim layer during Render, after popup style scopes have ended.
		ImGui::EndFrame(); // Balance the frame's implicit window before pushing a render-only color.
		auto* modal = ImGui::GetTopMostPopupModal();
		const bool settingsOpen = modal && modal->ID == ImHashStr("###settings");
		if (settingsOpen) ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4{0, 0, 0, 0.7f});
		ImGui::Render();
		if (settingsOpen) ImGui::PopStyleColor();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
		{
			GLFWwindow* backupCurrentContext = glfwGetCurrentContext();
			ImGui::UpdatePlatformWindows();
			ImGui::RenderPlatformWindowsDefault();
			glfwMakeContextCurrent(window);
		}
	}

	void ImGuiManager::initializeLayout()
	{
		ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
		                               ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
		                               ImGuiWindowFlags_NoMove |
		                               ImGuiWindowFlags_NoBringToFrontOnFocus |
		                               ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;

		ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImVec2 viewportOffset{ 0, UI::toolbarBtnSize.y + ImGui::GetStyle().WindowPadding.y + 5 };
		ImGui::SetNextWindowPos(viewport->WorkPos + viewportOffset);
		ImGui::SetNextWindowSize(viewport->WorkSize - viewportOffset);
		ImGui::SetNextWindowViewport(viewport->ID);

		const bool light = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg).x > 0.5f;
		const ImU32 gutter = light ? IM_COL32(216,216,216,255) : IM_COL32(28,28,28,255);
		const ImU32 header = light ? IM_COL32(242,242,242,255) : IM_COL32(32,32,32,255);
		const float scale = Typography::scale();
		const float inset = 4*scale;
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(inset, inset));
		ImGui::Begin("InvisibleWindow", nullptr,
		             windowFlags); // This is basically the background window that contains all the
		                           // dockable windows
		ImGui::PopStyleVar(3);

		const auto bounds = ImGui::GetCurrentWindow()->Rect();
		ImGui::GetWindowDrawList()->AddRectFilled(bounds.Min, bounds.Max, gutter);
		const ImGuiID dockSpaceId = ImGui::GetID("InvisibleWindowDockSpace");
		if (config.resetWorkspaceRequested || !ImGui::DockBuilderGetNode(dockSpaceId))
		{
			config.resetWorkspaceRequested = false;
			const ImVec2 size = ImGui::GetContentRegionAvail();
			const float width = size.x / Typography::scale();
			ImGui::DockBuilderRemoveNode(dockSpaceId);
			ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(dockSpaceId, size);

			// Keep the drawing tools beside the timeline and their defaults under the preview.
			ImGuiID timeline = dockSpaceId;
			ImGuiID preview = ImGui::DockBuilderSplitNode(timeline, ImGuiDir_Right,
			                                               width >= 1200 ? 0.48f : 0.45f, nullptr, &timeline);
			ImGuiID placement = ImGui::DockBuilderSplitNode(preview, ImGuiDir_Down, 0.52f, nullptr, &preview);
			ImGuiID chart = width >= 900
			    ? ImGui::DockBuilderSplitNode(placement, ImGuiDir_Right, 0.52f, nullptr, &placement)
			    : placement;
			const ImGuiID notes = ImGui::DockBuilderSplitNode(placement, ImGuiDir_Down, 0.50f, nullptr, &placement);
			if (width < 900) chart = notes;
			ImGuiID layers = notes, bookmarks = notes;
			ImGuiID pins = chart;
			if (width >= 1200)
			{
				layers = ImGui::DockBuilderSplitNode(timeline, ImGuiDir_Left, 0.25f, nullptr, &timeline);
				bookmarks = ImGui::DockBuilderSplitNode(layers, ImGuiDir_Down, 0.40f, nullptr, &layers);
				if (size.y >= 1040*scale)
					pins = ImGui::DockBuilderSplitNode(chart, ImGuiDir_Down, 0.26f, nullptr, &chart);
			}
			timeline = ToolPalette::dockBeside(timeline);
			ImGui::DockBuilderDockWindow("###notes_timeline", timeline);
			ImGui::DockBuilderDockWindow("###score_preview", preview);
			ImGui::DockBuilderDockWindow("###note_properties", notes);
			ImGui::DockBuilderDockWindow("###chart_properties", chart);
			ImGui::DockBuilderDockWindow("###quick_settings", placement);
			ImGui::DockBuilderDockWindow("###pinned_settings", pins);
			ImGui::DockBuilderDockWindow("###layers", layers);
			ImGui::DockBuilderDockWindow("###waypoints", bookmarks);
			ImGui::DockBuilderDockWindow("###presets", bookmarks);
			ImGui::DockBuilderFinish(dockSpaceId);
		}
		else if (ImGui::GetFrameCount() == 1 && !ImGui::FindWindowSettingsByID(ImHashStr("###pinned_settings")))
		{
			// Only migrate the old inspector. Don't rebuild the user's other docks.
			const auto* previous = ImGui::FindWindowSettingsByID(ImHashStr("###quick_settings"));
			auto* node = previous && previous->DockId ? ImGui::DockBuilderGetNode(previous->DockId) : nullptr;
			if (node && node->IsLeafNode())
			{
				ImGuiID pins = node->ID;
				if (!node->IsCentralNode() && node->SizeRef.y >= 280*Typography::scale())
				{
					ImGuiID placement;
					pins = ImGui::DockBuilderSplitNode(node->ID, ImGuiDir_Down, 0.40f, nullptr, &placement);
					ImGui::DockBuilderDockWindow("###quick_settings", placement);
				}
				ImGui::DockBuilderDockWindow("###pinned_settings", pins);
				ImGui::DockBuilderFinish(dockSpaceId);
			}
		}

		if (ImGui::GetFrameCount() == 1 && !ImGui::FindWindowSettingsByID(ImHashStr(ToolPalette::windowId)))
		{
			// Split just the existing timeline leaf. The dock builder transfers its
			// tabs and saved references, including windows that haven't opened yet.
			const auto* saved = ImGui::FindWindowSettingsByID(ImHashStr("###notes_timeline"));
			auto* node = saved && saved->DockId ? ImGui::DockBuilderGetNode(saved->DockId) : nullptr;
			if (!node || !node->IsLeafNode() || ImGui::DockNodeGetRootNode(node)->ID != dockSpaceId)
				node = ImGui::DockBuilderGetCentralNode(dockSpaceId);
			if (node && node->IsLeafNode())
			{
				ToolPalette::dockBeside(node->ID);
				ImGui::DockBuilderFinish(dockSpaceId);
			}
		}

		// Older layouts may have a hidden title. Restore it before retiring the menu.
		if (ImGui::GetFrameCount() == 1)
			for (const auto& entry : ImGui::GetCurrentContext()->DockContext.Nodes.Data)
				if (auto* node = static_cast<ImGuiDockNode*>(entry.val_p))
					node->SetLocalFlags(node->LocalFlags & ~(ImGuiDockNodeFlags_HiddenTabBar | ImGuiDockNodeFlags_AutoHideTabBar));

		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, ImGui::GetStyle().TabRounding);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, gutter);
		ImGui::PushStyleColor(ImGuiCol_Separator, gutter);
		ImGui::PushStyleColor(ImGuiCol_TitleBg, header);
		ImGui::PushStyleColor(ImGuiCol_TitleBgActive, header);
		// The full-width rule inherits the focused or inactive tab color.
		ImGui::DockSpace(dockSpaceId, ImVec2(), ImGuiDockNodeFlags_PassthruCentralNode);
		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar();
		ImGui::End();
	}

	void ImGuiManager::applyAccentColor(int colIndex)
	{
		ImVec4* colors = ImGui::GetStyle().Colors;
		const ImVec4 color = UI::accentColors[colIndex];
		const ImVec4 darkColor = generateDarkColor(color);
		const ImVec4 lightColor = generateHighlightColor(color);

		colors[ImGuiCol_SliderGrab] = color;
		colors[ImGuiCol_SliderGrabActive] = darkColor;
		colors[ImGuiCol_ButtonActive] = darkColor;
		colors[ImGuiCol_SeparatorHovered] = lightColor;
		colors[ImGuiCol_TabHovered] = color;
		colors[ImGuiCol_TabActive] = color;
		colors[ImGuiCol_CheckMark] = color;
		colors[ImGuiCol_PlotHistogram] = color;
		colors[ImGuiCol_PlotHistogramHovered] = darkColor;

		accentColor = colIndex;
	}
}
