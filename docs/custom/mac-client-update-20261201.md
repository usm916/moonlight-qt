# Windows更新一式をMac版へ取り込む（2026-12-01）

取得先は [usm916/moonlight-qt の codex/macos-client-sync-20261201](https://github.com/usm916/moonlight-qt/tree/codex/macos-client-sync-20261201)。Windowsで統合・検証したソース全体を含むMac向け作業開始ブランチ。差分パッチだけをもう一度適用する必要はない。GitHubの既定ブランチ `master` と統合用 `custom/main` はこの共有では変更しない。

## Mac統合版

Windowsの `88e5399e` を基点に、Mac統合版 `codex/macos-client-integrated-20261201` を作成した。Macの現行Sunshineと共通の `15a7373a75e29e1a5dd970b01b9d892466eaedcb` を固定し、Clipboard v1を引き継ぐ。Windowsで検証した時点の固定値は `ae67fe009386d536569fecc34ba156d581309b54`。

`scripts/build-custom-macos.sh` で、インストール済みのQt SDKに合わせて配布アーキテクチャを決める。Homebrew Qt 6.12.0を使ったApple Silicon用の出力は `cmake-build-macos-custom-release/distribution/Moonlight-custom-macos-arm64.zip`。対象はmacOS 26以降。universal対応のQt SDKと依存ライブラリがある環境ではuniversal ZIPを作成する。ZIPはMoonlight.appのみを含み、従来と同じバンドルIDとQSettingsの識別子を使う。

macOS 26.7.3のApple SiliconでQtTest 41件、解像度のDebug検査、Clipboardの共通C・ライフサイクル検査、署名と同梱ライブラリの検査が通った。 Macでは別プロセスの一時INIの配置に組織ドメインを使う。これにより、登録PC・ペアリング証明書・クライアント識別子を子プロセスへ引き継げる。実機での検証項目は下の手順を参照。

## 含まれる更新

- PCフォルダの作成・名前変更・削除、PC移動、階層移動と最後のフォルダの復元、無彩色アイコン。
- PCを1台1行で表示。PC別解像度（1512×1550を含むプリセット、縦横256〜8192のカスタム入力）、全体設定へ戻す操作、Desktopへの直接接続。
- フォルダ内でもPCのUUIDで対象を解決し、元のホスト登録・PIN情報・全体設定を保持。
- 別プロセスでPC一覧・配信を開く機能。子は設定・ペアリングの一時コピーを使い、親へ設定を書き戻さない。PC別解像度も子へ渡す。
- リモートデスクトップ向け入力時のローカルカーソル初期表示。Ctrl+Alt+Shift+Cで切り替え。
- 既存の任意テキストClipboard同期と、共通Cの固定コミットを維持。

Macから渡された `moonlight-qt-pc-list-windows.patch` をWindowsの `e606e0a8` 上へ統合した。3ファイルの競合は行表示・解像度・Desktopを優先し、既存フォルダ・UUID参照・別プロセスを接続した。元パッチのSHA-256は `d58c21a4c0371f4a91bab299a6e23a72ce6e8f1a21413be9d692accf30b2e68c`。詳細は [PC一覧](windows-pc-list.md)、[フォルダ・別プロセス](host-folders.md)。

## GitHubからの取得

初めて取得する場合：

```sh
git clone --branch codex/macos-client-sync-20261201 --recurse-submodules \
  https://github.com/usm916/moonlight-qt.git moonlightCustom
cd moonlightCustom
```

すでにMacに作業コピーがある場合は、最初に `git status --short` で手元の変更を確認する。未コミットのMac独自変更があれば別ブランチに記録してから切り替える。設定・証明書・ビルド出力はコミットしない。

```sh
git fetch origin
git switch -c codex/macos-client-local origin/codex/macos-client-sync-20261201
git submodule sync --recursive
git submodule update --init --recursive
```

既存のMac独自変更が別コミットにある場合は、この作業ブランチへ必要なコミットをcherry-pickする。元パッチは取り込み済みなので二重適用しない。`git reset --hard` で手元の変更を消さない。

Windows側の取得元では共通Cを `ae67fe009386d536569fecc34ba156d581309b54` に固定している。Mac統合版の固定値は上記を参照。`git submodule update --remote` は使わない。

## Macでのビルドと検査

Xcode 15以降の初期設定とQt 6.11以降のmacOS SDKを用意し、QtのbinをPATHへ追加する。Intel/Apple Silicon双方を含む配布にはuniversal対応のQt SDKを使う。WindowsのMSVCやSunshineのMSYS2を使わない。

```sh
# Qt SDKの実際の場所へ変更する
export PATH="$HOME/Qt/6.11.2/macos/bin:$PATH"
JOBS=4 bash scripts/build-custom-macos.sh
```

スクリプトは取得済みsubmoduleの固定値を確認し、未配置なら上流v19のMac依存を取得する。共通C Clipboard、DebugのClipboardライフサイクル、フォルダ・実QML一覧、カーソル、別プロセス、PC別解像度保存を検査してから選択したアーキテクチャのアプリを作る。テストだけの場合は `bash scripts/build-custom-macos.sh --tests-only`。

- アプリ: `cmake-build-macos-custom-release/app-build/app/Moonlight.app`
- 配布ZIP: `cmake-build-macos-custom-release/distribution/Moonlight-custom-macos-universal.zip`
- コミット・Qt版・ハッシュ: 同じ `distribution` 内の `build-info.txt`、`SHA256SUMS`
- テスト記録: `cmake-build-macos-custom-release/test-results/`

生成アプリはローカルテスト用のad-hoc署名で、Apple Developer ID署名・公証は行わない。初回起動時にmacOSの許可操作が必要になる場合がある。

## GitHub上で作る場合

[既存のBuildワークフロー](https://github.com/usm916/moonlight-qt/actions/workflows/build.yml) を使う。このブランチへのpushでMacビルドが実行され、`generate-dmg.sh` 内で今回の回帰テストも実行する。成功した実行のArtifactsから `Moonlight-macOS-...` のDMGを取得する。テスト結果はMacジョブのログで確認する。Actionsが無効ならリポジトリ所有者が有効化する。

任意でテスト結果ZIPも分けて保管したい場合の専用ワークフロー例は [custom-macos-workflow.yml.example](custom-macos-workflow.yml.example)。今回のGit認証にはworkflow権限がなく、新規ワークフローの登録が拒否されたため、`.github/workflows` へは追加せず既存のMacビルド経路を使った。登録権限がある環境では、この例を `.github/workflows/custom-macos.yml` に配置できる。

配布物は自動的にGitHub Releaseへ公開しない。Artifactsは保存期限があるため、使うZIPはダウンロードして保管する。ログイン情報・ペアリング・個人設定をリポジトリや成果物へ含めない。

## 既存のMac設定を引き継ぐ

Moonlightを終了し、旧 `Moonlight.app` をバックアップしてから同じアプリを入れ替える。同じMacユーザーで起動し、既存のMoonlight設定を削除しない。アプリ名・組織名・QSettings識別子は変更していない。通常設定はそのまま使う設計だが、Macでの実更新検査は必要。

以前から `portable.dat` を使う構成では、同じ作業ディレクトリと既存の `Moonlight Game Streaming Project` 設定ディレクトリを保持する。Windows PCの秘密鍵・設定をMacへコピーしない。Mac側に登録がなければMac自身としてPIN登録する。

## Sunshineとの対応と残る確認

対応ホストのWindows更新は [codex/windows-viewport-pointer-20261201](https://github.com/usm916/Sunshine/tree/codex/windows-viewport-pointer-20261201)。Macホスト側の参照ブランチは [codex/macos-upstream-20261114](https://github.com/usm916/Sunshine/tree/codex/macos-upstream-20261114) と [クロップ座標の引き継ぎ](https://github.com/usm916/Sunshine/blob/codex/macos-upstream-20261114/docs/custom/viewport-pointer-windows.md)。本ブランチはMoonlightクライアントの更新で、Windows専用D3D11処理をMacホストへ移植しない。

Moonlight Qt側の `viewportPointer` 合意・フレーム位置情報・モニター全体座標のトラックパッド送信・白いカーソル補正は未実装。ローカルカーソルの初期表示とは別機能。未対応クライアントとして従来の配信・入力を使う。

Windowsでは2026-12-01のReleaseビルド、QtTest計41件、解像度Debug assert、Clipboard二検査が成功した。新レイアウトは幅320/640/1000で検査した。新しいDesktopの実ホスト起動・解像度交渉は未確認。

MacのCI結果はGitHubの該当コミットの実行で確認する。CIが成功しても、実Macでの既存ペアリング保持、フォルダ復元、複数ウィンドウ、Desktop接続・PC別解像度、音声・入力・切断再接続、テキスト同期を確認してから `custom/main` へ統合する。失敗時はOS/CPU/Xcode/Qt版・コミット・最初のエラーを記録する。
