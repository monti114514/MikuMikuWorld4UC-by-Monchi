#include "ChartGalleryWindow.h"
#include "../Application.h"
#include "../Constants.h"
#include "../IO.h"
namespace MikuMikuWorld
{
	void ChartGalleryWindow::loadGalleryData()
	{
		galleryStates = config.gallery.charts;
		customFolders = config.gallery.folders;
		searchPaths = config.gallery.searchPaths;
		isSearchPathsOpen = config.gallery.isSearchPathsOpen;
	}

	void ChartGalleryWindow::saveGalleryData()
	{
		config.gallery.charts = galleryStates;
		config.gallery.folders = customFolders;
		config.gallery.searchPaths = searchPaths;
		config.gallery.isSearchPathsOpen = isSearchPathsOpen;
		try
		{
			config.write(Application::getAppDir() + APP_CONFIG_FILENAME);
		}
		catch (const std::exception& e)
		{
			IO::messageBox(APP_NAME, std::string("Cannot save settings.\n") + e.what(),
			               IO::MessageBoxButtons::Ok, IO::MessageBoxIcon::Error);
		}
	}
}
