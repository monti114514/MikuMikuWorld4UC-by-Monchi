#pragma once
#include <string>
#include <vector>

namespace MikuMikuWorld
{
	struct NoteSkinTexture
	{
		std::string image;
		std::string layout;
		std::string defaultImage;
		std::string defaultLayout;
		size_t requiredSprites;
	};

	std::vector<NoteSkinTexture> resolveNoteSkin(const std::string& texturesDir);
}
