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

## メモ

- TLSはISRG Root X1を埋め込み、NTPで時刻合わせしてから接続する。
- E-ink更新は `epd_text` モード。表情はプリセット描画。
