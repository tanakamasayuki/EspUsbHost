# テスト

> English: [README.md](README.md)

EspUsbHostの自動テストと手動テストが含まれるディレクトリです。
テスト全体の方針とカバレッジ一覧は [TEST_PLAN.ja.md](TEST_PLAN.ja.md) を参照してください。[pytest-embedded](https://docs.espressif.com/projects/pytest-embedded/en/latest/) のArduino CLIバックエンドを使い、実際のESP32ハードウェア上でテストを実行します。

## 必要なもの

- [uv](https://docs.astral.sh/uv/) — Pythonパッケージ・環境マネージャー
- [Arduino CLI](https://arduino.github.io/arduino-cli/) — pytest-embeddedがスケッチのビルドとフラッシュに内部で使用
- 対象ボードをUSBでホストPCに接続済みであること（書き込みとシリアルモニター用）

## セットアップ

サンプルの環境ファイルをコピーして、シリアルポートを設定します：

```sh
cp .env.example .env
```

`.env.example` の内容：

```sh
# プロファイルごとのシリアルポート。
# 変数名は sketch.yaml のプロファイル名を pytest-embedded が大文字化したものに対応します。
TEST_SERIAL_PORT_S3_PEER_HOST=/dev/ttyUSB0
TEST_SERIAL_PORT_PEER_DEVICE_S3_PEER_DEVICE=/dev/ttyUSB1
TEST_SERIAL_PORT_ESP32S3=/dev/ttyACM0
TEST_SERIAL_PORT_ESP32P4=/dev/ttyACM1

# HTMLレポートを生成する場合のpytestオプション
#PYTEST_ADDOPTS="--html=report.html --self-contained-html"
```

各 `TEST_SERIAL_PORT_*` 変数を、接続しているボードの実際のシリアルポートに設定してください。

プロファイル名は接続形態を表します。`peer/` と `loopback/` は常時接続された専用ボードを使い、プロファイル名は EspUsbDevice のテストと同じです（`s3_host`、`s3_device`、`s2_host`、`p4_hs_host`、`p4_loopback` など）。1つの bench と1組のポート名を両リポジトリで共有できます。`examples/`、`manual/`、`probe/` は個別実行用の汎用ボードを想定し、`esp32s3`、`esp32p4` を使います。

## テストの実行

`tests/` ディレクトリから実行：

```sh
# 既定の実行。ファイル名が test_*.py のものすべて、つまり harness/ と unit/ と peer/
uv run --env-file .env pytest

# 層を指定して実行
uv run --env-file .env pytest unit/     # 実機不要
uv run --env-file .env pytest peer/

# モジュールを指定して実行
uv run --env-file .env pytest peer/hid_keyboard

# 手動テストはファイル名で指定する。それらのファイルが test_*.py という名前で
# ないのはそのためで、パスを名指しすれば名前に関わらず収集される。
uv run --env-file .env pytest manual/ccid_card/ccid_card.py
```

peer の各モジュールはテスト1件で、その中身は名前付きのチェックです。そのため順序依存の監査はテストではなくチェックを逆順に流します。

```sh
ESPUSBHOST_REVERSE_CHECKS=1 uv run --env-file .env pytest peer/
```

片方の順序でしか通らないチェックは設計の誤りです。アップロードの追加が無いので、リリース前ではなく日常の検査として回せます。[TEST_PLAN.ja.md](TEST_PLAN.ja.md) の「テストの構成」を参照してください。

結線で決まるボードの組は `pyproject.toml` の `arduino_combos` に名前付きで置いてあります。EspUsbDevice と同じ組です（PC を相手にする組だけは除きます）。

| 組 | Host | Device |
|----|------|--------|
| `s3` | S3（`s3_host`） | S3（`s3_device`） |
| `s3_s2` / `s2_s3` | S3 "b" / S2 | S2 / S3 "b" |
| `p4_p4x_hs` / `p4x_p4_hs` | P4 / P4X（OTG HS） | P4X / P4（OTG HS） |
| `s31_p4x_hs` | S31（OTG HS、USB-A） | もう1台のP4X（OTG HS） |
| `p4` / `p4_psram` | loopback 配線した P4 1台（`loopback/` のみ） | |

1組だけ流すときは `--combo` で名前を、全組なら `--combo all` を指定します。

```bash
uv run --env-file .env pytest --combo s3 -q -rs
uv run --env-file .env pytest --combo all -q -rs
```

全組での実行はリリース前の確認です。日常は `s3` だけで足ります。

ビルドはsketchディレクトリ毎にキャッシュされますが、無効化されるべき変更すべてでは無効化されません。ソースではなく**ビルド入力**が変わったときは `--clean` を付けます（`arduino-cli compile` に `--clean` を渡し、事前に古い生成物を削除します）：

```sh
uv run --env-file .env pytest --clean peer/usb_ncm
```

必須なのは、コンパイラフラグの変更（sketchの `build_opt.h`）のとき。`sketch.yaml` のprofile変更（coreやlibraryの版を含む）は、pytest-embedded-arduino-cli 1.12.0 からpluginがbuild pathにprofileを記録し、違えば自動でcleanするので不要です。付けないと前回のバイナリが黙って使われることがあります。`build_opt.h` の変更はsketch本体には反映されるのにキャッシュされたライブラリは再利用されるため、2つの異なる設定が混ざったfirmwareができ、テストが主張している内容と別のものを測ってしまいます。（EspUsbDevice の peer は大きさを実行時に `configure()` で決めるので、`build_opt.h` を持ちません。）

テスト結果は実行間で保存されます（`--save-state` がデフォルトで有効）。前回失敗したテストだけを再実行する場合：

```sh
uv run --env-file .env pytest --lf
```

HTMLレポートを生成する場合は、`.env` の `PYTEST_ADDOPTS` のコメントを外すか、直接オプションを渡します：

```sh
uv run --env-file .env pytest --html=report.html --self-contained-html
```

各テスト終了時に、Host側の `dut.log` とpeer側の `peer-*.log` が自動的に監査されます。ESP-IDFのエラーログ、`ESP_ERR_*`、panic、assert、watchdogなどの疑わしい行は、テストを失敗させずに端末の `serial log audit` サマリーへ集計されます。HTMLレポートを有効にしている場合は、該当テストの展開ログにも追加されます。完全なシリアルログは `/tmp/pytest-embedded/` 以下に保存されます。

正常な実行でも出るメッセージは `conftest.py` の `_KNOWN_SERIAL_FINDINGS` に登録してあり、通常の検出結果ではなく理由付きで `KNOWN:` として報告されます。各エントリは観測されたテストとログファイルに紐付け、出現回数の上限も指定しているため、同じメッセージが別のテストで出た場合や想定より多く出た場合は引き続き報告されます。

## テストディレクトリ

### `peer/` — 2台構成テスト

ESP32-S3を2台使用します。1台はEspUsbHostをUSBホストとして実行し、もう1台はArduino-ESP32標準 USB Device 実装のスケッチをピアとして実行します。2台はUSBで接続します。

このディレクトリは Arduino Core 標準 Device 実装との相互運用性確認を主目的にします。兄弟ライブラリ `EspUsbDevice` との詳細な組み合わせテストと ESP32-P4 loopback は、主に `EspUsbDevice` リポジトリ側で扱います。

ハードウェア接続の方法とテストカバレッジの詳細は [peer/README.ja.md](peer/README.ja.md) を参照してください。

### `loopback/` — 1台構成テスト（整備中）

ESP32-P4を1台使い、同一チップ上でUSBホストとUSBデバイスの両方を実行するテスト用の予約ディレクトリです。現在このリポジトリには実行可能な loopback テストはなく、実運用上の主な loopback 整備は `EspUsbDevice` 側で進めています。

### `manual/` — 手動テスト

ソフトウェアだけでは環境を完全に制御できないため、自動化できないテストです。特殊なハードウェアか、人による結果の判断が必要です。ビルド・書き込み・オペレーターへの操作案内はpytestが行います。テストのカタログと、そこに集約している既知のハードウェア問題は [manual/README.ja.md](manual/README.ja.md) を参照してください。

### `probe/` — 初期切り分け用プローブ

ESP32-P4のUSBポート識別、HS/FS Host、HS Device、Hardware CDC/JTAGの確認に使うスケッチです。ボード配線やPC側認識に依存するため、正式な回帰テストではありません。詳細は [probe/README.ja.md](probe/README.ja.md) を参照してください。

### `harness/` — テスト機構自体のテスト

すべての peer モジュールが使う `conftest.py` の `run_checks` フィクスチャを検査します。逆順監査は本当に反転していなければ回す意味がありません。反転が壊れると `ESPUSBHOST_REVERSE_CHECKS=1` は静かに2回目の順方向実行になり、何も検査しないまま全モジュールが通り続けます。そのため「逆順実行が通ること」から推測するのではなく、順序そのものを直接アサートしています。実機もスケッチも不要なので、ここでは何もビルドされません。

### `unit/` — ホスト側ユニットテスト

g++でホストPC上で実行する、純粋なC++／データ変換のテストです。ボードもシリアルポートも不要です。各テストがライブラリのソースから何を抽出して何を検証するかは [unit/README.ja.md](unit/README.ja.md) を参照してください。

## pytest-embedded-arduino-cli

[pytest-embedded-arduino-cli](https://github.com/tanakamasayuki/pytest-embedded-arduino-cli) は、pytest-embeddedとArduino CLIを繋ぐプラグインです。テスト実行前にスケッチのビルドとフラッシュを自動的に行います。

### シリアルポートの解決順序

プラグインは各ボードのシリアルポートを以下の順序で解決します：

1. `--port` CLIオプション
2. `TEST_SERIAL_PORT_<PROFILE>` 環境変数（`<PROFILE>` は sketch.yaml のプロファイル名を**大文字にしてハイフンをアンダースコアに変換**したもの）
3. `TEST_SERIAL_PORT` 環境変数（任意のプロファイルのフォールバック）

たとえば、sketch.yaml の `s3_host` というプロファイル名は `.env` の `TEST_SERIAL_PORT_S3_HOST` に対応します。

常時接続するテスト設備では `TEST_SERIAL_PORT_S3_HOST`、`TEST_SERIAL_PORT_PEER_DEVICE_S3_DEVICE` のように専用ポートを設定します。`examples/`、手動テスト、プローブのような個別実行では `TEST_SERIAL_PORT_ESP32S3`、`TEST_SERIAL_PORT_ESP32P4` を使います。

EspUsbDevice をカタログから取る profile（peer の device、`p4_loopback`、`p4_psram` など）には、それぞれ `<名前>_local` の写しがあります。写しは EspUsbDevice を、このリポジトリの隣の作業ツリー（`../EspUsbDevice`）から取ります。combo には入れていないので、`--combo all` では実行されません。まだ公開していない EspUsbDevice と組み合わせて試すときに、名前のない combo で指定します（例：`--combo primary=s3_host,device=s3_device_local`、`--combo primary=p4_loopback_local`）。port は、写した元と同じものを別の key（`TEST_SERIAL_PORT_PEER_DEVICE_S3_DEVICE_LOCAL` など）で書きます。EspUsbDevice の試験にも Host 側の profile の `*_local` があるので、どちらのライブラリから先にリリースしても構いません。

### sketch.yaml とプロファイル

各テストスケッチには、ボードプロファイルを定義する `sketch.yaml` があります：

```yaml
profiles:
  s3_host:
    fqbn: esp32:esp32:esp32s3
default_profile: s3_host
```

ピアボードのスケッチはメインスケッチと同じディレクトリの `peer_<名前>/` サブディレクトリに置き、それぞれ独自の `sketch.yaml` を持ちます。

### 実行モード

```sh
# ビルド・フラッシュ・テストをすべて実行（デフォルト）
uv run --env-file .env pytest peer/hid_keyboard

# ビルドのみ — ボード不要
uv run --env-file .env pytest peer/hid_keyboard --run-mode=build

# テストのみ — ビルドとフラッシュをスキップし、書き込み済みのファームウェアを使用
uv run --env-file .env pytest peer/hid_keyboard --run-mode=test
```

### 詳細出力

```sh
# コンパイルとアップロードコマンドを表示
uv run --env-file .env pytest -v

# 実行コンテキスト全体を表示（スケッチディレクトリ・プロファイル・ポートなど）
uv run --env-file .env pytest -vv
```

### Arduino CLI のセットアップ

Arduino CLI が `PATH` に存在し、必要なボードコアがインストールされている必要があります。パッケージインデックスは定期的に更新してください：

```sh
arduino-cli core update-index
arduino-cli lib update-index
```

## 依存関係

Pythonの依存関係は `pyproject.toml` で宣言され、`uv.lock` でロックされています。`uv run` は初回実行時にローカルの仮想環境へ自動的にインストールします。

主なパッケージ：

| パッケージ | 役割 |
|-----------|------|
| `pytest` | テストランナー |
| `pytest-embedded` | 組み込みデバイステストフレームワーク |
| `pytest-embedded-serial` | ボードとのシリアル通信 |
| `pytest-embedded-arduino-cli` | Arduino CLIによるビルドとフラッシュ |
| `pytest-html` | オプションのHTMLレポート生成 |
