package org.libsdl.app;

import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.HashSet;
import java.util.Set;

/* K-371: DB 편집기 — 앱 안 WebView 한 장. 자바스크립트만 켜고 파일 접근은 끄며, 밖으로의 요청은 WebViewClient에서 막는다. 파일 일은 KhBridge 다리로만. */
public class KhDbEditActivity extends android.app.Activity {
    private static final String TAG = "KhDbEdit";
    private static final int REQ_PICK = 4101;
    private WebView wv;
    private int pickKind = 0;   // 1 ini
    private File dbSaveDir;     // 자료 폴더의 db (네이티브가 Intent로 넘긴 자리)
    private File dbFilesDir;    // 앱 폴더의 db
    private File dbGameDir;     // 게임 폴더의 db (없으면 null)
    private File gamesRootDir;  // 등록 게임 목록 자리 (게임 폴더, 없으면 앱 폴더 games)
    private File appRootDir;    // K-377: 앱 폴더 루트 — 네이티브 exedir를 Intent로 받음 (없으면 외부 files 폴더)
    private String appLang = "";   // K-373: 네이티브가 넘긴 앱 언어 (ko/en/ja)

    public KhDbEditActivity() { }

    private static String jsonEsc(String s) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c == '"' || c == '\\') b.append('\\').append(c);
            else if (c < 0x20) b.append(String.format("\\u%04x", (int) c));
            else b.append(c);
        }
        return b.toString();
    }
    private void eval(String js) {
        runOnUiThread(() -> { try { wv.evaluateJavascript(js, null); } catch (Exception ignored) { } });
    }
    private void launchPicker(int kind) {
        pickKind = kind;
        try {
            Intent i = new Intent(Intent.ACTION_GET_CONTENT);
            i.setType("*/*");
            i.putExtra(Intent.EXTRA_MIME_TYPES, new String[] { "text/plain", "application/octet-stream" });
            i.addCategory(Intent.CATEGORY_OPENABLE);
            startActivityForResult(Intent.createChooser(i, null), REQ_PICK);
        } catch (Exception e) { Log.v(TAG, "pick launch fail " + e); }
    }
    private File datadirDbFallback() {
        try {
            File ini = new File(getExternalFilesDir(null), "android.ini");
            if (ini.exists()) {
                java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(ini));
                String ln;
                while ((ln = r.readLine()) != null) {
                    if (ln.startsWith("datadir=")) { String v = ln.substring(8).trim(); r.close(); if (!v.isEmpty()) return new File(v, "db"); }
                }
                r.close();
            }
        } catch (Exception ignored) { }
        return new File("/storage/emulated/0/Kyuhachi/db");
    }

    public class Bridge {
        @JavascriptInterface
        public String listInis() {
            StringBuilder sb = new StringBuilder("[");
            boolean first = true;
            File[] dirs = { dbSaveDir, dbGameDir, dbFilesDir };
            Set<String> seen = new HashSet<String>();
            for (File d : dirs) {
                if (d == null) continue;
                for (String nm : KhDbBridge.listInis(d)) {
                    File f = new File(d, nm);
                    if (!seen.add(f.getAbsolutePath())) continue;
                    if (!first) sb.append(",");
                    first = false;
                    sb.append("{\"id\":\"").append(jsonEsc(f.getAbsolutePath())).append("\",\"name\":\"").append(jsonEsc(nm)).append("\",\"readonly\":false}");
                }
            }
            if (!first) sb.append(",");
            sb.append("{\"id\":\"builtin\",\"name\":\"gamedb_ko.ini\",\"readonly\":true,\"builtin\":true}]");
            return sb.toString();
        }
        @JavascriptInterface
        public String readIni(String id) {
            try {
                byte[] data = null;
                if ("builtin".equals(id)) {
                    InputStream in = getAssets().open("kha/gamedb_ko.ini");
                    java.io.ByteArrayOutputStream bo = new java.io.ByteArrayOutputStream();
                    byte[] buf = new byte[65536]; int n;
                    while ((n = in.read(buf)) > 0) bo.write(buf, 0, n);
                    in.close();
                    data = bo.toByteArray();
                } else {
                    File f = new File(id);
                    File parent = f.getParentFile();
                    if (parent == null || KhDbBridge.inside(parent, f.getName()) == null) return null;
                    boolean okDir = false;
                    File[] dirs = { dbSaveDir, dbGameDir, dbFilesDir };
                    for (File d : dirs) if (d != null && parent.getAbsolutePath().equals(d.getAbsolutePath())) okDir = true;
                    if (!okDir) return null;
                    data = KhDbBridge.readIni(parent, f.getName());
                }
                if (data == null) return null;   /* K-375: 못 읽음은 null, 빈 파일은 빈 base64("")로 가른다 */
                return android.util.Base64.encodeToString(data, android.util.Base64.NO_WRAP);
            } catch (Exception e) { Log.v(TAG, "readIni fail " + e); return null; }
        }
        @JavascriptInterface
        public String saveIni(String name, String b64, boolean readonly) {
            try {
                byte[] data = android.util.Base64.decode(b64, android.util.Base64.DEFAULT);
                KhDbBridge.SaveResult r = KhDbBridge.saveIni(dbSaveDir, name, data, readonly);
                if (r.ok) {
                    try {
                        File flag = new File(appRootDir, "dbedit_saved.flag");   // K-377: 앱 폴더 루트 (네이티브 poll이 gApp.exedir에서 찾음)
                        FileOutputStream fo = new FileOutputStream(flag);
                        fo.write(49); fo.close();
                    } catch (Exception ignored) { }
                }
                return "{\"ok\":" + r.ok + ",\"name\":\"" + jsonEsc(r.finalName == null ? "" : r.finalName) + "\",\"path\":\"" + jsonEsc(r.path == null ? "" : r.path) + "\",\"error\":\"" + jsonEsc(r.error == null ? "" : r.error) + "\"}";
            } catch (Exception e) { return "{\"ok\":false,\"error\":\"" + jsonEsc(String.valueOf(e)) + "\"}"; }
        }
        @JavascriptInterface
        public void pickIni() { runOnUiThread(() -> launchPicker(1)); }
        @JavascriptInterface
        public String listGames() {   /* K-373: 등록 게임 목록 (이미지 베끼기 없음) */
            StringBuilder sb = new StringBuilder("[");
            boolean first = true;
            for (KhDbBridge.GameEntry g : KhDbBridge.listGames(gamesRootDir)) {
                if (!first) sb.append(",");
                first = false;
                sb.append("{\"id\":\"").append(jsonEsc(g.id)).append("\",\"title\":\"").append(jsonEsc(g.title)).append("\",\"files\":[");
                for (int i = 0; i < g.files.length; i++) { if (i > 0) sb.append(","); sb.append("\"").append(jsonEsc(g.files[i].trim())).append("\""); }
                sb.append("],\"sha1s\":[");
                for (int i = 0; i < g.sha1s.length; i++) { if (i > 0) sb.append(","); sb.append("\"").append(jsonEsc(g.sha1s[i].trim())).append("\""); }
                sb.append("]}");
            }
            sb.append("]");
            return sb.toString();
        }
        @JavascriptInterface
        public String lang() { return appLang == null ? "" : appLang; }
        @JavascriptInterface
        public void closeEditor() { runOnUiThread(() -> finish()); }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        try {
            Intent it = getIntent();
            String saveDir = it != null ? it.getStringExtra("dbdir_save") : null;
            String gameDir = it != null ? it.getStringExtra("dbdir_game") : null;
            appLang = it != null ? it.getStringExtra("lang") : null;
            dbSaveDir = saveDir != null ? new File(saveDir) : datadirDbFallback();
            dbGameDir = gameDir != null && !gameDir.isEmpty() ? new File(gameDir) : null;
            String exeDir = it != null ? it.getStringExtra("exedir") : null;   // K-377: 네이티브가 넘긴 앱 폴더 루트
            appRootDir = exeDir != null && !exeDir.isEmpty() ? new File(exeDir) : getExternalFilesDir(null);
            if (appRootDir == null) appRootDir = dbSaveDir.getParentFile();
            dbFilesDir = new File(appRootDir, "db");
            gamesRootDir = new File(appRootDir, "games");   // K-378: 등록 게임은 늘 앱 폴더 games 아래 (게임 폴더는 이미지 폴더라 뒤지지 않는다)
            // K-371 캐시 이미지 정리 (K-373부터는 이미지 베끼기 없음 — 남은 것들만 치운다)
            File[] stale = getCacheDir().listFiles();
            if (stale != null) for (File f : stale) if (f.getName().startsWith("dbedit_img_")) f.delete();
            wv = new WebView(this);
            android.webkit.WebSettings ws = wv.getSettings();
            ws.setJavaScriptEnabled(true);
            ws.setAllowFileAccess(false);
            ws.setAllowContentAccess(false);
            ws.setAllowFileAccessFromFileURLs(false);
            ws.setAllowUniversalAccessFromFileURLs(false);
            ws.setSupportZoom(false);
            wv.addJavascriptInterface(new Bridge(), "KhBridge");
            wv.setWebViewClient(new WebViewClient() {
                @Override
                public WebResourceResponse shouldInterceptRequest(WebView view, String url) {
                    if (url != null && url.startsWith("https://editor.local/")) return null;
                    Log.v(TAG, "blocked external request: " + url);
                    return new WebResourceResponse("text/plain", "UTF-8", new java.io.ByteArrayInputStream(new byte[0]));
                }
            });
            InputStream in = getAssets().open("kha/tools/db_editor.html");
            java.io.ByteArrayOutputStream bo = new java.io.ByteArrayOutputStream();
            byte[] buf = new byte[65536]; int n;
            while ((n = in.read(buf)) > 0) bo.write(buf, 0, n);
            in.close();
            String html = new String(bo.toByteArray(), "UTF-8");
            wv.loadDataWithBaseURL("https://editor.local/", html, "text/html", "UTF-8", null);
            setContentView(wv);
            Log.i(TAG, "DBEDIT WebView loaded bytes=" + html.length());
        } catch (Throwable t) {
            Log.v(TAG, "DBEDIT onCreate fail " + t);
            finish();
        }
    }

    @Override
    public void onBackPressed() {
        try {
            wv.evaluateJavascript("window.__khCanClose?String(window.__khCanClose()):'true'", v -> {
                if (v != null && v.contains("true")) finish();
                else eval("window.__khAskClose&&window.__khAskClose()");
            });
        } catch (Exception e) { finish(); }
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req != REQ_PICK || res != RESULT_OK || data == null || data.getData() == null) return;
        try {
            Uri uri = data.getData();
            String nm = "file";
            try {
                android.database.Cursor c = getContentResolver().query(uri, null, null, null, null);
                if (c != null && c.moveToFirst()) {
                    int ix = c.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME);
                    if (ix >= 0) { String dn = c.getString(ix); if (dn != null && !dn.isEmpty()) nm = dn; }
                    c.close();
                }
            } catch (Exception ignored) { }
            if (pickKind == 1) {   /* K-373: .ini만, 1MB 넘으면 거절 */
                long sz = -1;
                try {
                    android.database.Cursor c = getContentResolver().query(uri, null, null, null, null);
                    if (c != null && c.moveToFirst()) { int ix = c.getColumnIndex(android.provider.OpenableColumns.SIZE); if (ix >= 0) sz = c.getLong(ix); c.close(); }
                } catch (Exception ignored) { }
                if (sz > 1024 * 1024) { eval("window.__khResult&&__khResult('ini-too-big','','" + jsonEsc(nm) + "')"); return; }
                InputStream in = getContentResolver().openInputStream(uri);
                java.io.ByteArrayOutputStream bo = new java.io.ByteArrayOutputStream();
                byte[] buf = new byte[65536]; int n;
                while ((n = in.read(buf)) > 0) bo.write(buf, 0, n);
                in.close();
                if (bo.size() > 1024 * 1024) { eval("window.__khResult&&__khResult('ini-too-big','','" + jsonEsc(nm) + "')"); return; }
                String b64 = android.util.Base64.encodeToString(bo.toByteArray(), android.util.Base64.NO_WRAP);
                eval("window.__khResult&&__khResult('ini','" + b64 + "','" + jsonEsc(nm) + "')");
            }
        } catch (Exception e) { Log.v(TAG, "pick result fail " + e); }
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
    }
}
