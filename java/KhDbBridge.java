package org.libsdl.app;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/* K-369: DB 편집기 WebView 다리의 파일 로직 (Android API 없음 — JVM 자체검사로 검증).
 * 규칙: 저장 자리는 넘겨받은 db 폴더 안으로만, 이름에 경로 구분자·".." 금지, 기존 파일은 .bak 으로 남긴다.
 * 내장본(읽기 전용)으로 저장하면 이름은 my_games.ini 로 고정된다. */
public class KhDbBridge {
    public static class SaveResult {
        public boolean ok;
        public String finalName;
        public String error;
        public String path;
    }

    public static boolean nameOk(String name) {
        if (name == null || name.isEmpty()) return false;
        if (name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 || name.indexOf('\0') >= 0) return false;
        if (name.contains("..")) return false;
        String l = name.toLowerCase(java.util.Locale.ROOT);
        if (!l.endsWith(".ini")) return false;
        if (name.length() > 100) return false;
        return true;
    }

    private static String canon(File f) {
        try { return f.getCanonicalPath(); } catch (Exception e) { return f.getAbsolutePath(); }
    }

    /* dir 안의 name 만 돌려준다. 밖이면 null. */
    public static File inside(File dir, String name) {
        if (dir == null || !nameOk(name)) return null;
        File f = new File(dir, name);
        String base = canon(dir), target = canon(f);
        if (!target.startsWith(base + File.separator)) return null;
        return f;
    }

    /* K-371: 백업 회전 — 슬롯 .bak(최신) .bak1 .bak2 .bak3 .bak4(맨 처음). 다 차면 가장 오래된 것은 그대로 두고 .bak만 덮는다. */
    public static void rotateBackups(File dir, String finalName) throws Exception {
        File target = new File(dir, finalName);
        File oldest = new File(dir, finalName + ".bak4");
        if (oldest.exists()) {
            copyFile(target, new File(dir, finalName + ".bak"));
            return;
        }
        String[] slots = { ".bak", ".bak1", ".bak2", ".bak3", ".bak4" };
        for (int i = 3; i >= 0; i--) {
            File from = new File(dir, finalName + slots[i]);
            if (from.exists()) copyFile(from, new File(dir, finalName + slots[i + 1]));
        }
        copyFile(target, new File(dir, finalName + ".bak"));
    }

    public static void copyFile(File src, File dst) throws Exception {
        FileInputStream in = new FileInputStream(src);
        FileOutputStream out = new FileOutputStream(dst);
        byte[] copy = new byte[65536];
        int n;
        while ((n = in.read(copy)) > 0) out.write(copy, 0, n);
        in.close(); out.close();
    }

    /* K-373: 이미지는 베끼지 않는다 (앱에 등록된 게임의 sha1을 목록으로 건넨다). */

    public static byte[] readIni(File dir, String name) {
        File f = inside(dir, name);
        if (f == null) return null;
        try {
            FileInputStream in = new FileInputStream(f);
            byte[] buf = new byte[(int) f.length()];
            int off = 0;
            while (off < buf.length) {
                int n = in.read(buf, off, buf.length - off);
                if (n < 0) break;
                off += n;
            }
            in.close();
            return buf;
        } catch (Exception e) {
            return null;
        }
    }

    public static SaveResult saveIni(File dir, String name, byte[] bytes, boolean readonlySource) {
        SaveResult r = new SaveResult();
        String finalName = readonlySource ? "my_games.ini" : name;
        if (!nameOk(finalName)) { r.error = "bad name"; return r; }
        if (dir == null) { r.error = "no dir"; return r; }
        File target = inside(dir, finalName);
        if (target == null) { r.error = "outside db dir"; return r; }
        try {
            if (!dir.exists()) dir.mkdirs();
            if (target.exists()) rotateBackups(dir, finalName);   /* K-371: .bak 최대 5개, 맨 처음 것은 영원히 남긴다 */
            File tmp = new File(dir, finalName + ".tmp");
            FileOutputStream out = new FileOutputStream(tmp);
            out.write(bytes);
            out.close();
            if (target.exists()) target.delete();
            if (!tmp.renameTo(target)) {
                FileInputStream in = new FileInputStream(tmp);
                FileOutputStream o2 = new FileOutputStream(target);
                byte[] copy = new byte[65536];
                int n;
                while ((n = in.read(copy)) > 0) o2.write(copy, 0, n);
                in.close(); o2.close();
                tmp.delete();
            }
            r.ok = true;
            r.finalName = finalName;
            r.path = target.getAbsolutePath();
        } catch (Exception e) {
            r.error = String.valueOf(e);
        }
        return r;
    }

