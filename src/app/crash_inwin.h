/* app/crash_inwin.h -- S9b: crash handlers, finish, spawn, in-window cycle. Moved unchanged from gensei_host.cpp lines 1993-2204 (as of t54t). Included in place; single translation unit. */
/* ------------------------------------------------------------------ misc */
#if defined(WIN32)
#include <dbghelp.h>
static void gh_dump_stubs(void);
/* r011b: 실패는 로그 파일로만 끝내지 않고 메시지 창으로 이유를 보인다(헤드리스 시험 실행은 제외) */
static void gh_msgbox(const char * utf8text) {
    if (gApp.headless) return;
    plat::msgbox_utf8(utf8text, 1, 1024);
}
static LONG WINAPI gh_seh(EXCEPTION_POINTERS * ep) {
    static volatile LONG busy = 0;
    if (InterlockedExchange(&busy, 1)) TerminateProcess(GetCurrentProcess(), 0xC5);
    EXCEPTION_RECORD * er = ep->ExceptionRecord;
    gh_log("CRASH code=%08lx addr=%p", (unsigned long)er->ExceptionCode, er->ExceptionAddress);
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
        gh_log("  access violation: %s address %p", er->ExceptionInformation[0] == 1 ? "write" : (er->ExceptionInformation[0] == 8 ? "exec" : "read"), (void *)er->ExceptionInformation[1]);
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, NULL, TRUE);
    CONTEXT ctx = *ep->ContextRecord;
    STACKFRAME64 sf; memset(&sf, 0, sizeof(sf));
    sf.AddrPC.Offset = ctx.Rip; sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Offset = ctx.Rsp; sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Offset = ctx.Rsp; sf.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 40; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, GetCurrentThread(), &sf, &ctx, NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL)) break;
        if (!sf.AddrPC.Offset) break;
        char sbuf[sizeof(SYMBOL_INFO) + 256]; SYMBOL_INFO * sym = (SYMBOL_INFO *)sbuf; memset(sym, 0, sizeof(SYMBOL_INFO));
        sym->SizeOfStruct = sizeof(SYMBOL_INFO); sym->MaxNameLen = 255;
        DWORD64 d64 = 0; DWORD d32 = 0; IMAGEHLP_LINE64 ln; memset(&ln, 0, sizeof(ln)); ln.SizeOfStruct = sizeof(ln);
        bool hs = SymFromAddr(proc, sf.AddrPC.Offset, &d64, sym) != 0;
        bool hl = SymGetLineFromAddr64(proc, sf.AddrPC.Offset, &d32, &ln) != 0;
        gh_log("  #%02d %p %s+0x%llx %s:%u", i, (void *)sf.AddrPC.Offset, hs ? sym->Name : "?", (unsigned long long)d64, hl ? ln.FileName : "", hl ? (unsigned)ln.LineNumber : 0u);
    }
    gh_dump_stubs();
    if (gApp.log) { fflush(gApp.log); }
    gh_msgbox(phr_("프로그램 내부에서 예기치 않은 오류가 났습니다.\n로그 폴더의 kyuhachi_log.txt 를 보내 주세요."));
    TerminateProcess(GetCurrentProcess(), 0xC5);
    return EXCEPTION_EXECUTE_HANDLER;
}
static LONG CALLBACK gh_veh(EXCEPTION_POINTERS * ep) {
    if (!gApp.traceexc || ep->ExceptionRecord->ExceptionCode != 0xE06D7363 || gApp.traceexc_n >= 6) return EXCEPTION_CONTINUE_SEARCH;
    gApp.traceexc_n++;
    gh_log("C++EXC #%d (E06D7363)", gApp.traceexc_n);
    HANDLE proc = GetCurrentProcess(); static bool symok = false;
    if (!symok) { SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS); SymInitialize(proc, NULL, TRUE); symok = true; }
    CONTEXT ctx = *ep->ContextRecord;
    STACKFRAME64 sf; memset(&sf, 0, sizeof(sf));
    sf.AddrPC.Offset = ctx.Rip; sf.AddrPC.Mode = AddrModeFlat; sf.AddrFrame.Offset = ctx.Rsp; sf.AddrFrame.Mode = AddrModeFlat; sf.AddrStack.Offset = ctx.Rsp; sf.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 28; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, GetCurrentThread(), &sf, &ctx, NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL)) break;
        if (!sf.AddrPC.Offset) break;
        char sbuf[sizeof(SYMBOL_INFO) + 256]; SYMBOL_INFO * sym = (SYMBOL_INFO *)sbuf; memset(sym, 0, sizeof(SYMBOL_INFO)); sym->SizeOfStruct = sizeof(SYMBOL_INFO); sym->MaxNameLen = 255;
        DWORD64 d64 = 0; DWORD d32 = 0; IMAGEHLP_LINE64 ln; memset(&ln, 0, sizeof(ln)); ln.SizeOfStruct = sizeof(ln);
        bool hs = SymFromAddr(proc, sf.AddrPC.Offset, &d64, sym) != 0; bool hl = SymGetLineFromAddr64(proc, sf.AddrPC.Offset, &d32, &ln) != 0;
        gh_log("  #%02d %s+0x%llx %s:%u", i, hs ? sym->Name : "?", (unsigned long long)d64, hl ? ln.FileName : "", hl ? (unsigned)ln.LineNumber : 0u);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static DWORD WINAPI gh_boxkiller(LPVOID) {
    for (;;) {
        plat::sleep_ms(200);
        if (plat::close_window_titled("E_Exit")) { gApp.eexit_seen = true; if (gApp.log) { fprintf(gApp.log, "HOST E_Exit message box closed by watchdog\n"); fflush(gApp.log); } }
    }
    return 0;
}
/* S9e-N 2: install crash handlers and watchdog in one function; callers carry no OS names */
static void gh_crash_install(void) {
    SetUnhandledExceptionFilter(gh_seh); AddVectoredExceptionHandler(1, gh_veh);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    CreateThread(NULL, 0, gh_boxkiller, NULL, 0, NULL);
}
#else
static void gh_crash_install(void) {}   /* non-Windows: nothing to install */
#endif

