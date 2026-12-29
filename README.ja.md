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
2. **ゲームを入れる** — お持ちのディスクイメージをゲームフォルダに入れます。そのまま入れても、ゲームごとにフォルダを分けても構いません。別のフォルダにまとめてある場合は、**作品追加 > ゲームフォルダ指定** でそのフォルダを選びます。
3. **選んで開始** — アプリを起動し、**作品選択**で選びます。一覧にないときは **作品追加 > リスト更新**。

| | Windows | Android |
|---|---|---|
| インストール | 任意の場所に展開し `KyuhachiX.exe` を実行 | APK をインストール |
| ゲームフォルダ | `games\` | 共有ストレージの `Kyuhachi/games` |
| イメージ形式 | `.hdi` `.nhd` `.fdi` `.hdm` `.d88` `.nfd` `.dim` `.xdf` · CD は `.cue` `.ccd` `.iso`(`.cue` の音楽は mp3 · wav · flac · ogg も可) | 同じ |

## できること

**起動**
- ディスクイメージを読んで起動方法を判断し、ゲームごとに記憶します。
- 韓国語パッチ版 300 本はタイトル・紹介文・パッチ作者が自動で出ます。[自分のゲーム情報も追加できます(英語)](docs/EXTRA_DB.en.md)。
- 早送り、ゲームのタイトルと紹介文を直せる編集ツール。

**セーブ**
- クイックセーブ／ロード、続きから再開。ホームボタンやウィンドウの X で終了しても、そこまでの状態を自動で保存します(起動したばかりのゲームは3分たってから)。
- ロードする直前の状態も残します。間違えてロードしても **セーブ管理 > ロード前** から戻れます。
- ゲーム内でのセーブをディスクから取り出し、また入れることができます(**セーブ管理 > ディスク内のファイル**)。

**サウンド**
- FM · SSG · リズム · ADPCM · PCM86 · CD の音量をゲームごとに調整できます。
- MIDI はサウンドフォント(GM)と MT-32 / CM-32L をアプリ内で再生します。音源ファイルは同梱していません。**作品選択 > + 作品追加 > 音源ファイルの取り込み**でお持ちのサウンドフォント(`.sf2`)や MT-32 / CM-32L の ROM を選ぶと、正しいフォルダに入ります。

**画面**
- 整数倍表示、画面比率、CRT 効果。正方形に近い画面では表示位置も動かせます。
- 2画面機では下画面を操作パネルとして使うか、空けて攻略情報など別のアプリを表示できます。使わないときに下画面を消す焼き付き防止もあります。
- メニューの後ろに雪が降ります。**設定 > メニューとフォント > 背景エフェクト** で変更、またはオフにできます。

**操作とフォント**
- タッチボタンはドラッグで移動でき、大きさは設定で変えられます。マウスを使うゲームでは画面がトラックパッドになります。
- パッド・タッチ・キーボードに対応し、すべて割り当てを変更できます([操作(英語)](docs/controls.md))。
- メニューは日本語・英語・韓国語。お持ちの TTF/OTF を PC-98 フォントに変換して使えます。
- ゲームイメージと同じフォルダに同名の `.bmp`（PC-98 フォント BMP、anex86 形式 524,350 バイト）を置くと自動で使われます（`game.hdi` の横に `game.bmp`）。
- ゲームフォルダの中に `covers` フォルダを作り、ゲームのファイルと同じ名前の `.png` を入れると、情報欄にカバーとして表示されます（`game.hdi` なら `covers/game.png`）。
- `db` フォルダでは `my_games.ini` という名前のファイルが最後に読み込まれ、他より優先されます。

## よくある質問

<details><summary>ゲームが一覧に出ない</summary>

作品追加 > リスト更新 を押してください。別のフォルダに置いている場合は、作品追加 > ゲームフォルダ指定 でそのフォルダを選びます。
</details>

<details><summary>パッチを新しい版に替えたい。これまでのセーブは?</summary>

**ファイルを差し替える前に、先にセーブを取り出してください。** セーブを移さずに最初から始める場合は、この手順ではなく、新しい版を新しいフォルダに入れてください。前の版のセーブもそのまま残ります。

1. ゲームを選び、**セーブ管理 > ディスク内のファイル > 変わったものを全部取り出す** でセーブを取り出します。取り出したファイルの数が表示されます。**取り出したファイルがないときは、ここで止めてください。そのまま進めるとセーブが消えます。**
2. アプリを終了し、ゲームフォルダのディスクイメージを新しい版のファイルに差し替えます。ファイル名は前と同じにしてください。
3. アプリを起動し、**この作品 > ディスクを最初に（セーブ削除）** を選びます。ゲーム内のセーブが消え、新しい版のディスクに替わります。
4. もう一度 **ディスク内のファイル** を開き、1で取り出したものを入れます。
5. ゲームを **最初から** で起動し、ゲームの中でセーブを読み込んでください。移す前に作られた「続きから」は開かないでください。ディスクもそのときの状態に戻り、移したセーブが見えなくなります。

ファイルをもう差し替えていても、3を行う前ならセーブを取り出せます。このときは、前の版のものと思われるファイルが除かれます。ダイナソアのようにゲームのファイルの中にセーブするゲームでは、一覧でそのファイル（ダイナソアは`PROGRAM.HDM`）を選んで別に取り出してください。取り出したファイルを入れるとセーブは戻りますが、そのファイルも前の版に戻ります。
</details>

<details><summary>音が出ない・おかしい</summary>

この作品 > この作品設定 のサウンド > チャンネル音量 にある **FMボード応答** を変えてみてください。リズム音だけ出ない場合は、お持ちの `2608_bd/sd/top/hh/tom/rim.wav` を Windows は `res/rhythm/`、Android は `Kyuhachi/rhythm/` に入れてください(同梱していません)。
</details>

<details><summary>速すぎる・音声の場面で止まる</summary>

この作品設定 > 速度 で CPU 速度を変えます。CD 音声で止まる場合は上げてみてください。既知の例は[ゲーム別修正記録(英語)](docs/GAME_FIXES.en.md)にあります。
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
