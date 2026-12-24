#pragma once
#include "Inspector.h"

namespace MikuMikuWorld::NoteUI
{
	// Layered over Inspector::Style only while submitting the note dock.
	struct Window
	{
		bool visible;
		explicit Window(const Inspector::Style& style);
		~Window();
		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;
	};

	class Field
	{
		float offset;
		Inspector::Layout::Row row;
	public:
		float width;
		explicit Field(const char* key);
		~Field();
		Field(const Field&) = delete;
		Field& operator=(const Field&) = delete;
	};

	bool flick(FlickType& value, bool mixed);
	bool combo(const char* key, int& value, bool mixed, int count, const std::function<const char*(int)>& label);

	template<class T, size_t N>
	bool select(const char* key, T& value, const char* const (&items)[N], bool mixed = false, int count = N)
	{
		if (Inspector::choiceArt<T>() != Inspector::ChoiceArt::Text &&
		    ImGui::GetContentRegionAvail().x >= 128 * Inspector::unit())
			return Inspector::select(key, value, items, mixed, 0, count);

		int index = static_cast<int>(value);
		if (!combo(key, index, mixed, count, [&](int i) { return getString(items[i]); })) return false;
		value = static_cast<T>(index);
		return true;
	}
}