static void gh_dump_stubs(void) {
    FILE * f = NULL;
    std::string p = gApp.outdir + "\\stub_calls.txt";
    f = fopen(p.c_str(), "w");
    if (!f) return;
    int n = gensei_stub_n, called = 0;
    for (int i = 0; i < n; i++) if (gensei_stub_counts[i]) { fprintf(f, "%u\t%s\n", gensei_stub_counts[i], gensei_stub_names[i]); called++; }
    fprintf(f, "# stubs total=%d called=%d\n", n, called);
    fclose(f);
}

static void Gh_Null_Init(Section *) {}

/* K-041R-s1: 메뉴→게임 진입 때 입력 큐 비우기. 진입 직후 1줄 로그.
 * 터치(kd 대기열·눌림) · 키보드(kbov·tlay 눌림·래치) · SDL 이벤트 큐를 함께 비운다.
 * 이미 비우는 곳(menu_boot.h gh_menu_run 앞부분)은 메뉴 열림 때, 여기는 메뉴에서 게임을 골라
 * 들어갈 때라 위치가 다르다. 중복 해제는 넣지 않는다(각 release는 1회씩만). */
static void gh_input_flush_entry(const char * why) {
    kbov::release_all();
    tlay::release_all();
    SDL_PumpEvents();
    {
        static const Uint32 fl_[] = { SDL_KEYDOWN, SDL_KEYUP, SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP, SDL_MOUSEMOTION,
            SDL_FINGERDOWN, SDL_FINGERUP, SDL_FINGERMOTION,
            SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLERBUTTONUP, SDL_CONTROLLERAXISMOTION,
            SDL_JOYBUTTONDOWN, SDL_JOYBUTTONUP, SDL_JOYAXISMOTION, SDL_JOYHATMOTION };
        for (size_t i = 0; i < sizeof(fl_) / sizeof(fl_[0]); i++) SDL_FlushEvent(fl_[i]);
    }
#if defined(__ANDROID__)
    { std::lock_guard<std::mutex> lk(kd::g_mx); kd::g_q.clear(); for (int i = 0; i < 10; i++) kd::g_own[i].on = false; kd::g_strip_dn = -1; kd::g_l_dn = kd::g_r_dn = kd::g_pad_dn = false; kd::g_dirty = true; }
#endif
    int kr = 0, tr = 0;
    for (int i = 0; i < 160; i++) if (kbov::g_pressed[i] || kbov::g_latch[i]) kr++;
    for (int i = 0; i < 8; i++) if (tlay::g_p[i].act) tr++;
    gh_log("K041R-S1 input-flush %s kbov_resid=%d tlay_resid=%d", why ? why : "-", kr, tr);
}

/* dump + hard exit: the extracted modules are not built to be torn down (skip static/Config destructors) */
#if defined(__ANDROID__)
#include <unistd.h>   /* 주의: 안드 빌드 -I$ANA/vs 의 빈 그림자(vs/unistd.h, 내용 empty)가
                       * NDK 진짜 unistd.h 를 가리므로 syscall/_exit C 선언이 안 들어온다 */
