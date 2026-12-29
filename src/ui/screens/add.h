#pragma once
/* screens/add.h -- S8a: S_ADD screen. Code moved unchanged from kh_ui.h (members of struct Ui, defined out of line). */
inline void Ui::d_add(Canvas & c) {
    titlebar(c, phr_("작품 추가"));
    rbox(c, 16, 24, 288, 224, WH, phr_("작품 추가"));
    bool hasgf = !gamefolder.empty();
    std::vector<std::string> n = { phr_("목록 갱신"), phr_("이미지 파일 고르기"), phr_("폴더 고르기"), phr_("게임 폴더 지정"), phr_("게임 폴더 다시 검색"), phr_("게임 폴더 해제"), phr_("방금 추가한 작품 언어 지정"), phr_("원판 후보 고르기"), phr_("목록 정리"), phr_("음원 파일 가져오기") };
    std::vector<bool> dm = { false, false, false, false, false, !hasgf, add_new.empty(), stem_targets().empty(), false, false };   /* K-353: 다시 검색은 게임 폴더가 정해지기 전에도 누를 수 있다 */
    items(c, 40, 44, 256, n, sel, 20, &dm);   /* K-156: 9줄 → K-187: 10줄(첫 줄 목록 갱신) */
    rbox(c, 320, 24, 304, 224, WH, phr_("인포메이션"));
    const int gfx = std::max(80, tw(phr_("게임 폴더")) + 12);   /* t672 (#656): 라벨이 길면 값 칸을 오른쪽으로 */
    text(c, 344, 44, phr_("게임 폴더"), CY, K);
    text(c, 344 + gfx, 44, hasgf ? fit(gamefolder, 304 - 24 - gfx - 16) : std::string(phr_("(없음)")), hasgf ? WH : GY, K);
    int yy = 72;
    if (!hasgf && khd::android_branch() && !khd::user_writable_flag()) { text(c, 344, yy, fit(phr_("파일 권한이 없어 게임을 찾을 수 없습니다. 앱 설정에서 모든 파일 접근을 허용하세요."), 304 - 48), CY, K); yy += 20; }   /* K-353 (K-368: 상자 밖으로 넘치지 않게) */
    if (add_log.empty()) text(c, 344, yy, phr_("아직 추가한 작품이 없습니다."), GY, K);
    for (size_t i = 0; i < add_log.size() && i < 8; i++) { text(c, 344, yy, fit(add_log[i], 304 - 48), i == 0 ? YL : WH, K); yy += 20; }
    static const char * dd[] = { phr_("등록 목록과 추가 DB(db 폴더)를 다시 읽습니다. 게임 폴더도 다시 훑습니다."), phr_("고른 이미지 파일들을 한 작품으로 등록합니다 (여러 장 가능)."), phr_("폴더 안의 이미지를 찾아 등록합니다. 하위 폴더는 작품마다 따로."), phr_("이 폴더를 켤 때마다 훑어 새 작품을 자동으로 등록합니다."), phr_("게임 폴더를 지금 다시 훑습니다."), phr_("게임 폴더 지정을 풀고 자동 등록을 멈춥니다 (등록된 작품은 남음)."), phr_("방금 추가한 작품마다 한글판 / 원판 일본어 / 자동을 고릅니다."), phr_("실행 파일 이름으로 원판을 못 정한 작품의 후보 3개 중에서 고릅니다."), phr_("작품 목록을 정리합니다: 목록에서 빼기 · 합치기 · 원본 없음 찾기 · 숨긴 작품 되살리기 (원본 파일은 건드리지 않습니다).") };
    if (sel == 9) desc(c, 264, 64, { phr_("고른 폴더에서 SoundFont·MT-32/CM-32L ROM·리듬 wav 를 찾아 앱 폴더에 넣습니다.") });
    else desc(c, 264, 64, { dd[sel < 9 ? sel : 0], phr_("형식은 확장자가 아니라 파일 머리로 판정합니다.") });
    helpline(c, phr_("↑↓:선택, ○:결정, ×:돌아가기"));
}
inline void Ui::k_add(UKey k, Act & a) {
    do {
            if (k == UK_OK) {
                if (sel == 9) { a.t = A_ADD; a.arg = 8; break; }   /* K-156: 음원 파일 가져오기 */
                if (sel == 8) { open_tidy(a); break; }   /* kx-clean: 목록 정리 */
                if (sel == 7) { if (!stem_targets().empty()) open_stem(); break; }   /* #L6 */
                if (sel == 6) { if (!add_new.empty()) open_lang(add_new, add_new_why, S_ADD); break; }   /* t44a (#494) */
                if (sel == 0) { a.t = A_ADD; a.arg = 5; break; }   /* K-187: 목록 갱신 */
                if (sel == 5 && gamefolder.empty()) break;   /* K-353: 다시 검색(4)은 폴더가 비어도 된다 */
                a.t = A_ADD; a.arg = sel - 1;
            } else if (k == UK_CANCEL) { go(S_PICK, 0); pick = (int)vis.size(); }
            break;
    } while (0);
}
