#pragma once
#include "ImGui/imgui.h"
#include <string>

namespace MikuMikuWorld::Typography
{
	enum class Role { Body, Caption, Emphasis, Section, Title, FileIcon, ToolIcon, Count };

	// Rebuild before NewFrame. Never retain a font pointer across a DPI change.
	void build(const std::string& directory, float dpi);
	float scale();
	ImFont* font(Role role);

	class Scope
	{
	public:
		explicit Scope(Role role) { ImGui::PushFont(font(role)); }
		~Scope() { ImGui::PopFont(); }
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;
	};
}