#include <sys/syscall.h>   /* 그림자 없음 → SYS_exit_group(__NR_exit_group) 정상 정의 */
/* K-038d3: 안드 _exit 스텁 회피. 빌드 shim(build/<TAG>_and/shim/kh_shim.h:36)이
 * void _exit(int)를 extern "C" 밖에서 선언해 C++ 이름(_Z5_exiti)으로 링크되고
 * 빈 스텁(stubs_gen.S:673-675)에 연결돼 프로세스가 남는다. 진짜 unistd.h의
 * extern "C" 선언은 위 빈 그림자에 가려져 보이지 않는다. 종료는 커널에 직접
 * 요청한다(syscall exit_group). 윈도 분기는 기존 _exit 그대로. */
/* perfdiag.h:16 선례 — syscall 실체는 Bionic 에 있고 unistd.h 가 비어 있으므로 직접 선언 */
extern "C" long syscall(long, ...) __asm__("syscall");
static void kh_hard_exit(int rc) {
    syscall(SYS_exit_group, rc);
    for (;;) { }   /* 복귀 방지 — exit_group은 복귀하지 않는다 */
}
#endif
static void gh_ibm_sync(void);
static void gh_finish(int rc) {
    gh_ibm_sync();
    gh_log("exit rc=%d frames=%llu", rc, gApp.frames);
    kh88_stop88();	/* K-359: flush/close 88 engine disk writes before the hard exit below */
    unsigned fz0_ = SDL_GetTicks();   /* K-038d: 끝내기 잔류 위치 특정용 단계 시각 */
#ifdef KH_USE_FLUIDSYNTH
#if defined(_WIN32)   /* K-173: 게임 종료 — 열린 외부 장치 음 걸림 없게 */
    { extern void kh_midi_all_notes_off(void); kh_midi_all_notes_off(); }
#endif
    { extern void kh_midi_log_count(void); kh_midi_log_count(); } /* K-018c: 종료 시 입구 계수 1줄 */
#endif
    /* K-037: 정상 종료(rc=0, 사용자가 끝내기 확인) 때는 재기동하지 않는다 — spawn 은 메뉴·다음 단계 요청 때만(plat::spawn→안드 kha_relaunch_c), 여기서는 호출 없음 */
    if (gApp.stage_go) { gApp.stage_go = false; gh_log("T37 finish: stage_go -> spawn next"); gh_spawn_stage(gApp.stage_next); }   /* t49a (#845): 다음 단계 = 새 프로세스 */
    if (!gApp.headless && gApp.wm_dirty) { gApp.wm_dirty = false; ui::settings_save(gApp.ui_, gApp.cfgpath); }
    gh_log("T37 finish: cache save");   /* K-037: 「exit」 뒤 프로세스가 남으면 이 줄 뒤(저장·덤프·_exit) 중 어디서 멈췄는지 로그로 가름 */
    gApp.shacache.save();
    gh_log("T37 finish step sha-saved +%ums", SDL_GetTicks() - fz0_);   /* K-038d */
    if (!gApp.headless && gApp.boot_tick && gh_play_commit()) ui::settings_save(gApp.ui_, gApp.cfgpath);
    gh_log("T37 finish: stubs dump");
    gh_dump_stubs();
    gh_log("T37 finish step stubs-dumped +%ums", SDL_GetTicks() - fz0_);   /* K-038d */
#if defined(__ANDROID__)
    if (g_kha_relaunch_ok) { gh_log("T37 finish: keep next_args (K-050 relaunch intent)"); }   /* K-050: kha_relaunch_c 성공 뒤 gh_finish 는 삭제 건너뜀 */
    else {
    gh_log("T37 finish: consume next_args (clean quit leaves no stale relaunch intent)");
    { const char * ip = SDL_AndroidGetInternalStoragePath(); if (ip && *ip) { std::string p = std::string(ip) + "/next_args.txt"; remove(p.c_str()); } }
    gh_log("T37 finish step nextargs-consumed +%ums", SDL_GetTicks() - fz0_);   /* K-038d */
    }
    /* K-038d2: nextargs 뒤 단계 로그(가람용) — 로그를 닫기 전에 남겨야 파일에 남는다.
     * 이 네이티브 경로는 SDL_Quit·오디오 닫기·fluid 종료·atexit를 따로 부르지 않고 _exit로 끝낸다.
     * pid가 아래 줄들 뒤에도 살아 있으면 네이티브 밖(자바 Activity) 문제. */
    gh_log("T37 finish step K038d2 sdl-quit-skipped(native _exit path) +%ums", SDL_GetTicks() - fz0_);
    gh_log("T37 finish step K038d2 audio-close-skipped +%ums", SDL_GetTicks() - fz0_);
    gh_log("T37 finish step K038d2 fluid-close-skipped +%ums", SDL_GetTicks() - fz0_);
    gh_log("T37 finish step K038d2 atexit-none +%ums", SDL_GetTicks() - fz0_);
    if (gApp.log) { fflush(gApp.log); }
    fflush(NULL);
    gh_log("T37 finish step K038d2 flushed +%ums", SDL_GetTicks() - fz0_);
    if (rc == 0) {
        /* K-038d2: rc=0 정상 종료는 여기서 확실히 끝낸다. KhPhoenix 재기동은 위 stage_go 때만 spawn하므로 기존 조건 유지. 안드 분기 안, 윈도 불변 */
        gh_log("T37 finish step K038d2 android-hard-exit +%ums", SDL_GetTicks() - fz0_);
        if (gApp.log) { fflush(gApp.log); fclose(gApp.log); gApp.log = NULL; }
        fflush(NULL);
        kh_hard_exit(0);   /* K-038d3: _exit는 빈 스텁(_Z5_exiti)이라 아무것도 안 함 */
    }
    gh_log("T37 finish step K038d2 continue-common rc=%d +%ums", rc, SDL_GetTicks() - fz0_);
#endif
    if (gApp.log) { fflush(gApp.log); fclose(gApp.log); gApp.log = NULL; }
    fflush(NULL);
    gh_log("T37 finish step pre-exit +%ums", SDL_GetTicks() - fz0_);   /* K-038d: 이 줄 뒤에는 로그가 나올 수 없음(_exit) */
    gh_log("T37 finish: _exit");   /* 이 줄 뒤에는 로그가 나올 수 없음(_exit) — 토르에서 이 줄 뒤 프로세스가 남으면 네이티브 밖(자바 Activity) 문제 */
#if defined(WIN32)
    if (rc >= 2 && rc <= 4) gh_msgbox(rc == 2 ? (gApp.errmsg.empty() ? std::string(phr_("게임 디스크 이미지를 열 수 없습니다.\nimg 폴더에 이미지가 있는지 확인해 주세요. (자세한 내용: logs 폴더의 kyuhachi_log.txt)")) : gApp.errmsg + phr_("\n(자세한 내용: logs 폴더의 kyuhachi_log.txt)")).c_str()
                                   : phr_("실행 중 오류로 종료했습니다.\n(자세한 내용: logs 폴더의 kyuhachi_log.txt)"));
    else if (gApp.eexit_seen) gh_msgbox(phr_("에뮬레이터 내부 오류로 종료했습니다.\n(자세한 내용: logs 폴더의 kyuhachi_log.txt)"));
#endif
#if defined(__ANDROID__)
    kh_hard_exit(rc);   /* K-038d3: _exit는 빈 스텁(_Z5_exiti)에 걸리므로 syscall로 종료 */
#else
    _exit(rc);
#endif
}

