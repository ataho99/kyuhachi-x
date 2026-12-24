<div align="center">

# 九八 · Kyuhachi X

**Windows / Android 向け PC-98 ゲームランチャー。**
ゲームを選んですぐ遊べます。設定ファイルもキーマップ画面も不要です。

[![Downloads](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/total?label=downloads)](https://github.com/ataho99/kyuhachi-x/releases)
[![Latest](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/latest/total?label=latest)](https://github.com/ataho99/kyuhachi-x/releases/latest)
![version](https://img.shields.io/github/v/release/ataho99/kyuhachi-x?label=version&color=ff4d6d)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20Android-0078d4)
![engine](https://img.shields.io/badge/engine-DOSBox--X%20core-6c5ce7)
![license](https://img.shields.io/badge/license-GPL--2.0-2ea44f)

[English](README.md) · [한국어](README.ko.md) · 日本語

![Kyuhachi X ゲーム一覧](docs/img/screenshot-list-ja.png)

**[⬇ 最新リリースをダウンロード (Windows · Android)](https://github.com/ataho99/kyuhachi-x/releases/latest)**

**[☕ Ko-fi で支援](https://ko-fi.com/smash99)** — ツール開発の支援です。ゲームファイルは配布しません。

</div>

---

**初めての方へ** [はじめかた](#はじめかた) · [よくある質問](#よくある質問) · [変更履歴](CHANGELOG.md)

## はじめかた

1. **ダウンロード** — [最新リリース](https://github.com/ataho99/kyuhachi-x/releases/latest)から Windows は `.zip`、Android は `.apk` を入手します。BIOS ファイルは不要です。
2. **ゲームを入れる** — お持ちのディスクイメージをゲームフォルダに入れます。1本ごとにフォルダを作ってください(例: `games\ゲーム名\game.hdi`)。1つのフォルダにまとめてある場合は、**作品追加 > ゲームフォルダ指定** でそのフォルダを選びます。
3. **選んで開始** — アプリを起動し、**作品選択**で選びます。一覧にないときは **作品追加 > リスト更新**。

| | Windows | Android |
|---|---|---|
| インストール | 任意の場所に展開し `KyuhachiX.exe` を実行 | APK をインストール |
| ゲームフォルダ | `games\` | 共有ストレージの `Kyuhachi/games` |
| イメージ形式 | `.hdi` `.nhd` `.fdi` `.hdm` `.d88` `.nfd` `.dim` `.xdf` · CD は `.cue` `.ccd` `.iso` | 同じ |

## できること

**起動**
- ディスクイメージを読んで起動方法を判断し、ゲームごとに記憶します。
- 韓国語パッチ版 275 本はタイトル・紹介文・パッチ作者が自動で出ます。[自分のゲーム情報も追加できます(英語)](docs/EXTRA_DB.en.md)。
- クイックセーブ／ロード、続きから再開、早送り。

**サウンド**
- FM · SSG · リズム · ADPCM · PCM86 · CD の音量をゲームごとに調整できます。
- MIDI はサウンドフォント(GM)と MT-32 / CM-32L をアプリ内で再生します。音源ファイルはご自身で用意してください。

**画面**
- 整数倍表示、画面比率、CRT 効果。正方形に近い画面では表示位置も動かせます。
- 2画面機では下画面を操作パネルとして使うか、空けて攻略情報など別のアプリを表示できます。

**操作とフォント**
- パッド・タッチ・キーボードに対応し、すべて割り当てを変更できます([操作(英語)](docs/controls.md))。
- メニューは日本語・英語・韓国語。お持ちの TTF/OTF を PC-98 フォントに変換して使えます。

## よくある質問

<details><summary>ゲームが一覧に出ない</summary>

作品追加 > リスト更新 を押してください。別のフォルダに置いている場合は、作品追加 > ゲームフォルダ指定 でそのフォルダを選びます。
</details>

<details><summary>音が出ない・おかしい</summary>

この作品 > この作品設定 のサウンドにある **FMボード応答** を変えてみてください。リズム音だけ出ない場合は、お持ちの `2608_bd/sd/top/hh/tom/rim.wav` を `res/rhythm/` に入れてください(同梱していません)。
</details>

<details><summary>速すぎる・音声の場面で止まる</summary>

この作品設定 > システム で CPU 速度を変えます。CD 音声で止まる場合は上げてみてください。既知の例は[ゲーム別修正記録(英語)](docs/GAME_FIXES.en.md)にあります。
</details>

<details><summary>AYN Thor で下画面に触るとパッドが効かなくなる</summary>

上画面を一度タップするか、デュアルスクリーン制御アプリのフォーカスモードを上画面に固定してください。
</details>

<details><summary>Android で更新を受け取るには</summary>

アプリは自動で確認しません。[Obtainium](https://github.com/ImranR98/Obtainium) にこのリポジトリを追加すると通知が届きます。新しい APK は上書きインストールでき、データは残ります。
</details>

## ドキュメント

| 使う方 | 開発する方 |
|---|---|
| [操作(英語)](docs/controls.md) | [ソースからビルド(英語)](docs/BUILD.md) |
| [ゲームデータベース説明(英語)](docs/EXTRA_DB.en.md) | [ゲーム別修正記録(英語)](docs/GAME_FIXES.en.md) |
| [フロントエンド連携(英語)](docs/frontends.md) | [コアの変更点(韓国語)](docs/CORE_CHANGES.md) |
| [変更履歴(英語)](CHANGELOG.md) | [外部コンポーネント(英語)](NOTICE.md) |

不具合は [Issues](https://github.com/ataho99/kyuhachi-x/issues) に、アプリのバージョン・機種・ゲーム・手順を書いてください。

## ライセンス

GNU GPL v2([`LICENSE`](LICENSE))。[DOSBox-X](https://github.com/joncampbell123/dosbox-x) の一部を含みます。

**ゲームイメージ・NEC BIOS・フォント ROM は含みません。** ご自身がお持ちのソフトウェアだけをお使いください。

このリポジトリのコードは AI エージェント(Anthropic Claude — Claude Code)が書き、方向性とすべての決定はプロジェクトの持ち主が行いました。
