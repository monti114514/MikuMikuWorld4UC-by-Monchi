[English](./README.md) / **Japanese**

# MikuMikuWorld for UntitledCharts by Monchi

MikuMikuWorld for UntitledCharts by Monchi（MMW4UCbyMonchi）は、[MikuMikuWorld for UntitledCharts](https://github.com/UntitledCharts/MikuMikuWorld4UC) を直接のベースにしたフォークです。

詳しい派生関係とライセンス・帰属情報は [NOTICE](./NOTICE) と [LICENSE](./LICENSE) を参照してください。

## 追加機能

MikuMikuWorld for UntitledCharts から継承した機能に加えて、MMW4UC by Monchi 用の変更が含まれています。

## 翻訳

翻訳に協力したい場合は、[翻訳ガイド](./TRANSLATION.md) を参照してください。

翻訳者の帰属情報は [NOTICE](./NOTICE) にまとめています。

## 必要環境

- 64bit の Windows 10 以降。
- [Visual C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe)。
- OpenGL 3.3 に対応したGPUと最新のドライバー。

古いWindowsでも動作する可能性はありますが、動作確認対象外です。

## ダウンロード

最新版は [releases page](https://github.com/monti114514/MikuMikuWorld4UC-by-Monchi/releases/latest) からダウンロードできます。

## 開発用ビルド

Visual Studio 2022 の C++ x64 ビルドツールと Windows SDK を用意し、プロジェクト直下で実行します。Visual Studio からビルドした場合も通常版の出力先は同じです。

| コマンド | 出力先 |
|---|---|
| `.\scripts\Build.cmd` | `x64\Release\MikuMikuWorld.exe` |
| `.\scripts\Build.cmd Debug` | `x64\Debug\MikuMikuWorld.exe` |
| `.\scripts\Build.cmd Review` | `x64\ui-review\Release\MikuMikuWorld.exe` |
| `.\scripts\Run-Tests.cmd` | `x64\tests\` |

画面確認には検証版（MSBuild の `/p:UIReview=true`）を使うと、通常版と設定・自動保存を分けられます。修正ごとにビルド先を増やさず、比較画像は `x64\ui-review\<画面名>\` の `before.png` と `after.png` を使い回します。

中間ファイルは `x64\obj\` に集約しています。一時的な検証ツールやログもこの下に置きます。ビルドとテストを終了したら、このフォルダは削除できます。実行ファイルの隣には譜面の自動保存や設定があるため、`x64\` 全体は削除しないでください。

## アップデート

起動時に新しい安定版が見つかったら「更新して再起動」を選びます。未保存の譜面がある場合は、保存するか確認してからエディターを閉じます。保存をキャンセルすると更新も中止します。「後で」を選ぶと、次回の起動時に再確認します。

インストーラー版・ZIP版ともに、現在のフォルダにある設定、ウィンドウ配置、プリセット、自動保存データ、下記のカスタムスキンを引き継ぎます。変更のあるパッケージだけを取得し、ZIP単体で配布された場合はZIP全体を取得します。どちらの方式でも内容が変わったファイルだけを置き換えます。ほかの配布画像や音源を変更している場合は、更新前に控えを取ってください。

自動更新に対応していない旧版からは、初回のみ手動で移行してください。エディターを終了し、インストーラーで同じフォルダを指定するか、新版のZIPを展開して `MikuMikuWorld.exe` と `MikuMikuWorld.Updater.exe` が入ったフォルダの中身を現在のフォルダに上書きします。旧版のアンインストールは不要です。`mmw-update-*.zip` と `mmw-update.json` はアプリが使用します。

## ノーツスキン

従来の `res/textures/` に置いた差し替え画像と `res/textures/spr/` の切り出し定義はそのまま使えます。v2.0.0・v2.0.1 の配布時と同じファイルだけが残っている場合は、新しい既定版を表示します。

1. `res/textures/defaults/` から変更したい PNG だけを一つ上の `res/textures/` に同名でコピーし、コピー先を編集します。対象は `notes1`、`notes2`、`notes3`、`longNoteLine`、`stage`、`touchLine_eff`、`guideColors` です。
2. 切り出し位置も変えるときは、対応する `defaults/spr/*.txt` を `res/textures/spr/` にコピーして編集します。
3. アプリを再起動します。既定に戻すには、差し替えた PNG と TXT を別のフォルダへ移して再起動してください。

`defaults/` は更新対象です。直接編集したり、古いスキンの `res` フォルダで丸ごと置き換えたりしないでください。画像や定義が読めないときは、そのファイルを残したまま既定版を使います。