/* ---- t51a (#878 묶음 2): 창 안 전환. 일시정지 메뉴의 「다음 단계」·「메인 메뉴로」 를 창·프로세스 그대로 처리한다.
   흐름: RunMachine 을 빠져나온 직후(에뮬이 안 도는 때) 정리 → 「불러오는 중」 → (메인 메뉴면 같은 창에서 gh_ui_main) → 새 프로필 읽기·범위 판정 → 디스크 다시 연결 →
   원본 reboot 순서(CPU_Snap_Back_To_Real_Mode · CPU_Snap_Back_Forget · VM_EVENT_RESET · MAPPER_ReleaseAllKeys/LosingFocus · VM_EVENT_RESET_END) → main 이 RunMachine 을 다시 부른다.
   실패(디스크 연결 · 프로필 · 범위 밖 · 예외 · 8초 부팅 신호 없음)는 현행 재실행 경로(gh_spawn_stage / gh_spawn_menu / gh_spawn_game + gh_finish 의 _exit)로 폴백 - 새 창을 만들기 전에 이 프로세스가 끝나므로 창은 늘 하나. */
/* K-413: a file started directly is in the list of this run only. A new process does not know its id ("unknown profile", back to the home screen): give it the file */
static std::string gh_spawn_what(const std::string & id) {
    { const std::string p = gh_direct_path(id); if (!p.empty()) return "--gamefile \"" + aw::sys_from_ini(p) + "\""; }
    return "\"" + id + "\"";
}
static void gh_spawn_game(const std::string & id, const std::string & entry, int resume) {   /* 메뉴에서 고른 작품을 새 프로세스로(폴백 전용) */
    std::string exe = plat::exe_path();
    std::string cmd = "\"" + exe + "\" " + gh_spawn_what(id) + " --noboot"; if (!entry.empty()) cmd += " --entry \"" + aw::u8_to_acp(entry) + "\""; if (resume > 0) cmd += " --resume " + std::to_string(resume); cmd += gh_spawn_win();
    unsigned long perr = 0;
    if (plat::spawn(exe, cmd, gApp.exedir, &perr)) { gh_log("spawn game OK: %s", cmd.c_str()); }
    else gh_log("spawn game FAIL err=%lu", (unsigned long)perr);
}
/* K-184 #9: 창 안 전환이 안 되는 FE 목표(미등록 직접 경로·HDD·CD·설정 다름)는 정상 종료 뒤 새 프로세스로.
 * 세이브·디스크 작업 사본이 깨지지 않게 gh_play_commit+fflush를 먼저 한다(cycle 본문과 같은 순서). */
