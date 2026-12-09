# papers3-robot

M5Paper S3で、ねこ（Muse）からのMQTTメッセージを受け取って顔＋テキストを表示するファームウェアの骨組み。サーボは後のフェーズ。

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

## MQTT仕様

- 購読 `papers3/cmd`（QoS1）: `{"event":"test","face":"smile","text":"テストです"}`
  - `face`: `smile` / `sad` / `sleep` / それ以外（通常）
  - `text`: 顔の下に表示する短い文字列（日本語可）
- 発行 `papers3/status`: `online`（retained）/ `offline`（LWT, retained）/ `ack`（受信時）/ `touch`（画面タッチ時）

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

## メモ

- TLSはISRG Root X1を埋め込み、NTPで時刻合わせしてから接続する。
- E-ink更新は `epd_text` モード。表情はプリセット描画。
