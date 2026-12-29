// 켜 본 게임 표의 PC-98 줄. name = 이름, find = 더 걸릴 낱말, text = 한 문장. 근거: 저장소의 docs/GAME_FIXES.md
window.KH_GAMES = (window.KH_GAMES || []).concat([
  { sys: "PC-98", find: "guynarock 가이나록R", name: { ko: "가이나록 R", en: "Guynarock R", ja: "Guynarock R" },
    text: { ko: "처음 실행할 때 나오는 창에서 「특별 설정 사용」을 선택하세요.", en: "When asked at the first start, choose “Use them”.", ja: "初回に聞かれたら「特別設定を使う」を選んでください。" } },
  { sys: "PC-98", find: "dokyusei doukyuusei dokyuusei wrestle angels trigger 레슬엔젤스", name: { ko: "동급생 · 레슬 엔젤스 · 트리거 시리즈", en: "Dokyusei, Trigger and Wrestle Angels series", ja: "同級生・トリガー・レッスルエンジェルスの各シリーズ" },
    text: { ko: "하나의 항목에 묶여 보이지 않던 게임이 목록에 표시됩니다.", en: "Games hidden behind a single entry now show in the list.", ja: "1行にまとまって抜けていたゲームが一覧に出ます。" } },
  { sys: "PC-98", find: "rusty", name: { ko: "러스티", en: "Rusty", ja: "ラスティ" },
    text: { ko: "숫자 키패드로 이동하는 게임입니다. 한글판은 십자키가 숫자 키패드로 기본 설정되어 있습니다.", en: "It walks with the numpad, so the D-pad is preset to it for the Korean version.", ja: "テンキーで歩くゲームなので、韓国語版は十字キーが最初からテンキーです。" } },
  { sys: "PC-98", find: "branmarker bran marker", name: { ko: "브란마커", en: "Branmarker", ja: "ブランマーカー" },
    text: { ko: "CPU 속도를 낮추면 음성이 나올 때 멈출 수 있으니 낮추지 마세요.", en: "Do not lower the CPU speed, or it can stop at voices.", ja: "音声で止まらないよう、CPU速度は下げないでください。" } },
  { sys: "PC-98", find: "eimmy amy", name: { ko: "에이미라고 부르지 마!", en: "Eimmy to Yobanaide", ja: "エイミーと呼ばないでっ" },
    text: { ko: "CPU 속도를 낮추면 음성이 나올 때 멈출 수 있으니 낮추지 마세요.", en: "Do not lower the CPU speed, or it can stop at voices.", ja: "音声で止まらないよう、CPU速度は下げないでください。" } },
  { sys: "PC-98", find: "policenauts 폴리스노츠", name: { ko: "폴리스너츠", en: "Policenauts", ja: "ポリスノーツ" },
    text: { ko: "하드디스크와 CD 이미지를 한 폴더에 넣으세요.", en: "Keep the hard disk and CD images in one folder.", ja: "ハードディスクとCDのイメージを同じフォルダに置いてください。" } },
  { sys: "PC-98", find: "gensei kitan disc saga", name: { ko: "환세희담", en: "Gensei Kitan", ja: "幻世喜譚" },
    text: { ko: "폴더에 이 게임의 디스크만 넣으세요.", en: "Keep only this game’s disks in its folder.", ja: "フォルダにはこのゲームのディスクだけを置いてください。" } },
  { sys: "PC-98", find: "kuro no danshou", name: { ko: "흑의 단장", en: "Kuro no Danshou", ja: "黒の断章" },
    text: { ko: "첫 효과음에서 멈추던 문제를 수정했습니다.", en: "The freeze at the first sound effect is fixed.", ja: "最初の効果音で止まる問題を直しました。" } }
]);
