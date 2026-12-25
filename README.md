**English** / [Japanese](./README.ja.md)

# MikuMikuWorld for UntitledCharts by Monchi

MikuMikuWorld for UntitledCharts by Monchi, also referred to as MMW4UCbyMonchi, is a fork based directly on [MikuMikuWorld for UntitledCharts](https://github.com/UntitledCharts/MikuMikuWorld4UC).

For the full attribution chain and license information, see [NOTICE](./NOTICE) and [LICENSE](./LICENSE).

## Added Features

In addition to the features inherited from MikuMikuWorld for UntitledCharts, this fork includes changes for the MMW4UCbyMonchi workflow.

## Translations

If you want to contribute a translation, please see [the guide](./TRANSLATION.md).

Translation attribution is maintained in [NOTICE](./NOTICE).

## Requirements

- 64-bit Windows 10 or higher.
- [Visual C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe).
- GPU supporting OpenGL 3.3 with latest drivers installed.

Earlier versions of Windows may work but are not tested.

## Download

The latest version can be downloaded from the [releases page](https://github.com/monti114514/MikuMikuWorld4UC-by-Monchi/releases/latest).

## Development builds

Install the Visual Studio 2022 C++ x64 build tools and Windows SDK. Run these commands from the repository root. Visual Studio uses the same output folders for standard builds.

| Command | Output |
|---|---|
| `.\scripts\Build.cmd` | `x64\Release\MikuMikuWorld.exe` |
| `.\scripts\Build.cmd Debug` | `x64\Debug\MikuMikuWorld.exe` |
| `.\scripts\Build.cmd Review` | `x64\ui-review\Release\MikuMikuWorld.exe` |
| `.\scripts\Run-Tests.cmd` | `x64\tests\` |

Use the review build (MSBuild `/p:UIReview=true`) to keep test settings and autosaves separate. Reuse the same build folder and save comparison screenshots as `before.png` and `after.png` in `x64\ui-review\<panel>\`.

Keep disposable tools and logs alongside intermediates under `x64\obj\`. You can remove that folder once builds and tests have stopped. Keep the rest of `x64\` because the editor stores autosaves and settings next to the executable.

## Updates

When the editor finds a new stable release at startup, choose **Update and restart**. The editor prompts you to save unsaved work before closing. Canceling the save also cancels the update. Choose **Later** to check again at the next launch.

Both installed and portable copies keep settings, window layouts, presets, autosaves and the custom skins described below. The updater downloads only packages containing changes, or the full ZIP for releases distributed as a single archive. It replaces only changed files. Back up any other modified images or sounds before updating.

For the first upgrade from a version without automatic updates, close the editor and run the installer in the same folder or extract the new ZIP and copy the contents of the folder containing `MikuMikuWorld.exe` and `MikuMikuWorld.Updater.exe` over your existing installation. Keep the old installation in place. The editor downloads `mmw-update-*.zip` and `mmw-update.json` automatically.

## Note skins

Keep existing custom images in `res/textures/` and sprite layouts in `res/textures/spr/`. If only the original v2.0.0 or v2.0.1 files remain, the editor uses the latest defaults.

1. Copy the PNG you want to change from `res/textures/defaults/` up one level into `res/textures/`. Keep the filename and edit the copy. Supported names are `notes1`, `notes2`, `notes3`, `longNoteLine`, `stage`, `touchLine_eff` and `guideColors`.
2. To change sprite coordinates, also copy the matching `defaults/spr/*.txt` into `res/textures/spr/` and edit the copy.
3. Restart the editor. To restore the defaults, move your custom PNG and TXT files elsewhere and restart.

Updates replace files inside `defaults/`. Avoid editing those files or replacing the entire `res` folder with an old skin pack. If an image or layout fails to load, the editor keeps your file and uses the bundled fallback.

