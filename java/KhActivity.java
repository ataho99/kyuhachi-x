package org.libsdl.app;

import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.system.Os;
import android.util.Log;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

// t16: SDLActivity subclass wiring internal-storage config location.
// (a) HOME/XDG_CONFIG_HOME/XDG_DATA_HOME -> getFilesDir() before super.onCreate
// (b) copy assets/dosbox-x.conf to <files>/dosbox-x/dosbox-x.conf (+dosbox.conf) only if absent
// (c) super.onCreate
public class KhActivity extends SDLActivity {
    private static final String TAG = "KhActivity";

    // v076zc #4028: 물리 뒤로가기(키보드 계열 장치) = 앱 종료 대신 SDL 키(AC_BACK)로 넘겨 게임 중 메뉴를 열고 닫는다. 패드(게임패드·조이스틱 소스)에서 온 뒤로가기는 그대로 둔다(패드 B 는 게임 입력)
    @Override
    public boolean dispatchKeyEvent(android.view.KeyEvent ev) {
        if (ev.getKeyCode() == android.view.KeyEvent.KEYCODE_BACK) {
            final int src = ev.getSource();
            final boolean pad = (src & android.view.InputDevice.SOURCE_GAMEPAD) == android.view.InputDevice.SOURCE_GAMEPAD || (src & android.view.InputDevice.SOURCE_JOYSTICK) == android.view.InputDevice.SOURCE_JOYSTICK;
            if (!pad) {
                if (ev.getAction() == android.view.KeyEvent.ACTION_DOWN && ev.getRepeatCount() == 0) SDLActivity.onNativeKeyDown(android.view.KeyEvent.KEYCODE_BACK);
                else if (ev.getAction() == android.view.KeyEvent.ACTION_UP) SDLActivity.onNativeKeyUp(android.view.KeyEvent.KEYCODE_BACK);
                return true;
            }
        }
        return super.dispatchKeyEvent(ev);
    }

