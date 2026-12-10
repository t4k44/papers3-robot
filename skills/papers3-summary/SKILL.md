---
name: papers3-summary
description: |
  M5Paper S3（首振りロボット試作）に、返答の短い要約をMQTTで表示する。
  以下で使用:「Paper S3に要約を送って」「papers3に流して」「要約通知を有効にして」、
  および要約通知が有効なチャットでの各返答の終わり。
---

# papers3-summary

M5Paper S3 が `papers3/cmd` を購読し、顔と短いテキストを表示する。
ブローカーは `t4k44.0am.jp:8883`（TLS）、送信ユーザーは `muse`
（ACL: `papers3/cmd` 書き、`papers3/status` 読み）。

## 送り方

ヘルパーを使う。パスワードは `~/.config/papers3/password`（権限600、ユーザーの了承済み）から読まれる。

```sh
python3 ~/workspace/papers3-mqtt/papers3_mqtt.py \
  '{"event":"summary","face":"smile","text":"〜したよ〜"}'
```

- `face`: `smile` / `smug`（ニヒル、別名 `nihil`）/ `wink` / `surprised` / `thinking` / `love` / `angry` / `sad` / `sleep` / `normal`。返答の調子に合わせて選び、いつも `smile` にしない（得意げ・皮肉は `smug`、軽い冗談は `wink`、驚きは `surprised`、検討・未確定は `thinking`、好意・かわいい話題は `love`）
- `style`: 省略時はねこ（丸い顔）。`"claude"`（別名 `"formal"`）はClaude用の四角い眼鏡・ネクタイのお堅い顔。ねこは通常styleを付けない
- `text`: その返答自体の要約を、ゆるい口調の短い一文で（「〜したよ〜」など）。セッション全体や会話の経緯の要約にはしない。40pxフォントで折り返し表示されるが、1〜2行に収める
- パスワードファイルが無い／認証に失敗したらユーザーに聞く。推測しない
- 状態確認は `papers3_mqtt.py --status`（`online` / `ack` / `touch` が `papers3/status` に来る）

## 注意

- 要約通知は、ユーザーが有効にしたチャット／場面でのみ送る。全チャット共通の既定にはしない
- 送信失敗しても返答自体は止めない。失敗したことだけ短く伝える
