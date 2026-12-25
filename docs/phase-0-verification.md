# Phase 0 検証記録

2026-12-15 に Windows x64、Visual Studio 2022、MSVC 14.44、Windows SDK 10.0.26100.0 で実施した。対象の本体は v2.0.1（`0918aefe`）。当日の結果をここに残し、修正状況は[改修計画](refactoring-roadmap.md)で追跡する。

## 継続して実行するテスト

C++ の x64 ツールと Windows SDK、プロジェクトの `Depends` を用意する。リポジトリのルートで以下を実行する。通常のコマンドプロンプトでは `vswhere` で Visual Studio を探す。x64 Native Tools 環境も使える。

```powershell
.\scripts\Run-Tests.cmd
```

[実行スクリプト](../scripts/Run-Tests.cmd)はアプリとは別にソースと翻訳リソースをコンパイルする。中間ファイルは `x64\obj\tests`、実行ファイルの出力先と実行場所は `x64\tests`。最適化を有効にし、`assert` も有効にする。失敗時は非ゼロで終了する。同じディレクトリを使うので同時実行は避ける。

| テスト | 対象 | 初回結果 |
|---|---|---|
| [HistoryTests](../tests/HistoryTests.cpp) | Undo/Redo 20往復、戻した後の分岐、音声再読込に関わる差分判定 | 合格 |
| [LocalizationTests](../tests/LocalizationTests.cpp) | 外部 CSV がない場合、空欄・上書き・欠落時の補完、未知キーの参照寿命 | 合格 |
| [PreviewTimingTests](../tests/PreviewTimingTests.cpp) | 停止ガイド、BPM 変化、同時線、曲線の投影誤差 | 合格 |
| [ScoreRoundTripTests](../tests/ScoreRoundTripTests.cpp) | 同一 tick の速度変化と空レイヤー、SUS 互換、開けないネイティブファイル、新たに両形式の基本情報・しおり・速度固定と Monchi 固有のフォルダ・音源編集 | 合格 |

アプリ全体の起動、GPU、ダイアログ、実機再生は対象外。初回のコンパイルでは既存の `APIENTRY` 再定義警告が出た。

改修後の `Run-Tests.cmd` は上記4本に加え、[StorageTests](../tests/StorageTests.cpp) で設定の退避・プリセット・貼り付けを、[AudioTests](../tests/AudioTests.cpp) で音声の読み込み・解放・無音・ミキシング・異常系を検査する。追加の音声ファイルは `x64\tests` で `.\AudioTests.exe sample.ogg sample.flac` のように指定できる。

音源素材と出力先が衝突する検査は常に行う。`Depends\ffmpeg\bin\ffmpeg.exe` がある場合は、テスト用 WAV の変換・置換・再読込も行う。

## データ保護の診断

改修後は次の11件を通常テストに組み込み、全件の合格を必須にした。入力ファイルの指定は不要。失敗の再現にはテスト専用ディレクトリを使う。以下は Phase 0 当時の手順と結果。

```powershell
.\x64\tests\ScoreRoundTripTests.exe --check-io
```

`--check-io` は通常の往復テストに加えて、守りたい条件を個別に検査する。1件でも満たさなければ終了コードは 1。v2.0.1 では **11件中1件合格、10件不合格** を再実行でも確認した。これは下表の **5種類の現象** を形式別に数えた値で、ユーザー環境での発生率は示さない。

| 計画 ID | 操作と期待値 | 観測結果 | 合格数 |
|---|---|---|---|
| IO-01 | 正常な譜面を用意し、始点のノーツがないロングを含むメモリ上の譜面で上書きを試す。例外を通知し、既存ファイルの全バイトが一致する | `.mchmmws`、`.unchmmws` とも例外は発生したが既存内容が変化した | 0 / 2 |
| IO-02 | tick 123456 のしおりを末尾に置き、位置を表す最後の4バイトだけを切り詰めて読む。読み込みに失敗する | 両形式とも成功扱いで tick 0 になった | 0 / 2 |
| IO-05 | 正常に出力できるデータを使い、通常ファイルを親ディレクトリに指定する。出力不能を通知する | SUS・USC・圧縮 LevelData はいずれも例外なしに戻った | 0 / 3 |
| IO-06 | 同じく存在し得ない入力パスを指定する。開けなければ読み込みに失敗する | SUS・圧縮 LevelData は正常に戻った。USC は例外で拒否した | 1 / 3 |
| IO-08 | 開始 tick が 480+i、終了が 960+i のロングを同じレーンに配置する。36本で書けることを確認し、37本目で呼出側が扱えるエラーを返す | 36本は出力成功。37本で `No more channels available` が `const char*` として送出された | 0 / 1 |

