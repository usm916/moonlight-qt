# Moonlight Custom PCフォルダ実装 引き継ぎ

> 2026-12-01追記: 以下は2026-10-25の実装前の調査記録。PCフォルダ、表示修正、最終位置の復元、別プロセス接続は実装・検証済み。現在の操作は[PCフォルダ](host-folders.md)、公開・検証状況は[Windowsカスタム版](windows-custom-status-20261201.md)を参照する。以下の「未実装」「未公開」は調査時点の履歴である。

更新日: 2026-10-25 (JST)

## 現在地

ユーザーの依頼は「フォルダで実装」。PC一覧を通常のフォルダ風に整理する機能を実装する。
このセッションでは調査のみ実施し、ユーザーから引き継ぎ資料を残して次のセッションへ移る指示を受けた。
**実装・テスト追加・ビルド・配布はまだ行っていない。**

- リポジトリ: `D:\data\code\moonlightCustom`
- 作成済みブランチ: `codex/host-folders`
- HEAD: `f4337f86b91ddac9d6fd2a83d5d47bfae74751d7`
- 資料作成直前の作業ツリーはクリーン。ブランチ作成以外のコード変更はない。
- 現行実行ファイル: `D:\data\code\moonlightCustom\build\deploy-custom-x64-release\Moonlight.exe`
- この資料はローカルに保存する。コミット・GitHubへのpushはしていない。

## 合意した範囲

ドラッグ可能なツリーではなく、通常のフォルダ表示を実装する。
ユーザーに伝えた操作は以下。

- フォルダの作成・名前変更・削除。
- PCの右クリックメニューからフォルダへ移動。
- フォルダを開く／戻る操作。
- フォルダ削除時はPCと子フォルダを一つ上へ戻す。PC登録自体は削除しない。
- フォルダ所属をPC固有のUUIDで保存し、既存の接続先・PIN登録を保持する。

ドラッグ＆ドロップは今回の範囲外。以前の会話にPC別接続設定の要望もあるが、今回実装を依頼されたのはフォルダ機能。
PC別接続設定まで勝手に広げない。フォルダはクライアント内の整理情報であり、Sunshineやプロトコルの変更は不要。

## 最初に読む資料と開発環境

`AGENTS.md`、`README.custom.md`、`docs/custom/mac-development.md`、`docs/custom/compatibility.json`。
前セッションではすべて読んだが、次セッションでも現行内容を確認すること。

- WindowsはQt MSVC SDKと `scripts/build-custom.ps1` を使用。Sunshine用MSYS2手順を適用しない。
- Qt SDK: `D:\data\tools\Qt` (Qt 6.11.1 / MSVC 2022)。VS 2022 Build Tools、jomあり。
- 標準ビルド: `& .\scripts\build-custom.ps1 -QtRoot 'D:\data\tools\Qt' -Jobs 4`
- ビルド先: `build/build-custom-x64-release`、配布先: `build/deploy-custom-x64-release`。
- スクリプトは共通Cのclipboardテスト、クライアントclipboardテストも実行する。
  後者はassert使用のため、関連変更時の検証はAGENTS指定どおりdebugで行うこと。
- 共通Cサブモジュールは `ae67fe009386d536569fecc34ba156d581309b54` を維持。`--remote`禁止。
- 配布時のMSVCランタイム選択を壊さないこと。古いランタイム同梱が以前のクラッシュ原因だった。
- macOS向けにも共通Qt/QMLで書く。Windows検証のみでMac動作確認済みとしない。
- 挙動変更のテストを追加。個人設定・証明書・PINペアリング・ログ・生成ビルドをコミットしない。

実行環境では通常sandboxのコマンドが以前停止したため、関連操作には承認付きexecを利用していた。
利用できたPowerShellは以下。別セッションでは環境の最新状態を優先すること。

`C:\Users\noTempo\.cache\codex-runtimes\codex-primary-runtime\dependencies\native\powershell\pwsh.exe`

MoonlightリポジトリはこのチャットのSunshine書込ルート外なので、必要な権限で操作する。
Pythonが必要なら `D:\data\code\sunshineCustom\.venv\Scripts\python.exe` が利用できた。
UTF-8日本語文書を書き込む際は `PYTHONUTF8=1` を設定する。

## 調査済みのコード構造と注意点

### PC一覧と操作

`app/gui/PcView.qml` は `CenteredGridView` を直接ルートに持つ。
`ComputerModel` を動的生成し、`initialize(ComputerManager)` 後にPC一覧へ設定している。
グリッドのdelegateの `index` を接続・ペアリング・削除・名前変更・Wake等へ直接渡している。
`AppView.qml` 生成時にも `computerIndex: index` を渡している。
フォルダ・フィルタを導入した後にこれをそのまま使うと別PCへ接続する危険がある。

`app/gui/computermodel.h/.cpp` はフラットな `QAbstractListModel`。
役割はname、online、paired、busy、wakeable、statusUnknown、serverSupported、details。
UUID役割はまだなく、details文字列にはUUIDが含まれる。
内部 `m_Computers` はManagerの `getComputers()` のスナップショット。
状態変化で配列が変わればmodelReset、それ以外はdataChangedを送信する。
Managerの一覧は名前の大文字小文字を無視してソートされる。
多くの操作は上限のQ_ASSERTのみで、負のインデックスを安全に扱えない。
ダイアログを開いている間にも一覧更新・並べ替えが起き得るので、インデックスの保存は避ける。

