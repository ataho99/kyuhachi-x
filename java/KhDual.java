package org.libsdl.app;

import android.app.Presentation;
import android.content.Context;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.DisplayMetrics;
import android.util.Log;
import android.view.Display;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.FrameLayout;
import java.io.File;
import java.io.FileWriter;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

// v076b: 듀얼스크린 기기의 보조(아래) 화면 조작판. Presentation 안의 SurfaceView 의 Surface 를 네이티브로 넘기면 gl 스레드가 두 번째 EGLSurface 로 그린다.
// 터치는 MotionEvent 를 그대로 네이티브로 넘긴다(레이아웃·판정은 전부 C++). 보조 화면이 없는 기기(노바 등)에서는 아무것도 만들지 않는다.
// 로그: <앱 외부 files>/logs/kh_dual_v076b.txt (+ logcat 태그 KhDual)
final class KhDual {
    private static final String TAG = "KhDual";
    private static final String BUILD = "v076b";

    private static native void nativeSurface(Surface s, int w, int h, float dens);
    private static native void nativeTouch(int act, int pid, float x, float y, int vw, int vh);

    private final KhActivity act;
    private final Handler h = new Handler(Looper.getMainLooper());
    private final SimpleDateFormat tf = new SimpleDateFormat("HH:mm:ss.SSS", Locale.US);
    private DisplayManager dm;
    private DisplayManager.DisplayListener dl;
    private boolean registered = false;
    private Pres pres;
    private FileWriter lf;
    private float dens = 2.625f;
    private int logn = 0;

    private volatile boolean want = true;   // K-339: false = 싱글(보조 화면을 안 씀)

    KhDual(KhActivity a) { act = a; want = readWant(); }