- IO-01 は例外発生後の保全性を検査する。通常の UI で同じ参照不整合が生まれる手順や、ディスク容量不足、電源断は再現していない。
- IO-02 で失われたのは合成データのしおり位置。全種類の破損が通るとは限らない。
- IO-05 と IO-06 は各シリアライザの直接呼出。USC は標準の出力一覧では非表示。通常の読込は `ScoreEditor::loadScore` が存在を先に確認するので、読込途中に移動された場合や開けない場合も別途確認する。
- IO-08 はテスト内で例外を捕捉した。アプリが実際に終了するところまでは試していない。
- 修正後は該当の検査を通常テストに移す。成功の条件を緩めて現状の失敗を正解として固定しない。

## 手元の実データでの追加確認

当日の個別検証。共有された原本を読み、別ディレクトリへ出力して10回繰り返した。譜面本体・生成物・個人環境のパスはリポジトリに含めない。

| 対象 | 方法 | 結果 |
|---|---|---|
| YOUNITHM | `.mchmmws` と `.sus` の入力同士、および各形式での再保存前後を比較 | 入力同士と全10回で位置・速度が一致 |
| Testify | `.mchmmws` の再保存と、各回の `PySekaiEngine` による LevelData への変換・逆変換 | 全10回でネイティブの位置・速度が一致。LevelData の速度も一致 |

比較時はノーツの `(tick, layer, lane, width, type)` をソートし、速度変化は各レイヤーの `orderedHiSpeedChanges` 順に `(layer, tick, speed, skips, ease, hideNotes)` を比較した。実行時 ID やファイルのバイト順には依存しない。この比較だけではロングの親子関係、全属性、実機との描画一致は保証できない。

## 更新処理

[UpdaterTests](../tests/UpdaterTests.cs) を現行の [Packages.cs](../MikuMikuWorld/Updater/Packages.cs) と再コンパイルし、保管済みの v2.0.1 配布用データで **163ファイル・11パッケージ** の検査に合格した。更新対象の選別、ZIP 2種類、キャンセル、再起動処理の例外・ファイルロック時の復旧、利用者ファイルの保持を含む。実アプリの起動完了や更新中の電源断は対象外。

現行テストの再実行には、既定スキンを `res/textures/defaults/` に収めた新しい `MikuMikuWorld\` と、それを基に作った `mmw-update.json` および `mmw-update-*.zip` を同じ配布作業ディレクトリに用意する。以下ではその場所を `build` とする。インストール先を変更せず一時領域で検証する。

```powershell
$dist = '.\build'
New-Item -ItemType Directory -Force -Path .\x64\tests | Out-Null
& "$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:exe /platform:x64 '/reference:System.IO.Compression.dll,System.Web.Extensions.dll' /out:x64\tests\UpdaterTests.exe MikuMikuWorld\Updater\Packages.cs MikuMikuWorld\Updater\EditorStartup.cs MikuMikuWorld\Updater\UpdateTransaction.cs tests\UpdaterTests.cs
if ($LASTEXITCODE -ne 0) { throw 'UpdaterTests build failed' }
& .\x64\tests\UpdaterTests.exe $dist
if ($LASTEXITCODE -ne 0) { throw 'UpdaterTests failed' }
```

## 継続検証に必要な追加環境

- 保存先のロック、容量不足、書込・close・置換の各失敗は一時ディレクトリと故障を注入できる I/O 層で検証する。ユーザーの実ファイルは使用しない。
- 自動保存、設定、削除、インストールの検査は使い捨ての配置で行う。アンインストールや更新中断は専用の仮想環境で確認する。
- UI は日本語・英語、表示倍率 100 / 150 / 200 % と小さいウィンドウで確認する。性能は同一のビルド・環境・表示設定で、フレーム時間と処理別の計測値を保存する。