`app/gui/AppView.qml` は生成時に `AppModel.initialize(ComputerManager, computerIndex, showHiddenGames)` を呼ぶ。
`app/gui/appmodel.cpp` のinitializeはManagerの現在の一覧からインデックスでPCを選ぶ。
フォルダ一覧の表示インデックスをここに渡してはいけない。

### ナビゲーション

`app/gui/main.qml` の `goBack()` は基本的にStackViewをpopする。
Escape/Backはdepth > 1ならgoBack、それ以外は終了確認。
ツールバーの戻るボタンもdepth > 1でのみ表示される。
PCフォルダを同一PcView内で移動する場合、戻るボタン・Escape・ゲームパッドの戻るも
フォルダの親へ戻れるように統合する必要がある。
タイトルはcurrentItem.objectNameを参照するので、フォルダパス表示に利用可能。
PC一覧にのみ表示する「新規フォルダ」ボタンをツールバーへ追加する案がある。

`NavigableItemDelegate.qml` は矢印・Enter等を処理し、上端ではツールバーへフォーカス移動する。
`NavigableDialog.qml` はmodalでOverlay中央表示、閉じるとstackViewへフォーカスを戻す。
`CenteredGridView.qml` はグリッドの左右余白を調整する。既存のキーボード・ゲームパッド操作を維持する。

### ビルド登録と保存

- C++型登録: `app/main.cpp` (ComputerModel登録は約934行)。
- ビルドファイル: `app/app.pro` SOURCES/HEADERSへ新規ファイル追加。
- リソース: `app/resources.qrc` (SVG等)、`app/qml.qrc` (QML)。
- 既存アイコンは `app/res/desktop_windows-48px.svg` 等。フォルダ用SVGはまだない。
- `app/main.cpp` はportable.datがあればQSettingsをINI・カレントディレクトリへ設定する。
  新しいフォルダ情報も既存QSettings内の専用キー/グループへ保存するのが自然。
  既存のhosts・証明書・ペアリングの保存処理を置き換えない。

## 次の実装方針案（未実装・詳細は次セッションで判断）

1. UUID役割と安全なUUID検索をComputerModelへ追加する。
2. フォルダと絞り込み済みPCを表示する別モデルを作り、既存ComputerModelをソースとして利用する。
   フォルダを先に表示し、その後に現在のフォルダ所属PCを表示する。
   UUIDとフォルダIDで識別し、ソースモデルの更新・並べ替え・削除にも追従する。
3. 独自フォルダID、親ID、名前と、PC UUID→フォルダIDの対応を専用QSettings領域に保存する。
   既存PCは初期状態ですべてルート。空名・同じ親の重複名・不正な親を安全に扱う。
4. AppViewへの遷移はUUIDから対象を選ぶ方式を検討。
   AppModelにUUID初期化を追加するなら既存CLI用index初期化は保持する。
   最低限、表示用indexと元PC一覧のindexを混同しない。
5. PcViewにフォルダアイコン、開く・名前変更・削除、PC移動先ダイアログを追加する。
   PC操作のダイアログにはUUIDを保持し、確定時に現在の対象を解決する。
   空フォルダでは「PC検索中」の代わりに空フォルダの案内を表示する。
6. main.qmlの戻る操作とフォルダ階層を連携する。
7. テスト、Windowsビルド、QML起動確認、配布先の実行ファイル更新。
   実行中プロセスがあれば上書き失敗や接続への影響に注意し、必要なら別の配布フォルダへ出力する。

## 検証したい挙動

- フォルダ作成・名前変更・ネスト・ルート/親への移動、空フォルダ表示。
- PC移動後の再起動でも所属を復元。
- PC名変更・発見順変更・追加削除・モデルリセット後もUUIDのPCを正しく操作する。
- フォルダ削除でPCと子フォルダを親へ戻し、登録・ペアリングは保つ。
- 既存のフォルダ未使用設定でも以前のPC一覧が表示される。
- ダイアログ表示中の一覧更新でも誤ったPCを削除・名前変更・接続しない。
- マウス、キーボード、ゲームパッドの開く/戻る操作。

独立したQtモデルを作る場合、QStandardItemModelの偽PC一覧とQTemporaryDirのINI設定で
実ネットワークや実際の個人設定を使わずにQtTest検証できる。
既存の独立テストの例は `tests/custom/clipboard.pro`。

## 次セッションへの依頼文

以下を次のセッションへ貼り付ければよい。

```text
D:\data\code\moonlightCustom\docs\custom\host-folders-handoff.md を読み、
Moonlight CustomのPC一覧を通常のフォルダ形式で整理する機能を実装してください。
作業先は D:\data\code\moonlightCustom、作成済みブランチは codex/host-folders です。
調査のみ完了しており、コードはまだ未実装です。
フォルダ作成・名前変更・削除、PCのフォルダ移動、フォルダを開く／戻る操作と保存を実装し、
既存の接続先とPIN登録を維持してください。
削除したフォルダのPCと子フォルダは親へ戻してください。
UUIDでPCを識別し、フォルダ表示のindexで別PCを操作しないようにしてください。
ドラッグ可能なツリーやPC別接続設定は今回は不要です。
適用されるAGENTS.mdに従い、テスト・Windowsビルド・実行可能な配布物の更新まで進めてください。
```
