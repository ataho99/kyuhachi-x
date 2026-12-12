<div align="center">

# 九八 · Kyuhachi X

**Windows / Android 向け PC-98 ゲームランチャー。**
ゲームを選んですぐ遊べます。設定ファイルもキーマップ画面も不要です。

[![Downloads](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/total?label=downloads)](https://github.com/ataho99/kyuhachi-x/releases)
[![Latest](https://img.shields.io/github/downloads/ataho99/kyuhachi-x/latest/total?label=latest)](https://github.com/ataho99/kyuhachi-x/releases/latest)
![version](https://img.shields.io/badge/version-v0.8.0-ff4d6d)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20Android-0078d4)
![engine](https://img.shields.io/badge/engine-DOSBox--X%20core-6c5ce7)
![license](https://img.shields.io/badge/license-GPL--2.0-2ea44f)

[English](README.md) · [한국어](README.ko.md) · 日本語

![Kyuhachi X ゲーム一覧](docs/img/screenshot-list-ja.png)

**[⬇ 最新リリースをダウンロード (`KyuhachiX-v0.8.0-windows.zip` · `KyuhachiX-v0.8.0-android.apk`)](https://github.com/ataho99/kyuhachi-x/releases/latest)**

**[☕ Ko-fi で支援](https://ko-fi.com/smash99)** — ツール開発の支援です。ゲームファイルは配布しません。

</div>

---

## 主な機能

- **選んですぐ起動** — ゲームごとのプロファイルが起動方法・キー・自動入力を記憶します。ディスクイメージを直接読み、実際の実行ファイルを選びます。
- **サウンド改善** — チャンネル別音量(FM・SSG・SSG音声・リズム・ADPCM・PCM86・CD音源)をゲームごとに保存。まったく鳴らなかったゲームが鳴るようになり、一部のゲームは音が豊かになりました。それでもおかしいゲームは、ゲーム別の **FMボード応答** 設定(自動(推奨) / 強制オン / 従来方式)を試してください。
- **多言語 UI** — 英語・日本語・韓国語。
- **カスタムフォント** — お手持ちの TTF/OTF を PC-98 フォントにアプリ内で変換できます。
- **再開(セーブステート)** — クイックセーブ/ロードとスロット。再開時に現在の音と設定が再適用されます。
- **パッド優先** — 日本式の決定/キャンセル、すべて割り当て変更可能([操作](docs/controls.md))。
- **ピクセルパーフェクト表示** — 整数倍拡大、アスペクト比モード、選択式 CRT シェーダー。

## インストール

**Windows** — 任意の場所に展開し、ゲームのディスクイメージを `games\`(1ゲーム1フォルダ)に置いて `KyuhachiX.exe` を実行します。
**Android** — APK をインストールし、共有ストレージの `Kyuhachi/games` にゲームを置いて *Kyuhachi X* を起動します。
**Android の更新** — アプリ自身は更新確認をしません。新バージョンの通知を受けるには、[Obtainium](https://github.com/ImranR98/Obtainium)（GitHub リリースを追跡するアプリ）にこのリポジトリを追加してください。新しい APK は同じ鍵で署名されているため、上書きインストールでき、データは保持されます。

フロントエンド(ES-DE / Daijisho): [docs/frontends.md](docs/frontends.md) · 詳細と変更履歴: [CHANGELOG](CHANGELOG.md) · ソースからのビルド: [docs/BUILD.md](docs/BUILD.md)

## ライセンス · 告知

MIDI の再生には FluidSynth を使用しています(LGPL-2.1、[`licenses/`](licenses/))。YM2608 のリズム音源は同梱していません。お手持ちの `2608_bd/sd/top/hh/tom/rim.wav` を `res/rhythm/` に置くか、作品を追加する前にゲームのフォルダに入れてください。

GNU GPL v2([`LICENSE`](LICENSE))— [DOSBox-X](https://github.com/joncampbell123/dosbox-x) の一部を含みます。外部コンポーネントとライセンス(SDL, zlib, libpng, Neodgm(OFL), Shinonome, SDL_GameControllerDB, シェーダー)は [`NOTICE.md`](NOTICE.md) にあります。

**Kyuhachi X はゲームイメージ・NEC BIOS・フォント ROM を含みません。** お手持ちのソフトウェアのみご利用ください。このリポジトリのコードはすべて AI エージェント(Anthropic Claude — Claude Code)が書き、方針とすべての判断はプロジェクトオーナーが行いました。
