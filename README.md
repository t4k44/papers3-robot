# papers3-robot（こねこ）

M5Paper S3で、ねこ（Muse）からのMQTTメッセージを受け取って顔＋テキストを表示するファームウェア。首振りロボット試作の表示部分で、サーボは後のフェーズ。

![こねこ](docs/koneko.jpg)

受信時は二音のブザーを鳴らし、画面右上にバッテリー残量（充電中は雷マーク付き）を表示する。充電状態は1秒ごとに確認するので、USBの抜き差しでアイコンがすぐ切り替わる（残量だけの変化による描き直しは30秒に1回まで）。残量10%未満（非充電時）はsleep顔で「充電して〜」を表示し（繰り返しは30分に1回まで）、充電が始まったら「充電中だよ〜」に切り替え、充電中に100%へ達したら「充電完了だよ〜」を表示する。画面は充電ケーブルの向きに合わせて180度回転（横向き960×540、`setRotation(3)`）。

## 準備

1. ブローカーに端末用ユーザーを作る（送信側 `muse` とは別）。

   ```
   user papers3
   topic read  papers3/cmd
   topic write papers3/status
   ```

   パスワードファイル／ACLを変更したら `systemctl restart mosquitto`。

2. `src/config.example.h` を `src/config.h` にコピーし、Wi-FiとMQTTの認証情報を書く（`config.h` はgitignore済み）。

## ビルド・書き込み

```sh
pio run -t upload
pio device monitor
```

- `platform = espressif32@6.9.0` とepdiyのコミットを固定している（最新版の組み合わせではビルドが通らなかったため）。
- 書き込みは `upload_speed = 115200`、`upload_flags = --no-stub`（高速書き込みで失敗したため）。
- バージョン番号は `platformio.ini` の `[project] version` に置き、`FIRMWARE_VERSION` マクロとしてコードへ渡す。

## MQTT仕様

- 購読 `papers3/cmd`（QoS1）: `{"event":"summary","face":"smile","text":"テストです"}`
  - `face`: `smile` / `smug`（ニヒル、別名 `nihil`）/ `wink` / `surprised` / `thinking` / `love` / `angry` / `sad` / `sleep` / それ以外（通常）
  - `style`: 省略時はこねこ（丸い顔）。`"claude"`（別名 `"formal"`）は四角い眼鏡・ネクタイのお堅い顔
  - `text`: 顔の下に表示する短い文字列（日本語可、画面幅で折り返し）
  - `{"event":"boot_other"}`（別名 `boot_matcha`）で、もう片方のOTAスロット（Matcha Reader）へ切り替えて再起動する
- 発行 `papers3/status`: `online`（retained）/ `offline`（LWT, retained）/ `ack`（受信時）/ `touch`（画面タッチ時）/ `battery_low`（残量10%未満）/ `charging_started`（低残量表示中に充電開始）/ `charge_full`（充電完了）/ `boot_other`・`boot_other_failed`（切替時）。各メッセージに `version`（`platformio.ini` の `[project] version`）、`battery`、`charging` を含む。電池系3イベントはMQTT未接続時にキューへ積み、再接続後に発生時の残量・充電状態のまま `"delayed": true` 付きで再送する（PubSubClientはQoS0発行のみのため、接続済みでTCPに渡した後の欠落までは防げない）

## Matcha Readerとのデュアルブート

`partitions.csv` はMatcha Readerと同じ配置（OTAスロット app0/app1 各6.4MB）にしてある。
一度セットアップすれば、ビルドもケーブルもなしで切り替えられる。

セットアップ（初回のみ）:

1. Matcha Readerの `firmware.factory.bin` を書き込んでおく（Matchaが片方のスロットに入る）。
2. このプロジェクトをビルドし、`.pio/build/PaperS3/firmware.bin` をSDカードにコピー
   （例: `papers3-robot.bin`）。
3. Matcha側で 設定→System→SD Card Firmware Update からそのbinを選ぶ。
   もう片方のスロットに書かれて、再起動後はpapers3-robotが起動する。

切り替え:

- robot→Matcha: 画面を3秒長押し、または `papers3/cmd` に `{"event":"boot_other"}`。
- Matcha→robot: SD Card Firmware Update で `papers3-robot.bin` を選ぶ
  （毎回書き直す形だが、Matcha側のスロットは無傷）。

注意: robotを `pio run -t upload` で書くと、起動中スロット側に書かれて
Matchaを上書きすることがある。デュアルブート運用ではSD経由で入れること。

robotだけを更新するなら、Matchaへ行かずUSB直書きもできる。Matchaはapp0（`0x10000`）、robotはapp1（`0x650000`）にいるので、appイメージだけをapp1オフセットへ書けばMatchaは無傷で、otadataもapp1を指したままになる。ダウンロードモード（USB接続し、背面LEDが赤点滅するまで電源ボタン長押し）にしてから:

```sh
./update-usb.sh            # ポート既定 /dev/ttyACM0
./update-usb.sh /dev/ttyACM1
```

## メモ

- TLSはISRG Root X1を埋め込み、NTPで時刻合わせしてから接続する。
- E-ink更新は `epd_text` モード。表情はプリセット描画。`drawArc` と `drawLine` は太さが違うので、つなげると不自然になる。
- 省電力のため、Wi-Fiモデムスリープ有効、CPU 80MHz、MQTT keepalive 60秒。常時接続なので、それでも電池の減りは早め。
