# Bundled bitmap fonts

- `make_fonts.py` builds `res/fonts/kyuhachi_font.bmp` and `res/fonts/kr_tangba_bold.bmp` from Tangba 16, Tangba Mono 16 and GNU Unifont, byte for byte (checked with Pillow 12.3).
- `res/fonts/kyuhachi_font.fnt` and `kyuhachi_font_sbcs.fnt` are the menu font. Their Hangul and Latin were rasterized from Neodgm v1.601 in October 2026; on 2026-12-26 one row was opened inside the final consonants of 45 Hangul, and every other glyph was replaced with the ones `make_fonts.py` uses. `src/gensei_embed.h` holds the same two files (plus one zero byte each).
- `../not_shipped/` stops a build that contains anything listed in `not_shipped.tsv`. `not_shipped_glyphs.tsv` holds hashes of glyph cells only, no pictures. `same_by_chance.tsv` names the cells left out of it because a free font or a plain ruler line gives the same dots.

45 Hangul: 갛 겋 곯 굻 꼲 꿇 끊 끓 낳 넣 놓 닳 닿 덫 땋 떻 뚫 랗 렇 많 맣 멓 몇 뭏 및 빛 빻 싫 쌓 쓿 않 앓 얗 옇 옳 읗 잃 잖 쟎 좋 짢 찧 찮 챦 흖
