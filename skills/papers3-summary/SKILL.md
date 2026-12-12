---
name: papers3-summary
description: |
  M5Paper S3（こねこ）に、返答の短い要約をMQTTで表示する。
  以下で使用:「Paper S3に要約を送って」「papers3に流して」「要約通知を有効にして」、
  および要約通知が有効なチャットでの各返答の終わり。
---

# papers3-summary

M5Paper S3 が `papers3/cmd` を購読し、顔と短いテキストを表示する。
ブローカーは環境変数で指定する（TLS、ポート8883を想定）。
送信ユーザーのACLは `papers3/cmd` 書き、`papers3/status` 読み。

## 送り方

`mosquitto_pub` を使う。認証情報は環境変数から読む。

```sh
mosquitto_pub -h "$PAPERS3_MQTT_HOST" -p 8883 --capath /etc/ssl/certs \
  -u "$PAPERS3_MQTT_USER" -P "$PAPERS3_MQTT_PASSWORD" \
  -t papers3/cmd \
  -m '{"event":"summary","face":"smile","text":"〜したよ〜"}'
```

- `face`: `smile` / `smug`（ニヒル、別名 `nihil`）/ `wink` / `surprised` / `thinking` / `love` / `angry` / `sad` / `sleep` / `normal`。返答の調子に合わせて選び、いつも `smile` にしない
- `style`: 省略時はこねこ（丸い顔）。`"claude"`（別名 `"formal"`）は四角い眼鏡・ネクタイのお堅い顔
- `text`: その返答自体の要約を、ゆるい口調の短い一文で。1〜2行に収める
- 認証情報が無い／認証に失敗したらユーザーに聞く。推測しない

## 注意

- 要約通知は、ユーザーが有効にしたチャット／場面でのみ送る
- 送信失敗しても返答自体は止めない
