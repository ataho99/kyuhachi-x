# Game database guide

[한국어](EXTRA_DB.md)

Where Kyuhachi X gets game titles and descriptions, and how to write your own. All you need is a text editor. Nothing here uses the internet.

## 1. Structure at a glance

```
database file (.ini)
 └─ one game = one [game:name] block
     ├─ what is shown      title · company · year · genre · patch · patch_by · desc …
     ├─ how it is matched  media_img = sha1 of the disk image
     └─ run settings       cycles · keys …  (used only with verified=1)
```

- The app does **not** look at file names. A game is recognised by the sha1 of its disk image, so renaming a file changes nothing.
- One different byte gives a different sha1. Each patched version of a game needs its own block.

## 2. Which file wins

Lower rows win when the same field appears twice.

| Order | File | Edit it? |
|---|---|---|
| 1 | `gamedb.ini` - run settings for some original games | No. Replaced when the app is updated |
| 2 | `gamedb_ko.ini` - 300 Korean-patched games, built in | No. Replaced when the app is updated |
| 3 | `db` folder inside your game folder | **Yes, put your files here** |
| 4 | `db` folder inside folders added with "Pick folder" | Yes |
| 5 | `db` folder in the app folder (Windows: next to `KyuhachiX.exe`) | Yes |
| 6 | `Kyuhachi/db` in Android shared storage | Yes |
| 7 | Titles and settings you changed inside the app | In the app |

- Any file name works as long as it ends in `.ini`. Files are read in name order and later ones win. A file named `my_games.ini` (any case) is moved to the very end and wins over the others.
- **An empty field never erases an earlier value.** To change only the description, write just `media_img` and `desc`.

Games found in none of these still get a name from `gamedb_nk.tsv`, a large list of original titles built into the Android app and the Windows zip.

## 3. Writing one game

```ini
; lines starting with a semicolon are notes
[game:my_sample]
title=예시 게임
title_en=Sample Game
title_jp=サンプル
company=Sample Soft
year=1994
genre=Adventure
patch=v1.0
patch_by=Someone
lang=ko
desc=One line of description, without line breaks.
media_img=0123456789abcdef0123456789abcdef01234567
```

| Field | Meaning | Notes |
|---|---|---|
| `[game:name]` | starts a block | must be unique within the file; never shown |
| `media_img` | sha1 of the disk image. **A block without it is ignored** | 40 characters, comma-separated for several disks. Any name starting with `media_` works, such as `media_fd1` |
| `title` | title | |
| `title_en` `title_jp` | English / Japanese title | used when the app runs in that language |
| `company` `year` `genre` | maker, year, genre | |
| `patch` `patch_by` | patch version and author | shown under the title |
| `lang` | language of the game | `ko` `jp` `en` or `cn`; sets the language badge and font |
| `desc` | description | one line; long text scrolls by itself |

- Save the file as **UTF-8**.
- `desc` may be up to 6,000 bytes, other fields 300 bytes, a file 8 MB. Longer fields are ignored.

## 4. Getting the sha1

- **Windows** (PowerShell): `Get-FileHash "game.hdi" -Algorithm SHA1`
- **Linux / macOS**: `sha1sum game.hdi` or `shasum game.hdi`

Upper-case letters are fine.

## 5. Seeing your changes

They apply at the next start, or right away with **Add game > Refresh list**. If nothing changes, check:

1. `media_img` matches the image you have now (patching it again changes the sha1)
2. the file is directly inside a `db` folder and ends in `.ini`
3. it is saved as UTF-8
4. you have not edited that title inside the app (your own edit wins)

## 6. Run settings (only for games you have tested)

Used only in blocks with `verified=1`.

| Field | Meaning | Example |
|---|---|---|
| `boot_drive` | boot drive | `A` (floppy), `C` (hard disk) |
| `cycles` | CPU speed | `4500` |
| `keys` `bootkeys` | keys pressed after start, as milliseconds:key | `15000:enter,17000:enter` |
| `font_kind` | kind of game font | `kr`, `jp` |
| `font` | font name | a name from the app's font list; no folder paths |
| `mouse` | game uses a mouse | `required`, `optional` |
| `never_map` | keys that must not be mapped to the pad | `STOP,HELP` |

Special settings are values only this game needs. The app asks once, at the first start.

| Field | Meaning |
|---|---|
| `special_cycles` | CPU speed for this game only |
| `special_segment_limits` | `0` relaxes the memory check |
| `special_note`, `special_note_en`, `special_note_jp` | one line saying why; shown when asking |

Screen and pad values go in their own blocks with the same name.

```ini
[override:my_sample]
ratio=0

[pad:my_sample]
o=mouse_left
x=mouse_right
sq=esc
```

Single buttons can be set too, such as `btn_a` or `btn_dpup` (for example `btn_dpup=kp8`). These are only the starting values for that game: a button the player has changed always wins.

Fields that touch files on your computer or raw emulator settings, such as disk paths, `autoexec` and `extra`, are not accepted.

## 7. Editor tool (browser page)

In the app's Tools tab, choose "Game DB Editor" to open `res\tools\db_editor.html` in your browser. It uses no network.

- Drop or pick a `.ini` file: games are listed on the left, fields on the right. Edit from title to description, then save to download the `.ini`. Untouched sections, comment lines, unknown keys and line endings are preserved byte for byte.
- Drop a disc image and its sha1 is computed in chunks (never loaded whole into memory). A known sha1 opens that game. Images never leave the page.
- Put the saved file in a game's `db` folder or the app folder's `db` folder, then run **Add Work > Refresh List** in the app (see section 2).
- Run settings are folded under "More", and `verified` is set only when you tick "I ran this game myself".

## 8. Generating files

If you have an ES-DE `gamelist.xml`, this script reads your game folder and writes `db/pack.ini` and `_sha1.tsv`, calculating every sha1 for you.

```
python3 tools/make_extra_db.py <game folder> <gamelist.xml>
```

`_sha1.tsv` is an optional table (tab-separated, first line is a header) that speeds up the first registration when it sits at the top of the game folder. An entry is ignored if the size differs or the image is newer than the table.

```
상대경로	크기	sha1
Sample Game.hdi	10479616	0123456789abcdef0123456789abcdef01234567
```
