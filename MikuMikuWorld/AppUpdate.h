#pragma once
#include <string>

namespace MikuMikuWorld::AppUpdate
{
	struct Release
	{
		std::string tag;
		std::string asset;
		std::string sha256;
	};

	Release check();
	void finish();
	bool launch(const Release& release, bool japanese);
	bool recoverPending();
	void openReleases();
}
