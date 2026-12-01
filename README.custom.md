# Moonlight Qt Custom

Sunshine Customと連携するMoonlight Qtの独自版です。Windowsで動作検証しており、Mac版の開発開始手順を [Mac開発引き継ぎ](docs/custom/mac-development.md) にまとめています。Macでのコンパイル・実接続・テキスト同期は未確認です。

| 項目 | 設定 |
| --- | --- |
| 本流 | [moonlight-stream/moonlight-qt](https://github.com/moonlight-stream/moonlight-qt)（`upstream`） |
| 独自フォーク | [usm916/moonlight-qt](https://github.com/usm916/moonlight-qt)（`origin`） |
| 統合ブランチ | `custom/main` |
| 本流追跡ブランチ | ローカル`master` → `upstream/master` |
| 初期ベース | `a57e947d7185fd01384f6973df4df59ae2968d01` |
| ホスト | [usm916/Sunshine](https://github.com/usm916/Sunshine/tree/custom/main) |
| 共通ライブラリ | [usm916/moonlight-common-c](https://github.com/usm916/moonlight-common-c/tree/custom/main) |

既存フォークの`master`は`9cb4105aecbd4df7be09ec03da531720d8fd1f86`で、本流から509コミット遅れ、独自コミットはありませんでした。古い`master`は保持し、新しい開発は`custom/main`で行います。GitHubの既定ブランチは古い`master`のままです。

## Windowsカスタム版の公開状況（2026-12-01）

最新のWindows追加機能はこの`codex/host-folders`にまとめた。[Sunshine／Moonlightの共有状況と検証範囲](docs/custom/windows-custom-status-20261201.md)を入口にする。ホスト側の公開先は[SunshineのWindowsクロップ座標ブランチ](https://github.com/usm916/Sunshine/tree/codex/windows-viewport-pointer-20261201)。PCフォルダ・別プロセス・ローカルカーソルの追加は含むが、Sunshineの新しい`viewportPointer`拡張へのMoonlight Qt対応は未実装。`master`／`custom/main`の古い資料と現在の追加機能を区別する。

## 現在の状態

`feature/clipboard-text`にWindows向けテキスト同期を実装しました。既定OFFで、対応ホストの許可方向に従います。画像・ファイル転送は対象外です。Windows Releaseビルドと通信・状態管理テストは成功しました。別端末間の配信を通した往復と他OSは未検証です。

共通ライブラリはホストと同じ固定コミットを使います。そのコミットには[通信仕様](moonlight-common-c/moonlight-common-c/docs/custom/clipboard-v1.md)があり、通信に関する決定はこの文書へ集約します。依存バージョンは[compatibility.json](docs/custom/compatibility.json)に記録します。

Sunshine側の`scripts/check-custom-pair.ps1`でホスト・クライアントの固定コミット、submoduleの取得元とチェックアウト、通常配信のソース基準を検査できます。この検査はネイティブビルドやコピー動作の成功を保証しません。

## 作業フォルダ

```text
D:\data\code\sunshineCustom       # Windowsホスト
D:\data\code\moonlightCustom      # Qtクライアント
D:\data\code\moonlightCommonCustom # 共通通信ライブラリ
```

各フォルダは独立したGitリポジトリです。共通ライブラリの開発用フォルダを直接参照するのではなく、ホスト・クライアントのsubmoduleに取得可能なコミットを固定します。

## 独自変更と本流更新

機能は`custom/main`から`feature/clipboard-text`などのブランチを作って実装し、検証後にmergeします。

本流更新は作業ツリーを空にしてから、各コマンドの成功を確認しながら実行します。

```powershell
git fetch upstream --tags
git switch master
git merge --ff-only upstream/master
git switch custom/main
git switch -c integration/upstream-YYYYMMDD
git merge --no-ff upstream/master
git submodule sync --recursive
git submodule update --init --recursive
# 共有ライブラリの固定値をホスト側と揃え、ビルド・接続・互換性を確認
git switch custom/main
git merge --ff-only integration/upstream-YYYYMMDD
git push origin custom/main
```

`YYYYMMDD`は実施日へ置き換えます。共通ライブラリを本流の参照値に戻す変更が入った場合は、採用する固定値を両側で評価して更新します。公開済みの統合ブランチをrebaseしません。

## Windowsビルドと検証

本流の[README](README.md#building)に従ってQt MSVC版、Visual Studio、依存ライブラリを準備します。SunshineのMSYS2ビルド環境とは別です。

Windows x64でVisual Studio 2022 Build Tools 17.14.13、Qt 6.11.1 MSVC2022、jom 1.1.4、上流のWindows依存パッケージv19を使用してReleaseビルドを確認しました。Qt SDKは`D:\data\tools\Qt`です。

初回は`git submodule update --init --recursive`と本流の`setup-deps.ps1`を使って依存関係を準備します。ビルド手順やバージョン要件は本流の更新に合わせて確認します。

通常配信・切断再接続を基準にし、同期実装後はOFF/ON、未対応ホスト、Unicode、上限超過、反射ループ、クリップボード占有を検証します。他OSは実機確認後に対応状況を更新します。

## カスタム版のビルドと利用

Sunshine側の`scripts/custom/install-qt.py`で公式のQt SDKを取得できます（Pythonの`py7zr`が必要）。上流の`setup-deps.ps1`でWindows依存パッケージを準備してから実行します。

```powershell
& .\scripts\build-custom.ps1 -QtRoot 'D:\data\tools\Qt' -Jobs 4
```

共通プロトコルとクライアントのライフサイクルテストもこのコマンドで実行します。成功時は`build/deploy-custom-x64-release/Moonlight.exe`と必要なDLLを配置します。フォルダ全体がポータブル版です。

設定画面の`Sync text clipboard`を有効にし、カスタムSunshineへ接続します。ホスト→クライアントを許可すると接続時のホストのテキストも同期されます。UTF-8で32,755バイトまで、空の内容は同期しません。詳細は共通仕様を参照してください。


## Windows配布物のランタイム修正（2026-10-17）

初期の `Moonlight-custom-ce35564e-windows-x64.zip` は、Visual C++ランタイム14.16.27052.0を同梱し、接続開始時に `msvcp140.dll` 内でアクセス違反（0xc0000005、オフセット0x192a0）を起こしました。修正はアプリと同じフォルダーのランタイム10ファイルを、Microsoft署名が有効な14.44.35211.0に更新するものです。システム全体のDLLは変更しません。

修正済みの `Moonlight-custom-ce35564e-runtime-fixed-windows-x64.zip` を使用してください。元のZIP名も修正版へ更新しています。この修正ではMoonlight.exeを変更せず、既存の設定・ペアリングを保持します。変更前のDLLとZIPは `build/runtime-backup-20261017-223942` に保存しました。

Windows上でカスタムSunshineへ1920×1080・60fps要求・HEVC・ウィンドウモードで25秒接続し、映像の最初のパケット受信・クライアント継続・新規クラッシュダンプ0件・通常終了を確認しました。これは長時間安定性や別PC間のクリップボード往復の検証ではありません。配布スクリプト `scripts/build-custom.ps1` は、すでに再配布ランタイムの版を比較して最新のものを選択します。

## PCフォルダ

`codex/host-folders`ではPC一覧を通常のフォルダで整理できます。ツールバーのフォルダボタンで作成し、フォルダを選択して開き、戻るボタン・Escape・Backで親へ戻ります。フォルダの右クリックメニューで名前変更・削除、PCの右クリックメニューの`Move to Folder…`で移動先を選びます。フォルダ削除時はPCと子フォルダを親へ戻し、接続先とPIN登録を保持します。

所属はPCのUUIDで識別して既存QSettings内の`hostFolders/v1`へ保存します。フォルダ操作では既存ホスト情報・証明書・秘密鍵を変更しません。ビルドスクリプトはフォルダモデルと実際のQML操作のQtTestもDebugで実行します。操作・配布の更新方法と確認範囲は[PCフォルダ](docs/custom/host-folders.md)を参照してください。

## リモートデスクトップ用のローカルカーソル

「ゲームではなくリモートデスクトップにマウスを最適化」をONにして接続すると、ローカルカーソルを初めから表示します。OFFのゲーム用マウスモードは従来どおり非表示で開始します。接続中は`Ctrl+Alt+Shift+C`で表示・非表示を切り替えられ、再接続時は選択したマウスモードの既定状態から開始します。設定やPIN登録の保存形式は変更しません。

`tests/custom/cursor.pro`は本番のSDL入力・キーボード処理を使い、初期表示、ホットキー切替、入力の再取得、再接続をDebugで検証します。テスト用のホスト・設定・マッピング依存を分離し、実ホストへキー送信や接続を行いません。

## 別ウィンドウで接続

PCの右クリックメニューの`Open in New Window`で、そのPCのアプリ一覧を独立したプロセスで開きます。アプリの右クリックの`Launch in New Window`／`Resume in New Window`で直接配信を開始できます。元の一覧を残したまま複数の接続を開け、親を閉じても子の接続は継続します。

接続先・証明書・秘密鍵・PIN登録・フォルダ構成は既存設定から一時コピーします。子ウィンドウの設定・フォルダ変更はそのウィンドウ限りで、普段の設定へ書き戻しません。子はウィンドウ表示で開始し、ホストアプリの終了、背景ゲームパッド入力、システムキー取得、クリップボード同期、Discord表示を初期OFFにします。必要な項目は子の設定画面から変更できます。通常終了時に一時設定とキャッシュを削除します。強制終了・クラッシュ時は一時ファイルが残る場合があります。

別プロセスであるため再ペアリングは不要ですが、同じSunshineへ接続した際のモニター・マウス・操作権限はホスト側で共有されます。複数起動によって個別のデスクトップや入力権限が作られることはありません。macOSでの実動作は未確認です。

`tests/custom/instances.pro`は本番ランチャーで実際の子プロセスを起動し、同時起動、設定・ペアリング情報の継承、設定分離、親終了後の継続、引数の保持、一時設定の削除をDebugで検証します。QMLメニューの操作とエラー表示は既存フォルダUIテストでも検証します。

## PC別の解像度とDesktop（2026-12-01）

Mac側から受け取ったPC一覧パッチを取り込み、一覧を1台1行へ変更した。各行のResolutionでプリセット／Customを設定し、Desktopボタンで登録済みのデスクトップへ接続する。フォルダと別ウィンドウ接続は維持し、PC別の上書きは解像度だけを対象とする。操作・適用・検証範囲は[Windows PC一覧](docs/custom/windows-pc-list.md)を参照。

## Mac版への更新一式の共有（2026-12-01）

GitHubの `codex/macos-client-sync-20261201` にWindowsで統合したフォルダ・PC行表示・PC別解像度・Desktop・別プロセス・カーソル設定を共有する。[取得・既存Mac設定の維持・ビルド・実機確認](docs/custom/mac-client-update-20261201.md)を参照。`bash scripts/build-custom-macos.sh` でDebug回帰検査とuniversalアプリZIPを作る。既存のGitHub Actions `Build` のMacジョブでも今回の回帰検査を実行し、DMGを配布する。Mac実機の配信確認と新しいクロップ座標拡張へのクライアント対応は未完了。