    // K-339: 네이티브가 설정을 읽기 전에 onResume 이 먼저 온다 -> 싱글인데 조작판이 잠깐 떠 다른 앱을 덮지 않게 settings.ini 를 직접 읽는다
    private boolean readWant() {
        try {
            File dir = act.getExternalFilesDir(null);
            if (dir == null) return true;
            java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(new File(dir, "settings.ini")));
            try { String l; while ((l = r.readLine()) != null) { l = l.trim(); if (l.startsWith("dualscr=")) return !l.equals("dualscr=0"); } } finally { r.close(); }
        } catch (Throwable t) { }
        return true;
    }

    boolean isShowing() { return pres != null; }   // K-377: 조작판 Presentation이 떠 있는가

    void setWant(boolean w) {
        if (want == w) return;
        want = w; log("K339 want=" + w);
        h.post(new Runnable() { public void run() { if (registered) refresh(); } });
    }

    void onResume() {
        try {
            if (dm == null) dm = (DisplayManager) act.getSystemService(Context.DISPLAY_SERVICE);
            if (dm == null) { log("no DisplayManager"); return; }
            if (dl == null) {
                dl = new DisplayManager.DisplayListener() {
                    public void onDisplayAdded(int id) { log("displayAdded " + id); postRefresh(); }
                    public void onDisplayRemoved(int id) { log("displayRemoved " + id); postRefresh(); }
                    public void onDisplayChanged(int id) { }
                };
            }
            if (!registered) { dm.registerDisplayListener(dl, h); registered = true; }
            refresh();
        } catch (Throwable t) { log("onResume fail " + t); }
    }

    void onPause() {
        try {
            if (registered && dm != null && dl != null) { dm.unregisterDisplayListener(dl); registered = false; }
        } catch (Throwable t) { log("onPause unregister fail " + t); }
        dismiss();
    }

    void onDestroy() {
        onPause();
        synchronized (this) {
            try { if (lf != null) { lf.close(); lf = null; } } catch (Throwable t) { }
        }
    }

    private void postRefresh() {
        h.post(new Runnable() { public void run() { refresh(); } });
    }

    private Display findPresentationDisplay() {
        Display[] ds = dm.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION);
        int own = act.getWindowManager().getDefaultDisplay().getDisplayId();
        if (ds == null) return null;
        for (int i = 0; i < ds.length; i++) {
            if (ds[i].getDisplayId() != own) return ds[i];
        }
        return null;
    }

    private void refresh() {
        try {
            if (!want) { dismiss(); return; }   // K-339
            Display t = findPresentationDisplay();
            if (t == null) {
                if (pres != null) log("보조 화면 없음 -> 닫음");
                dismiss();
                return;
            }
            if (pres != null && pres.getDisplay() != null && pres.getDisplay().getDisplayId() == t.getDisplayId()) { pres.hideBars(); return; }   // K-387: 이미 떠 있어도 다시 감춘다
            dismiss();
            show(t);
        } catch (Throwable e) { log("refresh fail " + e); }
    }

    private void show(Display d) {
        try {
            Point sz = new Point();
            d.getRealSize(sz);
            DisplayMetrics dmx = new DisplayMetrics();
            d.getRealMetrics(dmx);
            dens = dmx.density > 0.5f ? dmx.density : 2.625f;
            log("show on display id=" + d.getDisplayId() + " name=" + d.getName() + " flags=0x" + Integer.toHexString(d.getFlags()) + " real=" + sz.x + "x" + sz.y + " dens=" + dens + " own=" + act.getWindowManager().getDefaultDisplay().getDisplayId());
            pres = new Pres(act, d);
            pres.show();
            log("presentation.show() 호출됨");
        } catch (Throwable e) {
            log("show fail " + e);
            pres = null;
        }
    }

    private void dismiss() {
        if (pres == null) return;
        try { nativeSurface(null, 0, 0, 0f); } catch (Throwable t) { }
        try { pres.dismiss(); } catch (Throwable t) { log("dismiss fail " + t); }
        pres = null;
        log("presentation 닫음");
    }

    private class Pres extends Presentation {
        Pres(Context c, Display d) { super(c, d); }

        // K-387: 아래 화면 위에 안드로이드 상태 줄(시계·배터리)과 내비게이션 줄이 겹치지 않게 감춘다. 끌면 잠깐 보이는 꼴(BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE), KhActivity.hideBars_ 와 같은 방식
        void hideBars() {
            try {
                if (Build.VERSION.SDK_INT >= 30) {
                    getWindow().setDecorFitsSystemWindows(false);
                    WindowInsetsController c = getWindow().getInsetsController();
                    if (c != null) { c.hide(WindowInsets.Type.systemBars()); c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE); }
                } else {
                    getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
                }
            } catch (Throwable t) { log("hideBars fail " + t); }
        }

        @Override
        public void onWindowFocusChanged(boolean hasFocus) {
            super.onWindowFocusChanged(hasFocus);
            if (hasFocus) hideBars();   // K-387: 초점이 돌아올 때마다 다시 감춘다
        }

        @Override
        protected void onCreate(Bundle b) {
            super.onCreate(b);
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL);
            SurfaceView sv = new SurfaceView(getContext());
            sv.getHolder().addCallback(new SurfaceHolder.Callback() {
                public void surfaceCreated(SurfaceHolder hd) { log("surfaceCreated"); }
                public void surfaceChanged(SurfaceHolder hd, int fmt, int w, int hh) {
                    log("surfaceChanged " + w + "x" + hh);
                    try { nativeSurface(hd.getSurface(), w, hh, dens); } catch (Throwable t) { log("nativeSurface fail " + t); }
                }
                public void surfaceDestroyed(SurfaceHolder hd) {
                    log("surfaceDestroyed");
                    try { nativeSurface(null, 0, 0, 0f); } catch (Throwable t) { log("nativeSurface(null) fail " + t); }
                }
            });
            sv.setOnTouchListener(new View.OnTouchListener() {
                public boolean onTouch(View v, MotionEvent e) { touch(v, e); return true; }
            });
            // K-390·K-391: 보조 화면의 상태 줄은 이 창이 감출 권한이 없다(SecondaryDisplayLauncher가 쥐고 NOT_FOCUSABLE). 위는 보이는 statusBars, 아래는 navigationBars 전체가 아니라 tappableElement의 bottom(손잡이만 있으면 0, 단추 셋 줄이면 그 높이)만큼 안쪽 여백을 주고 나머지는 검은색으로 둔다. 여백이 바뀌면 SurfaceView 크기가 바뀌어 surfaceChanged로 새 크기가 native에 간다.
            FrameLayout root = new FrameLayout(getContext());
            root.setBackgroundColor(0xFF000000);
            root.addView(sv);
            root.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
                private int lastTop = -1, lastBottom = -1;
                public WindowInsets onApplyWindowInsets(View v, WindowInsets insets) {
                    int top = 0, bottom = 0;
                    try {
                        if (Build.VERSION.SDK_INT >= 30) {
                            if (insets.isVisible(WindowInsets.Type.statusBars())) top = insets.getInsets(WindowInsets.Type.statusBars()).top;
                            if (insets.isVisible(WindowInsets.Type.tappableElement())) bottom = insets.getInsets(WindowInsets.Type.tappableElement()).bottom;
                        }
                    } catch (Throwable t) { log("insets fail " + t); }
                    v.setPadding(0, top, 0, bottom);
                    if (top != lastTop || bottom != lastBottom) { lastTop = top; lastBottom = bottom; log("insets top=" + top + " bottom=" + bottom + " view=" + v.getWidth() + "x" + v.getHeight()); }
                    return insets;
                }
            });
            setContentView(root);
            root.requestApplyInsets();
            hideBars();   // K-387: 창을 띄울 때 감춘다
        }
    }

    private void touch(View v, MotionEvent e) {
        try {
            int a = e.getActionMasked();
            int vw = v.getWidth(), vh = v.getHeight();
            if (a == MotionEvent.ACTION_MOVE) {
                for (int i = 0; i < e.getPointerCount(); i++) nativeTouch(2, e.getPointerId(i), e.getX(i), e.getY(i), vw, vh);
            } else if (a == MotionEvent.ACTION_CANCEL) {
                for (int i = 0; i < e.getPointerCount(); i++) nativeTouch(3, e.getPointerId(i), e.getX(i), e.getY(i), vw, vh);
            } else {
                int idx = e.getActionIndex();
                if (logn < 40) { logn++; log(MotionEvent.actionToString(a) + " p" + e.getPointerId(idx) + " x=" + (int) e.getX(idx) + " y=" + (int) e.getY(idx) + " view=" + vw + "x" + vh + " dev=" + e.getDeviceId() + " src=0x" + Integer.toHexString(e.getSource()) + " disp=" + (v.getDisplay() != null ? v.getDisplay().getDisplayId() : -1)); }
                nativeTouch(a, e.getPointerId(idx), e.getX(idx), e.getY(idx), vw, vh);
            }
        } catch (Throwable t) { log("touch fail " + t); }
    }

    private synchronized void log(String s) {
        Log.i(TAG, s);
        try {
            if (lf == null) {
                File dir = act.getExternalFilesDir(null);
                if (dir == null) dir = act.getFilesDir();
                File ld = new File(dir, "logs");
                ld.mkdirs();
                lf = new FileWriter(new File(ld, "kh_dual_v076b.txt"), true);
                lf.write(tf.format(new Date()) + " == KhDual " + BUILD + " pid=" + android.os.Process.myPid() + "\n");
            }
            lf.write(tf.format(new Date()) + " " + s + "\n");
            lf.flush();
        } catch (Throwable t) { }
    }
}