static void gh_fe_fallback(void) {
    gh_play_commit(); if (!gApp.headless) ui::settings_save(gApp.ui_, gApp.cfgpath);
    kbov::release_all(); fflush(NULL);
    std::string exe = plat::exe_path(), entry = prof::g_entry_req, cmd;
    if (!gApp.inw_sel_id.empty()) {
        cmd = "\"" + exe + "\" " + gh_spawn_what(gApp.inw_sel_id);
        if (!entry.empty()) cmd += " --entry \"" + aw::u8_to_acp(entry) + "\"";
    } else {
        cmd = "\"" + exe + "\" --gamefile \"" + aw::u8_to_acp(gApp.fe_direct) + "\"";
        if (!entry.empty()) cmd += " --entry \"" + aw::u8_to_acp(entry) + "\"";
    }
    cmd += gh_spawn_win(); if (gApp.headless) cmd += " --headless";   /* K-184: 시험 자동화(헤드리스 부모)가 창을 띄우는 자식을 낳지 않게 */
    unsigned long perr = 0;
    if (plat::spawn(exe, cmd, gApp.exedir, &perr)) gh_log("FE fallback spawn OK: %s", cmd.c_str());
    else gh_log("FE fallback spawn FAIL err=%lu cmd=%s", (unsigned long)perr, cmd.c_str());
}
static bool gh_font_switch();   /* main_core.h, K-420 */
static std::string gh_conf_sig(const GProfile & p) {   /* 시작 때 한 번만 코어 설정에 들어가는 프로필 값(cycles · 글꼴 경로 · extra · sound). 다르면 같은 창 재부팅으로 못 바꾸므로 폴백 */
    auto kv = [&](const char * k) { auto it = p.kv.find(k); return it == p.kv.end() ? std::string() : it->second; };
    return p.cycles + "|" + p.font + "|" + p.extra + "|" + kv("sound");   /* K-362: font_kind 는 빼고 — 자동 판정값이라 작품마다 달라 창 안 전환이 늘 폴백됐고, 글꼴은 gh_font_switch 가 파일 이름으로 견준다(K-421)(main_core.h) */
}
static bool gh_prof_isdos(const GProfile & p) {
    bool dosfd = p.kv.count("dosfd") && p.kv.at("dosfd") == "1" && (p.disk[0] != NULL || p.disk[1] != NULL) && p.disk[2] == NULL && p.disk[3] == NULL;
    return dosfd || (p.disk[0] == NULL && p.disk[1] == NULL && p.disk[2] == NULL && p.disk[3] == NULL && !p.cd.empty());
}
static unsigned long long gh_mem_ws(void) {   /* 작업 집합(바이트). psapi 링크 없이 kernel32 의 K32GetProcessMemoryInfo 를 찾아 쓴다 */
    return plat::working_set_bytes();
}
static void gh_inwin_stat(const char * tag) {   /* 시험 판정용: 프로세스 ID · 창 핸들 · 핸들 수 · 메모리 · 창 크기/전체화면/맞춤/셰이더/배속/패드 */
    unsigned long hc = plat::handle_count(); int ww = 0, wh = 0; unsigned fl = 0; if (gApp.win) { SDL_GetWindowSize(gApp.win, &ww, &wh); fl = SDL_GetWindowFlags(gApp.win); }
    gh_log("INWIN %s pid=%lu win=%p glctx=%p handles=%lu ws=%lluKB boot_n=%d inwin_n=%d size=%dx%d fs=%d fit=%d shader=%d boost=%d joys=%d fb=%dx%d", tag, (unsigned long)plat::process_id(), (void *)gApp.win, (void *)gApp.glctx, (unsigned long)hc, gh_mem_ws() / 1024ull, gApp.boot_n, gApp.inwin_n, ww, wh, (fl & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP ? 1 : 0, (int)gApp.fit, (int)gApp.shader, (int)gApp.boost_on, SDL_NumJoysticks(), gApp.fbw, gApp.fbh);
}
static bool gh_inwin_loading(unsigned ms) {   /* 검은 화면 + 「불러오는 중」 한 줄. true = 도중에 창 닫기 요청 */
    if (gApp.headless || !gApp.use_gl) return false;
    static uint32_t buf[640 * 400]; ov::Canvas c = { buf, 640, 400 }; bool quit = false; unsigned t0 = SDL_GetTicks();
    std::string s = phr_("불러오는 중..."); int x = (640 - ov::tw(s)) / 2; if (x < 0) x = 0;
    do {
        SDL_Event e; while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) quit = true; else gh_wm_hotkey(e); }
        gh_wm_poll();
        c.rect(0, 0, 640, 400, ov::K); ov::text(c, x, 192, s, ov::WH, ov::K);
        gh_publish(buf, 640, 400);
        if (gApp.inwin_testfail == "shot" && SDL_GetTicks() - t0 > 200u) { static int shot_n = 0; if (shot_n < 99) { char pp[1024]; snprintf(pp, sizeof pp, "%s\\inwin_loading_%02d.png", gApp.outdir.c_str(), shot_n++); gh_png(pp, buf, 640, 400); gh_log("INWIN loading 화면 저장 %s", pp); } t0 -= 100000u; }   /* 시험: 불러오는 중 화면 1장 저장(그 뒤 바로 끝냄) */
        SDL_Delay(16);
    } while (!quit && SDL_GetTicks() - t0 < ms);
    return quit;
}
/* true = 같은 창에서 다시 부팅 준비 끝(main 이 RunMachine 재진입) · false = 폴백 준비를 마침(main 이 gh_finish) */
#ifdef KH_USE_FLUIDSYNTH
void kh_midi_clear_mem(void); /* K-085: 새 게임 시작 시 기억 비우기 (정의는 midi/kh_midi.cpp) */
#endif
static bool gh_inwin_cycle(void) {
    int kind = gApp.inwin_req; gApp.inwin_req = 0; bool tmo = gApp.inwin_timeout; gApp.inwin_timeout = false; gApp.inwin_wait = false;
    auto fail = [&](const std::string & w) -> bool {
        gh_log("STAGE 창 안 전환 실패(%s) → 재실행 (종류=%d)", w.c_str(), gApp.inw_kind);
        if (gApp.inw_kind == 2) { if (gApp.inw_menu_pick) gh_spawn_game(gApp.inw_sel_id, prof::g_entry_req, gApp.resume_slot); else gh_spawn_menu(); }
        else if (gApp.inw_kind == 3) { gh_fe_fallback(); }   /* K-184 #9: FE 목표를 새 프로세스로 */
        else { gApp.stage_next = gApp.inwin_target; gApp.stage_go = true; }
        return false; };
    if (tmo) return fail("부팅 신호가 8초 안에 없음");
    gApp.inw_kind = kind; gApp.inw_menu_pick = false;
    try {
        gh_inwin_stat(kind == 2 ? "전환 시작(메인 메뉴)" : "전환 시작(다음 단계)");
        if (gApp.ui_.g.zzdiag) gh_log("INWIN rms 이전 구간 samples=%llu rms=%.2f", gensei_out_n, gensei_out_n ? sqrt(gensei_out_sumsq / (double)gensei_out_n) : 0.0);   /* v076zz14-5257: OUTRMS 계열 — 끔이면 0줄(아래 sumsq/n 리셋은 전환 동작이라 유지) */
        { unsigned nw = SDL_GetTicks(); if (gApp.boot_tick) gApp.inj_base += nw - gApp.boot_tick; gApp.inj_stamp = nw | 1u; gApp.boot_tick = 0; }   /* 시험 inject 시계는 전환을 건너 이어 간다(제품 동작 무관) */
        gh_play_commit(); if (!gApp.headless) ui::settings_save(gApp.ui_, gApp.cfgpath);
        kbov::release_all(); fflush(NULL);   /* 디스크 작업 사본에 쓰던 내용을 먼저 내보낸다(새 연결이 같은 파일을 다시 열기 때문) */
        std::string sel_id = gApp.pid;
        if (kind == 2) {
            std::string chosen; bool nb = gApp.noboot; gApp.noboot = true; gApp.quit = false; gApp.resume_slot = 0; prof::g_entry_req.clear();
            bool ok = gh_ui_main(chosen); gApp.noboot = nb;
            if (!ok) { gh_log("ui: quit (창 안 메인 메뉴)"); gh_finish(0); }
            sel_id = chosen; gApp.inw_sel_id = chosen; gApp.inw_menu_pick = true;
            gh_log("INWIN 메인 메뉴에서 고름: '%s' 항목='%s' resume=%d", chosen.c_str(), prof::g_entry_req.c_str(), gApp.resume_slot);
            gh_input_flush_entry("inwin-menu-pick");   /* K-041R-s1: 메뉴→게임 진입 입력 큐 비우기 */
        } else if (kind == 3) {   /* K-184 #9: 프론트엔드 전환 — 실행 중 게임을 정상 종료 경로로 내리고 목표를 켠다 */
            if (!gApp.inw_sel_id.empty()) sel_id = gApp.inw_sel_id;
            else if (gApp.fe_direct.empty()) return fail("FE empty target");
            prof::g_entry_req = gApp.inwin_target;
            gh_log("FE switch kind=3 target='%s' entry='%s'", sel_id.c_str(), prof::g_entry_req.c_str());
        } else prof::g_entry_req = gApp.inwin_target;
        GProfile np; if (!gh_profile(gApp.fe_direct.empty() || kind != 3 ? sel_id : gApp.fe_direct, np)) return fail("프로필 읽기");
        if (kind == 3 && !gApp.fe_direct.empty()) {   /* K-184: 미등록 직접 경로 — 임시 항목을 달아 슬롯·제목·교체 목록이 따라오게 */
            std::string did = gh_direct_entry(gApp.fe_direct);
            for (size_t i = 0; i < gApp.ui_.games.size(); i++) if (gApp.ui_.games[i].id == did) gApp.cur_game = (int)i;
            sel_id = did;
        }
        if (gApp.dosmode || gApp.dosfd) return fail("지금 내장 DOS/CD 부팅(범위 밖)");
        if (gApp.demo) return fail("--demo 시작(범위 밖)");
        if (gh_prof_isdos(np)) return fail("다음이 내장 DOS/CD 부팅(범위 밖)");
        if (gApp.cdguest || !np.cd.empty()) return fail("게스트 CD 장착 작품(범위 밖)");   /* K-137: 리셋이 IDE 를 새로 만들어 CD 가 빠진다 -> 프로세스 재실행 */
        bool samegame = (kind == 1) && (sel_id == gApp.pid);   /* K-041c: 「게임 재시작」은 같은 작품·같은 항목 재부팅 — HDD(C/D)도 같은 디스크 재연결이면 허용(메뉴 확인 「예」·토큰 공통) */
        if (sel_id != gApp.pid) return fail("다른 게임");   /* K-421: resetting the machine in the same window leaves things of the last game behind; Dead of the Brain -> Daikoukai Jidai hung (INT 1 without end) */
        if (!samegame) {
            if (np.disk[2] || np.disk[3] || gApp.prof_.disk[2] || gApp.prof_.disk[3] || imageDiskList[2] || imageDiskList[3]) return fail("HDD 칸 있음(범위 밖)");
            if (!np.disk[0] && !np.disk[1]) return fail("부팅 가능한 디스크 없음");
            if (np.bootletter != 'A' && np.bootletter != 'B') return fail("부팅 드라이브가 A/B 가 아님");
            for (int i = 0; i < 2; i++) if (imageDiskList[i] && !np.disk[i]) return fail("다음 항목의 칸이 지금보다 적음");
        } else {
            if (!np.disk[0] && !np.disk[1] && !np.disk[2] && !np.disk[3]) return fail("부팅 가능한 디스크 없음");
            if (np.bootletter < 'A' || np.bootletter > 'D') return fail("부팅 드라이브가 A-D 가 아님");
        }
        if (gh_conf_sig(np) != gh_conf_sig(gApp.prof_)) { std::string cs_now_ = gh_conf_sig(gApp.prof_), cs_next_ = gh_conf_sig(np); return fail("코어 설정(cycles·글꼴경로·extra·sound)이 지금과 다름 now=[" + cs_now_ + "] next=[" + cs_next_ + "]"); }   /* K-362: 어느 칸이 다른지 로그에 남긴다 */
        if (gApp.inwin_testfail == "attach") return fail("시험 주입: 디스크 연결 실패");
        if (gh_inwin_loading(450)) { gh_log("창 닫기 요청(전환 중)"); gh_finish(0); }
        gApp.prof_ = np; gApp.pid = sel_id;
        for (size_t i = 0; i < gApp.ui_.games.size(); i++) if (gApp.ui_.games[i].id == sel_id) gApp.cur_game = (int)i;
        if (!gApp.imgdir_given && !gApp.prof_.imgdir.empty()) gApp.imgdir = gApp.prof_.imgdir;
        gApp.disks.clear(); for (int i = 0; i < 4; i++) gApp.disk_ix[i] = -1;
        { bool tgt88_ = kh88_pc88_mode();   /* K-362: 전환 목표가 PC-88 이면 PC-98 게스트에는 그 디스크를 걸지 않는다(88 부트섹터를 98이 부팅하면 죽는다) — 자는 게스트용 sleep 이미지로 대신하고 엔진은 시작 때 켠다 */
          for (int i = 0; i < (samegame ? 4 : 2); i++) if (gApp.prof_.disk[i] && !(gApp.noB && i == 1)) { if (tgt88_ && i < 2) { if (!kh88_attach_sleep(i)) return fail("sleep 이미지 연결 실패"); } else if (!gh_attach(i, gApp.prof_.disk[i])) return fail(std::string("디스크 연결 실패: ") + gApp.prof_.disk[i]); } }   /* K-041c: 같은 작품 재시작은 C/D(HDD)도 다시 연결 */
        if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) gh_rebuild_fds(gApp.prof_, gApp.ui_.games[gApp.cur_game]);
        { auto mk = gApp.prof_.kv.find("mouse"); gApp.mouse_game = (mk != gApp.prof_.kv.end() && !mk->second.empty() && mk->second != "none") || !gApp.amouse.empty(); gh_log("mouse: 이 작품의 마우스 = %s (창 안 전환)", mk == gApp.prof_.kv.end() ? "(미지정)" : mk->second.c_str()); }
        gh_apply_profile_input(gApp.prof_);
        gh_apply_touch_input(false);   /* t859-K: 부팅 때 저장된 터치 배치 로드(기본값이면 t858과 동일) */
        gApp.ui_.cur = gApp.cur_game;
        if (gApp.cur_game >= 0 && gApp.cur_game < (int)gApp.ui_.games.size()) {
            gh_refresh_game_slots(gApp.cur_game); gh_apply_settings(gApp.ui_.effective(gApp.cur_game), false);
            if (gApp.win) SDL_SetWindowTitle(gApp.win, gh_window_title(gApp.ui_.games[gApp.cur_game], gApp.titlelegacy).c_str());
        }
        if (!gh_font_switch()) return fail("글꼴이 다름");
        gh_stage_init();
#if defined(_WIN32) && defined(KH_USE_FLUIDSYNTH)   /* K-173: 같은 창 재시작 — 이전 곡 음 걸림 없게 */
        kh_midi_all_notes_off();
#endif
        kh_midi_clear_mem(); /* K-085: 새 게임 시작 시 SysEx·채널 기억 비우기 */
        if (kind == 1) gh_input_flush_entry("inwin-next-stage");   /* K-041R-s1: 인게임 리셋 진입 입력 큐 비우기 · K-041b: 「게임 재시작」 확인 뒤 같은 항목 재부팅도 이 경로(kind==1) */
        if (gApp.inwin_testfail == "throw") throw std::runtime_error("시험 주입: 예외");
        /* 원본 reboot 순서 (sdlmain.cpp L10601~10628) */
        void CPU_Snap_Back_To_Real_Mode(); void CPU_Snap_Back_Forget(); void MAPPER_ReleaseAllKeys(); void MAPPER_LosingFocus(void);
        CPU_Snap_Back_To_Real_Mode(); CPU_Snap_Back_Forget();
        { void CPU_SetCPL(Bitu); CPU_SetCPL(0); }   /* K-137: EMM386(V86, cpl 3) 상태로 재부팅하면 트리플 폴트 */
        DispatchVMEvent(VM_EVENT_RESET);
        MAPPER_ReleaseAllKeys(); MAPPER_LosingFocus();
        /* 호스트 쪽 부팅 상태 되돌림(설계 §4) */
        gApp.boot_tick = 0; tlay::g_show = 0; gApp.pon_tick = SDL_GetTicks() | 1u; gApp.pon_pic = PIC_Ticks; g_auto_own_.clear();   /* K-421: a fresh start of the game: its automatic save is again the one from before */ gApp.loading = true;
        gApp.next_bk = 0; gApp.bk_started = false; gApp.bk_t = 0; gApp.bk_paused = false; gApp.bk_last = SDL_GetTicks(); gApp.bkp_a = gApp.bkp_b = false;
        gApp.next_key = 0; gApp.play_last = 0; gApp.menu_open = false; gApp.key_down = KBD_NONE; gApp.swap_done = false; kbov::wake();
        gensei_out_sumsq = 0.0; gensei_out_n = 0ull;
        gApp.quit = false; gApp.boot_n++; gApp.inwin_n++;
        DispatchVMEvent(VM_EVENT_RESET_END);
        kh_vm_est_reset();   /* K-184 #13: 전환 뒤 커서 추정 리셋 */
        pwr::on_game_start();   /* C1R3: same-window start fades */
        gApp.inwin_wait = true; gApp.inwin_t0 = SDL_GetTicks();
        gh_log("STAGE 창 안 전환: 같은 창에서 리셋 n=%d 작품='%s' 항목='%s' A=%s B=%s C=%s D=%s", gApp.inwin_n, sel_id.c_str(), prof::g_entry_req.c_str(), gApp.prof_.disk[0] ? gApp.prof_.disk[0] : "-", gApp.prof_.disk[1] ? gApp.prof_.disk[1] : "-", gApp.prof_.disk[2] ? gApp.prof_.disk[2] : "-", gApp.prof_.disk[3] ? gApp.prof_.disk[3] : "-");   /* K-041c: HDD 재시작 근거(C/D 표시) */
        gh_inwin_stat("리셋 직후");
        return true;
    } catch (const std::exception & ex) { return fail(std::string("예외 ") + ex.what()); }
    catch (...) { return fail("예외"); }
}
