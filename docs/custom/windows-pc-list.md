# Moonlight Qt のPC一覧をWindows版へ取り込む

iOS版のPC一覧を、WindowsとmacOSで共通のMoonlight Qtに移植した。対応する機能は次のとおり。

- PCを1台1行で表示する。PC名から通常のアプリ一覧を開く。未ペアリングPCへの接続、右クリックでのPC操作、手動追加も従来の入口を使う。
- 各行の **Resolution** からプリセットと **Custom…** を選ぶ。プリセットは総画素数の昇順で、iPad mini向けの **1512 × 1550** を含む。設定は接続先のUUIDごとに保存し、**Use Global Resolution** で全体設定を使う。
- 解像度の上書きは、そのPCの **Desktop** と通常のアプリ一覧から開始した配信に適用する。FPS、ビットレート、音声やクリップボードなどは全体設定を使う。コマンドラインで明示した配信設定はそのまま使える。
- **Desktop** はオンラインでペアリング済みのPCで使用する。Sunshineのアプリ一覧に登録されている **Desktop** または **デスクトップ** を起動し、同じアプリが実行中なら再接続する。別のアプリが実行中の場合は、アプリ一覧から終了してから起動する。

## Windowsでの適用とビルド

`D:\data\code\moonlightCustom` のソースに、同梱の `moonlight-qt-pc-list-windows.patch` を適用する。下記ではパッチをダウンロードフォルダーに置く。パッチは共有ブランチ `custom/main` の `f4337f86` を基準に適用確認した。既存のWindows側変更と競合する場合は、`git apply --check` の表示をもとに作業ブランチで解決する。

```powershell
Set-Location 'D:\data\code\moonlightCustom'
$Patch = Join-Path $env:USERPROFILE 'Downloads\moonlight-qt-pc-list-windows.patch'
git apply --check $Patch
if ($LASTEXITCODE -ne 0) { throw 'Patch check failed' }
git apply $Patch
if ($LASTEXITCODE -ne 0) { throw 'Patch apply failed' }
& .\scripts\build-custom.ps1 -QtRoot 'D:\data\tools\Qt' -Jobs 4
```

Qt MSVC SDKと上流のWindows依存ライブラリが未セットアップの場合は [README.custom.md](../../README.custom.md) のWindowsビルド手順を先に実行する。ビルド結果は `build\deploy-custom-x64-release\Moonlight.exe` と同じフォルダーのDLL。配布や差し替えにはフォルダー全体を使う。従来ポータブルモードを使用している場合は、既存フォルダーの `portable.dat` と設定ファイルを引き継ぐ。

## Windowsでの確認項目

1. 既存のペアリング済みPCがPC一覧に並ぶ。PC名を押すと従来のアプリ一覧が開く。
2. 2台のPCそれぞれに異なる解像度を保存する。片方は **Custom…** から幅と高さを入力する。Moonlightを再起動して両方の値が残ることを確認する。
3. **Desktop** から起動し、配信統計で選択した解像度を確認する。**Use Global Resolution** に戻したPCでは全体設定の解像度を確認する。
4. すでに起動中のDesktopに再接続する。別のアプリが実行中の場合は、Desktopの起動が保留され、案内が表示されることを確認する。


## 2026-12-01 Windows作業ツリーへの適用結果

元パッチは`moonlightCommonCustom/fromMac/moonlight-qt-pc-list-windows.patch`。既存の`codex/host-folders`（基点`e606e0a8`）へ適用し、`PcView.qml`、`computermodel.cpp`、`computermodel.h`の競合はパッチの行表示・解像度・Desktop機能を優先して統合した。

既存のフォルダ作成・移動・戻る・最後の場所の復元と、別ウィンドウ接続は維持する。フォルダ内の表示行番号をPCの番号として扱わず、UUIDから対象を解決する。別プロセスでのアプリ接続にも保存したPC別解像度を明示的なCLI引数として渡す。外部からCLIで指定した解像度は従来どおり優先する。元の全体解像度・FPS・ビットレートは書き換えない。

保存は`hostResolutions/<PC UUID>`の専用キーを使う。**Use Global Resolution**はそのPCの上書きだけを解除する。保存時に同期し、書き込みエラーを成功扱いにしない。解像度の範囲は元パッチどおり縦横それぞれ256〜8192。1512×1550のプリセットも含む。

Qt MSVCの指定コマンドでWindows Releaseビルドに成功した。実QML・フォルダ・一覧操作24件、カーソル6件、別プロセス11件の計41件が成功し、失敗・スキップなし。パッチ同梱の解像度保存テストはassertが有効なDebugで実行し、共通C ClipboardとDebugライフサイクル検査も成功した。新しい行レイアウトとカスタム解像度ダイアログは幅320／640／1000で境界を検査した。フォルダ内のPC別保存・全体設定と登録情報の維持・DesktopのUUID参照・エラー表示・別プロセスへの解像度伝達を検査した。

この適用では実ホストへのDesktop起動・解像度交渉は未確認。Sunshineの`viewportPointer`拡張対応を追加するパッチではない。ビルドの出力は従来どおり`build/deploy-custom-x64-release`。既存ポータブル版の更新時は設定ディレクトリと`portable.dat`を保持する。