    @Override
    public void onBackPressed() { /* v076zc: 뒤로가기로는 앱이 꺼지지 않는다(게임 중 메뉴로 처리) */ }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        try {
            khFeIntent_(getIntent());   // E4 (manual): cold start via VIEW
            String files = getFilesDir().getAbsolutePath();
            try { Os.setenv("HOME", files, true); } catch (Exception e) { Log.v(TAG, "setenv HOME fail " + e); }
            try { Os.setenv("XDG_CONFIG_HOME", files, true); } catch (Exception e) { Log.v(TAG, "setenv XDG_CONFIG_HOME fail " + e); }
            try { Os.setenv("XDG_DATA_HOME", files + "/share", true); } catch (Exception e) { Log.v(TAG, "setenv XDG_DATA_HOME fail " + e); }
            File cfgDir = new File(files + "/dosbox-x");
            if (!cfgDir.isDirectory()) cfgDir.mkdirs();
            File shareDir = new File(files + "/share");
            if (!shareDir.isDirectory()) shareDir.mkdirs();
            String[] targets = new String[] {
                cfgDir.getAbsolutePath() + "/dosbox-x.conf",
                cfgDir.getAbsolutePath() + "/dosbox.conf",
                files + "/dosbox-x.conf"
            };
            for (String t : targets) {
                File f = new File(t);
                if (f.isFile()) continue;
                InputStream in = null;
                OutputStream out = null;
                try {
                    in = getAssets().open("dosbox-x.conf");
                    out = new FileOutputStream(f);
                    byte[] buf = new byte[8192];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                } catch (Exception e) {
                    Log.v(TAG, "asset copy skip " + t + " " + e);
                } finally {
                    try { if (in != null) in.close(); } catch (Exception ignored) {}
                    try { if (out != null) out.close(); } catch (Exception ignored) {}
                }
                break; // one successful/attempted copy seeds all? no: copy same bytes to remaining missing targets below
            }
            // ensure remaining missing targets get same content from first existing target
            File seed = null;
            for (String t : targets) { File f = new File(t); if (f.isFile()) { seed = f; break; } }
            if (seed != null) {
                for (String t : targets) {
                    File f = new File(t);
                    if (f.isFile()) continue;
                    InputStream in = null;
                    OutputStream out = null;
                    try {
                        in = new java.io.FileInputStream(seed);
                        out = new FileOutputStream(f);
                        byte[] buf = new byte[8192];
                        int n;
                        while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                    } catch (Exception e) { Log.v(TAG, "seed copy skip " + t + " " + e); }
                    finally {
                        try { if (in != null) in.close(); } catch (Exception ignored) {}
                        try { if (out != null) out.close(); } catch (Exception ignored) {}
                    }
                }
            }
        } catch (Exception e) {
            Log.v(TAG, "KhActivity pre-super fail " + e);
        }
        super.onCreate(savedInstanceState);
        sFeTaken = true;   // E4 (manual): later VIEW calls go to onNewIntent
        khDual_ = new KhDual(this);   // v076a 단계 1: 듀얼스크린 아래 화면 Presentation(보조 화면 없으면 아무 일도 안 함)
    }

    private KhDual khDual_;
    public void khDualWant(boolean w) { if (khDual_ != null) khDual_.setWant(w); }   // K-339: 네이티브 설정 「화면 구성」
    @Override
    protected void onPause() { khResumed_ = false; kh_cancelRefocus_(); super.onPause(); if (khDual_ != null) khDual_.onPause(); }   // K-378: 다른 앱이 앞에 가면 예약 전부 거둠
    @Override
    protected void onDestroy() { if (khDual_ != null) khDual_.onDestroy(); super.onDestroy(); }

    // t55c: hide status+navigation bars (they overlapped the top title row and bottom help line)
    private void hideBars_() {
        try {
            if (Build.VERSION.SDK_INT >= 30) {
                getWindow().setDecorFitsSystemWindows(false);   // t147b: 바 상태와 무관하게 내용 영역을 화면 전체로
                WindowInsetsController c = getWindow().getInsetsController();
                if (c != null) { c.hide(WindowInsets.Type.systemBars()); c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE); }
            } else {
                getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
            }
        } catch (Exception e) { Log.v(TAG, "hideBars fail " + e); }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) { hideBars_(); kh_posthide_(); }
    }
    @Override
    protected void onResume() { super.onResume(); hideBars_(); kh_posthide_(); if (khDual_ != null) khDual_.onResume(); khResumed_ = true; kh_scheduleRefocus_(); }
    @Override
    protected void onNewIntent(android.content.Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        khFeIntent_(intent);   // K-184: 실행 중이면 fe_switch.txt 로 네이티브 전환 요청
    }
    // K-378: 두 화면에서 편집기·권한 화면을 닫고 돌아오면 입력 초점이 아래 화면에 남아 패드가 안 먹는다.
    // 복귀 뒤 0.6·1.0·1.6·2.5·4.0초에 보아 초점이 없고 조작판이 떠 있으면 자기 task를 앞으로 가져온다(moveToFront — onPause를 안 부름). 이번 복귀에서 세 번까지.
    private final java.util.List<Runnable> khRefocusRs_ = new java.util.ArrayList<Runnable>();
    private boolean khResumed_ = false;
    private int khRefocusN_ = 0;
    private void kh_scheduleRefocus_() {
        kh_cancelRefocus_();   // onPause 없이 두 번 불려도 예약이 겹치지 않는다
        khRefocusN_ = 0;
        try {
            final android.view.View d = getWindow().getDecorView();
            long[] times = { 600, 1000, 1600, 2500, 4000 };
            for (final long t : times) {
                Runnable r = new Runnable() { public void run() {
                    khRefocusRs_.remove(this);
                    boolean dual = khDual_ != null && khDual_.isShowing();
                    if (!org.libsdl.app.KhDbBridge.khRefocusShould_(hasWindowFocus(), dual, khResumed_, khRefocusN_)) return;
                    khRefocusN_++;
                    try {
                        android.app.ActivityManager am = (android.app.ActivityManager) getSystemService(android.content.Context.ACTIVITY_SERVICE);
                        java.util.List<android.app.ActivityManager.AppTask> tasks = am != null ? am.getAppTasks() : null;
                        android.app.ActivityManager.AppTask mine = null;
                        if (tasks != null) for (android.app.ActivityManager.AppTask at : tasks) {
                            try {
                                android.content.ComponentName cn = at.getTaskInfo().baseIntent != null ? at.getTaskInfo().baseIntent.getComponent() : null;
                                if (cn != null && cn.getClassName().equals(getComponentName().getClassName())) { mine = at; break; }
                                if (mine == null) mine = at;
                            } catch (Exception ignored) { }
                        }
                        if (mine != null) mine.moveToFront();
                        android.util.Log.i(TAG, "KHA refocus n=" + khRefocusN_ + " t=" + t);
                    } catch (Exception e) { Log.v(TAG, "KHA refocus fail " + e); }
                } };
                khRefocusRs_.add(r);
                d.postDelayed(r, t);
            }
        } catch (Exception e) { Log.v(TAG, "refocus schedule fail " + e); }
    }
    private void kh_cancelRefocus_() {
        try {
            android.view.View d = getWindow().getDecorView();
            for (Runnable r : khRefocusRs_) d.removeCallbacks(r);
            khRefocusRs_.clear();
        } catch (Exception ignored) { }
    }
    // t147b: 홈 복귀 직후 시스템 바가 잠깐 보였다 사라질 때 표면이 어긋나는 문제 -- 복귀 뒤 0.15/0.6/1.5초에 다시 숨기고 레이아웃을 다시 요청
    private void kh_posthide_() {
        try {
            final android.view.View d = getWindow().getDecorView();
            Runnable r = new Runnable() { public void run() { hideBars_(); d.requestLayout(); } };
            d.postDelayed(r, 150); d.postDelayed(r, 600); d.postDelayed(r, 1500);
        } catch (Exception e) { Log.v(TAG, "posthide fail " + e); }
    }

    // K-184 #9: 프론트엔드(노리·Daijisho 등) 개별 게임 실행.
    // 받는 것: VIEW(data file/content) · SEND(EXTRA_STREAM·EXTRA_TEXT·extra 문자열) · MAIN+data(Nori 폴백) ·
    //          extra 문자열 game_id/game/id(등록 id) · gamefile/path/file(파일) · folder/gamefolder(폴더) · entry/entry_name(실행 항목).
    // 앱이 떠 있으면 fe_switch.txt(1행 raw·2행 entry)에 적어 네이티브가 정상 종료 경로(창 안 전환 kind 3)로 갈아탄다.
    // 안 떠 있으면 next_args.txt 로 시작 인자를 넘긴다("kyuhachi" [--gamefile path | id] [--entry name]).
    private static boolean sFeTaken = false;   // native up once onCreate done
    private String khFeStr_(android.os.Bundle ex, String a, String b) {
        if (ex == null) return null;
        if (ex.containsKey(a)) { try { Object o = ex.get(a); if (o != null) { String s = o.toString(); if (s != null && !s.isEmpty()) return s; } } catch (Exception ignored) { } }
        if (b != null && ex.containsKey(b)) { try { Object o = ex.get(b); if (o != null) { String s = o.toString(); if (s != null && !s.isEmpty()) return s; } } catch (Exception ignored) { } }
        return null;
    }
    private void khFeEmit_(String raw, String entry) {
        if (raw == null || raw.isEmpty()) { android.util.Log.i(TAG, "FE intent no target"); return; }
        if (entry == null) entry = "";
        if (sFeTaken) {
            try {
                java.io.FileWriter w = new java.io.FileWriter(new java.io.File(getFilesDir(), "fe_switch.txt"), false);
                w.write(raw + "\n" + entry + "\n"); w.close();
                android.util.Log.i(TAG, "FE switch request raw=" + raw + " entry=" + entry);
            } catch (Exception e) { android.util.Log.v(TAG, "FE switch write fail " + e); }
            return;
        }
        try {
            boolean isPath = raw.indexOf('/') >= 0 || raw.indexOf('\\') >= 0 || raw.indexOf(':') >= 0;
            StringBuilder sb = new StringBuilder("\"kyuhachi\" ");
            if (isPath) sb.append("\"--gamefile\" \"").append(raw.replace("\"", "")).append("\" ");
            else sb.append("\"").append(raw.replace("\"", "")).append("\" ");
            if (!entry.isEmpty()) sb.append("\"--entry\" \"").append(entry.replace("\"", "")).append("\" ");
            sb.append("\n");
            java.io.FileWriter w = new java.io.FileWriter(new java.io.File(getFilesDir(), "next_args.txt"), false);
            w.write(sb.toString());   // p688: kha_take_nextargs skips token 0
            w.close();
            android.util.Log.i(TAG, "FE intent -> " + sb.toString().trim());
        } catch (Exception e) { android.util.Log.v(TAG, "FE intent write fail " + e); }
    }
    // K-350: 우리가 여는 이미지 확장자만 받는다 (네이티브 aw::img_ext 와 같은 목록). 폴더 경로는 확장자가 없어 게이트를 안 탄다.
    private static boolean khFeImgExt_(String nm) {
        String l = nm.toLowerCase(java.util.Locale.ROOT);
        String[] exts = { ".fdi", ".hdi", ".nhd", ".d88", ".d77", ".88d", ".98d", ".nfd", ".hdm", ".dup", ".xdf", ".dsk", ".fim", ".flp", ".img", ".ima", ".thd", ".vhd", ".td0", ".iso", ".cue", ".mdf", ".ccd", ".hdd", ".hdn", ".dim", ".tfd", ".fdd", ".bin" };
        for (String e : exts) if (l.endsWith(e)) return true;
        return false;
    }
    private void khFeClearPending_() {   // K-368: 거부한 뒤 낡은 next_args/fe_switch 가 남아 엉뚱한 게임을 켜지 않게 비운다
        try { new java.io.File(getFilesDir(), "next_args.txt").delete(); } catch (Exception ignored) { }
        try { new java.io.File(getFilesDir(), "fe_switch.txt").delete(); } catch (Exception ignored) { }
    }
    private void khFeToast_(String ko, String en, String ja) {   // K-350: 못 여는 파일 안내 한 줄 (앱 언어에 맞춰)
        String lang = java.util.Locale.getDefault().getLanguage();
        String msg = "en".equals(lang) ? en : ("ja".equals(lang) ? ja : ko);
        try { android.widget.Toast.makeText(this, msg, android.widget.Toast.LENGTH_LONG).show(); } catch (Exception ignored) { }
        android.util.Log.i(TAG, "FE intent rejected: " + msg);
    }
    private void khFeIntent_(android.content.Intent it) {
        if (it == null) return;
        String act = it.getAction();
        boolean khView = android.content.Intent.ACTION_VIEW.equals(act);
        boolean khSend = android.content.Intent.ACTION_SEND.equals(act);
        boolean khMainData = android.content.Intent.ACTION_MAIN.equals(act) && it.getData() != null;
        if (!khView && !khSend && !khMainData) return;
        String id = null, path = null, entry = null;
        try {
            android.os.Bundle ex = it.getExtras();
            id = khFeStr_(ex, "game_id", "game"); if (id == null) id = khFeStr_(ex, "id", null);
            path = khFeStr_(ex, "gamefile", "path"); if (path == null) path = khFeStr_(ex, "file", "folder"); if (path == null) path = khFeStr_(ex, "gamefolder", null);
            entry = khFeStr_(ex, "entry", "entry_name");
        } catch (Exception ignored) { }
        android.net.Uri stream = null;
        if (khSend) { try { Object o = it.getParcelableExtra(android.content.Intent.EXTRA_STREAM); if (o instanceof android.net.Uri) stream = (android.net.Uri) o; } catch (Exception ignored) { } }
        String text = null;
        try { CharSequence cs = it.getCharSequenceExtra(android.content.Intent.EXTRA_TEXT); if (cs != null) text = cs.toString(); } catch (Exception ignored) { }
        if (path == null && stream != null) {
            String sch = stream.getScheme();
            if ("file".equals(sch)) path = stream.getPath();
            else if ("content".equals(sch)) path = khFeCopy_(stream);
            else if (sch == null) { String s = stream.toString(); if (s != null && s.startsWith("/")) path = s; }
        }
        if (path == null && text != null) { String s = text.trim(); if (s.startsWith("/") || s.matches("(?s)^[A-Za-z]:\\\\.*") || s.matches("(?s)^[A-Za-z]:/.*")) path = s; }
        android.net.Uri d = it.getData();
        if (path == null && id == null && d != null) {
            String sch = d.getScheme();
            if (sch == null) { String s = d.toString(); if (s != null && s.startsWith("/")) path = s; }
            else if (sch.equals("file")) path = d.getPath();
            else if (sch.equals("content")) path = khFeCopy_(d);
        }
        String raw = (path != null && !path.isEmpty()) ? path : id;
        if (raw == null || raw.isEmpty() || raw.indexOf('"') >= 0) { android.util.Log.i(TAG, "FE intent unusable: " + it); return; }
        if (path != null && !path.isEmpty() && id == null) {   // K-350: 파일인데 확장자가 아니면 안내 한 줄 하고 목록에 머문다 (실행 안 함)
            String bn = path; int sl = Math.max(bn.lastIndexOf('/'), bn.lastIndexOf('\\')); if (sl >= 0) bn = bn.substring(sl + 1);
            if (bn.indexOf('.') >= 0 && !khFeImgExt_(bn)) { khFeClearPending_(); khFeToast_("큐하치가 열 수 없는 파일입니다.", "Kyuhachi X cannot open this file.", "Kyuhachi Xで開けないファイルです。"); return; }   // K-368: 낡은 대기 인자도 비운다
        }
        khFeEmit_(raw, entry == null ? "" : entry);
    }
    private String khFeCopy_(android.net.Uri d) {   // SAF -> getCacheDir()/fe_inbox, newest 3 kept
        try {
            String nm = "fe_" + System.currentTimeMillis();
            try {
                android.database.Cursor c = getContentResolver().query(d, null, null, null, null);
                if (c != null) {
                    int ix = c.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME);
                    if (c.moveToFirst() && ix >= 0) { String dn = c.getString(ix); if (dn != null && !dn.isEmpty()) nm = dn; }
                    c.close(); } } catch (Exception e) { android.util.Log.v(TAG, "FE name fail " + e); }
            nm = nm.replaceAll("[/\\\\]", "_");
            java.io.File dir = new java.io.File(getCacheDir(), "fe_inbox");
            dir.mkdirs();
            java.io.File[] olds = dir.listFiles();
            if (olds != null && olds.length >= 3) {
                java.util.Arrays.sort(olds, new java.util.Comparator<java.io.File>() {
                    public int compare(java.io.File a, java.io.File b) { return Long.compare(a.lastModified(), b.lastModified()); } });
                for (int i = 0; i + 3 <= olds.length; i++) olds[i].delete(); }
            java.io.File out = new java.io.File(dir, nm);
            java.io.InputStream in = getContentResolver().openInputStream(d);
            java.io.OutputStream os = new java.io.FileOutputStream(out);
            byte[] buf = new byte[8192]; int n;
            while ((n = in.read(buf)) > 0) os.write(buf, 0, n);
            in.close(); os.close();
            return out.getAbsolutePath();
        } catch (Exception e) { android.util.Log.v(TAG, "FE copy fail " + e); return null; }
    }

    // t145: 프로세스 재시작 -- 별 프로세스 KhPhoenix 가 이 프로세스를 끝내고 앱을 다시 띄운다(next_args.txt 의 인자로 시작).
    /* t831: 진동 — 기기 진동기가 있으면 그것을, 입력장치(게임패드) 진동기가 있으면 그것도 울린다. 반환(진단용):
       0 = 울릴 진동기 없음 · 1 = 기기 진동기만 호출 · 2 = 입력장치 진동기만 호출 · 3 = 둘 다 호출 · -1 = 예외.
       「호출됨」이 「실제로 울렸다」는 뜻은 아니다(기기가 무시할 수 있음). */
    public int khVibrate2(int ms, int amp) {
        int r = 0;
        final int a = amp < 1 ? 1 : (amp > 255 ? 255 : amp);
        try {
            android.os.Vibrator v = (android.os.Vibrator) getSystemService(android.content.Context.VIBRATOR_SERVICE);
            if (v != null && v.hasVibrator()) {
                if (android.os.Build.VERSION.SDK_INT >= 26) v.vibrate(android.os.VibrationEffect.createOneShot(ms, a));
                else v.vibrate(ms);
                r = 1;
            }
        } catch (Throwable t) { r = -1; }
        try {
            int[] ids = android.view.InputDevice.getDeviceIds();
            for (int i = 0; i < ids.length; i++) {
                android.view.InputDevice d = android.view.InputDevice.getDevice(ids[i]);
                if (d == null) continue;
                int src = d.getSources();
                if ((src & android.view.InputDevice.SOURCE_GAMEPAD) == 0 && (src & android.view.InputDevice.SOURCE_JOYSTICK) == 0) continue;
                android.os.Vibrator dv = d.getVibrator();
                if (dv != null && dv.hasVibrator()) {
                    if (android.os.Build.VERSION.SDK_INT >= 26) dv.vibrate(android.os.VibrationEffect.createOneShot(ms, a));
                    else dv.vibrate(ms);
                    r = (r == 1 || r == 3) ? 3 : 2;
                }
            }
        } catch (Throwable t) { if (r == 0) r = -1; }
        return r;
    }
    public void khVibrate(int ms, int amp) { khVibrate2(ms, amp); }
    /* t831: 진동 진단용 한 줄 — 기기 진동기 유무·진폭 제어·입력장치 진동기 */
    public String khVibeInfo() {
        StringBuilder sb = new StringBuilder();
        try {
            android.os.Vibrator v = (android.os.Vibrator) getSystemService(android.content.Context.VIBRATOR_SERVICE);
            sb.append("sdk=").append(android.os.Build.VERSION.SDK_INT).append(" · vibrator=").append(v == null ? "null" : String.valueOf(v.hasVibrator()));
            if (v != null && android.os.Build.VERSION.SDK_INT >= 26) sb.append(" · amplitude=").append(v.hasAmplitudeControl());
        } catch (Throwable t) { sb.append("vibrator 조회 예외 ").append(t.getClass().getSimpleName()); }
        try {
            int[] ids = android.view.InputDevice.getDeviceIds(); int n = 0; StringBuilder nm = new StringBuilder();
            for (int i = 0; i < ids.length; i++) {
                android.view.InputDevice d = android.view.InputDevice.getDevice(ids[i]); if (d == null) continue;
                android.os.Vibrator dv = d.getVibrator();
                if (dv != null && dv.hasVibrator()) { n++; if (nm.length() > 0) nm.append(", "); nm.append(d.getName()); }
            }
            sb.append(" · inputVibrators=").append(n); if (n > 0) sb.append(" [").append(nm).append("]");
        } catch (Throwable t) { sb.append(" · 입력장치 조회 예외 ").append(t.getClass().getSimpleName()); }
        return sb.toString();
    }

    public void khRestart() {
        try {
            Intent i = new Intent(this, KhPhoenix.class);
            i.putExtra("pid", android.os.Process.myPid());
            i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            startActivity(i);
        } catch (Exception e) { Log.v(TAG, "khRestart fail " + e); }
    }

    /* K-369/K-371: DB 편집기를 앱 안 WebView 액티비티로 연다. 자료 폴더 db·게임 폴더 db 자리는 네이티브가 Intent로 넘긴다. */
    public void khOpenDbEditor(String saveDir, String gameDir, String lang, String exeDir) {
        try {
            Intent i = new Intent(this, KhDbEditActivity.class);
            if (saveDir != null) i.putExtra("dbdir_save", saveDir);
            if (gameDir != null) i.putExtra("dbdir_game", gameDir);
            if (lang != null) i.putExtra("lang", lang);
            if (exeDir != null) i.putExtra("exedir", exeDir);   // K-377: 앱 폴더 루트 (flag·games·db 자리)
            startActivity(i);
            Log.i(TAG, "DBEDIT activity launched");
        } catch (Throwable t) { Log.v(TAG, "khOpenDbEditor fail " + t); }
    }

    /* v076c #3852: 앱 아이콘 전환. which 0 = B(베이지, 기본) 1 = A(검정). activity-alias 두 개 중 하나만 켠다(새 쪽을 먼저 켠 뒤 옛 쪽을 끔). */
    public void khSetIcon(int which) {
        try {
            android.content.pm.PackageManager pm = getPackageManager();
            String ns = KhActivity.class.getPackage().getName();
            android.content.ComponentName cb = new android.content.ComponentName(getPackageName(), ns + ".IconB");
            android.content.ComponentName ca = new android.content.ComponentName(getPackageName(), ns + ".IconA");
            android.content.ComponentName on = which == 1 ? ca : cb, off = which == 1 ? cb : ca;
            pm.setComponentEnabledSetting(on, android.content.pm.PackageManager.COMPONENT_ENABLED_STATE_ENABLED, android.content.pm.PackageManager.DONT_KILL_APP);
            pm.setComponentEnabledSetting(off, android.content.pm.PackageManager.COMPONENT_ENABLED_STATE_DISABLED, android.content.pm.PackageManager.DONT_KILL_APP);
        } catch (Throwable t) { Log.v(TAG, "khSetIcon fail " + t); }
    }
}