    public static List<String> listInis(File dir) {
        List<String> out = new ArrayList<String>();
        if (dir == null || !dir.isDirectory()) return out;
        File[] fs = dir.listFiles();
        if (fs == null) return out;
        for (File f : fs) {
            if (f.isFile() && nameOk(f.getName())) out.add(f.getName());
        }
        java.util.Collections.sort(out);
        return out;
    }

    /* K-373: 등록 게임 목록 (games\<id>\game.ini의 title·files·sha1s). 읽지 못한 폴더는 건너뛴다. */
    public static class GameEntry {
        public String id, title;
        public String[] files = new String[0];
        public String[] sha1s = new String[0];
        public int shaCount() { int c = 0; for (String s : sha1s) if (s != null && s.length() == 40) c++; return c; }
    }

    public static List<GameEntry> listGames(File gamesRoot) {
        List<GameEntry> out = new ArrayList<GameEntry>();
        if (gamesRoot == null || !gamesRoot.isDirectory()) return out;
        File[] subs = gamesRoot.listFiles();
        if (subs == null) return out;
        java.util.Arrays.sort(subs, (a, b) -> a.getName().compareTo(b.getName()));
        for (File d : subs) {
            if (!d.isDirectory()) continue;
            File gi = new File(d, "game.ini");
            if (!gi.exists()) continue;
            GameEntry g = new GameEntry();
            g.id = d.getName();
            try {
                java.util.Map<String, String> kv = new java.util.HashMap<String, String>();
                java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(gi, java.nio.charset.StandardCharsets.UTF_8));
                String ln;
                boolean inGame = false;
                while ((ln = r.readLine()) != null) {
                    String t = ln.trim();
                    if (t.startsWith("[") && t.endsWith("]")) { inGame = t.equalsIgnoreCase("[game]"); continue; }
                    if (!inGame || t.startsWith(";") || t.startsWith("#")) continue;
                    int e = t.indexOf('=');
                    if (e > 0) kv.put(t.substring(0, e).trim().toLowerCase(java.util.Locale.ROOT), t.substring(e + 1).trim());
                }
                r.close();
                g.title = kv.getOrDefault("title", g.id);
                String fl = kv.getOrDefault("files", "");
                String sh = kv.getOrDefault("sha1s", "");
                if (!fl.isEmpty()) g.files = fl.split(",");
                if (!sh.isEmpty()) g.sha1s = sh.split(",");
            } catch (Exception e) {
                continue;
            }
            out.add(g);
        }
        return out;
    }

    /* K-378: 두 화면 복귀 초점 다시 잡기 판정 (순수 함수, JVM 검사 가능).
     * 초점이 없고 · 조작판이 떠 있고 · 앞에 있고(resumed) · 이번 복귀에서 세 번보다 적게 불렀을 때만 참. */
    public static boolean khRefocusShould_(boolean hasWindowFocus, boolean dualShowing, boolean resumed, int count) {
        if (hasWindowFocus || !dualShowing || !resumed) return false;
        return count < 3;
    }

    /* 자체 검사 (JVM): 가짜 폴더에서 저장·읽기·.bak·거절 경우를 센다. 반환 = 통과 수, 실패 시 예외에 경우 이름. */
    public static int selftest(File root) throws Exception {
        int pass = 0;
        File db = new File(root, "db");
        db.mkdirs();
        byte[] v1 = "title=one\n".getBytes(StandardCharsets.UTF_8);
        SaveResult r1 = saveIni(db, "a.ini", v1, false);
        if (!r1.ok) throw new AssertionError("save1");
        pass++;
        byte[] back = readIni(db, "a.ini");
        if (back == null || back.length != v1.length) throw new AssertionError("readback");
        for (int i = 0; i < v1.length; i++) if (back[i] != v1[i]) throw new AssertionError("bytes differ");
        pass++;
        byte[] v2 = "title=two\n".getBytes(StandardCharsets.UTF_8);
        SaveResult r2 = saveIni(db, "a.ini", v2, false);
        if (!r2.ok) throw new AssertionError("save2");
        pass++;
        File bakf = new File(db, "a.ini.bak");
        if (!bakf.exists()) throw new AssertionError("no bak");
        FileInputStream bin = new FileInputStream(bakf);
        byte[] bb = new byte[(int) bakf.length()];
        bin.read(bb); bin.close();
        if (bb.length != v1.length) throw new AssertionError("bak bytes");
        pass++;
        if (saveIni(db, "../evil.ini", v1, false).ok) throw new AssertionError("dotdot accepted");
        pass++;
        if (saveIni(db, "sub/evil.ini", v1, false).ok) throw new AssertionError("slash accepted");
        pass++;
        if (saveIni(db, "evil.txt", v1, false).ok) throw new AssertionError("txt accepted");
        pass++;
        if (inside(db, "..\\evil.ini") != null) throw new AssertionError("backslash accepted");
        pass++;
        SaveResult rr = saveIni(db, "gamedb_ko.ini", v2, true);
        if (!rr.ok || !"my_games.ini".equals(rr.finalName)) throw new AssertionError("readonly rename");
        pass++;
        /* K-373: 등록 게임 목록 읽기 */
        File gamesRoot = new File(root, "games");
        File gd = new File(gamesRoot, "game1");
        gd.mkdirs();
        FileOutputStream go = new FileOutputStream(new File(gd, "game.ini"));
        go.write("[game]\ntitle=Game One\nfiles=a.d88,b.d88\nsha1s=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa,bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n".getBytes(StandardCharsets.UTF_8));
        go.close();
        File gd2 = new File(gamesRoot, "game2");
        gd2.mkdirs();
        FileOutputStream go2 = new FileOutputStream(new File(gd2, "game.ini"));
        go2.write("[game]\ntitle=No Sha\nfiles=c.hdi\n".getBytes(StandardCharsets.UTF_8));
        go2.close();
        List<GameEntry> gs = listGames(gamesRoot);
        if (gs.size() != 2) throw new AssertionError("listGames size=" + gs.size());
        if (!"Game One".equals(gs.get(0).title) || gs.get(0).shaCount() != 2 || gs.get(0).files.length != 2) throw new AssertionError("listGames entry1");
        if (gs.get(1).shaCount() != 0) throw new AssertionError("listGames entry2 sha");
        pass += 2;
        if (!listInis(db).contains("a.ini")) throw new AssertionError("list");
        pass++;
        /* K-371: 백업 회전 — 6번 덮어써도 맨 처음 것이 .bak4에 남는다 */
        File rdb = new File(root, "rot");
        rdb.mkdirs();
        byte[] first = "v0-first\n".getBytes(StandardCharsets.UTF_8);
        saveIni(rdb, "m.ini", first, false);
        for (int i = 1; i <= 6; i++) {
            saveIni(rdb, "m.ini", ("v" + i + "\n").getBytes(StandardCharsets.UTF_8), false);
        }
        File bak4 = new File(rdb, "m.ini.bak4");
        if (!bak4.exists()) throw new AssertionError("bak4 missing");
        FileInputStream bin4 = new FileInputStream(bak4);
        byte[] b4 = new byte[(int) bak4.length()];
        bin4.read(b4); bin4.close();
        if (!new String(b4, StandardCharsets.UTF_8).equals("v0-first\n")) throw new AssertionError("bak4 is not first: " + new String(b4, StandardCharsets.UTF_8));
        pass++;
        byte[] lastBack = readIni(rdb, "m.ini");
        if (lastBack == null || !"v6\n".equals(new String(lastBack, StandardCharsets.UTF_8))) throw new AssertionError("rot final");
        pass++;
        return pass;
    }
}
