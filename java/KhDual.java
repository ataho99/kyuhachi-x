package org.libsdl.app;

import android.app.Presentation;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;
import android.view.Display;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import java.io.File;
import java.io.FileWriter;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

// v076a 단계 1: 듀얼스크린 기기의 보조(아래) 화면에 Presentation + 단색 SurfaceView 를 띄우고 터치 좌표를 로그로만 남긴다.
// 게임·입력 경로에는 연결하지 않는다. 보조 화면이 없는 기기(노바 등)에서는 아무것도 만들지 않는다.
// 로그: <앱 외부 files>/logs/kh_dual_step1.txt (+ logcat 태그 KhDual)
final class KhDual {
    private static final String TAG = "KhDual";
    private static final String BUILD = "v076a step1";

    private final KhActivity act;
    private final Handler h = new Handler(Looper.getMainLooper());
    private final SimpleDateFormat tf = new SimpleDateFormat("HH:mm:ss.SSS", Locale.US);
    private DisplayManager dm;
    private DisplayManager.DisplayListener dl;
    private boolean registered = false;
    private Pres pres;
    private FileWriter lf;
    private long lastMoveMs = 0;
    private int svW = 0, svH = 0;
    private float lastX = -1, lastY = -1;
    private String lastTouch = "-";
    private SurfaceHolder holder;

    KhDual(KhActivity a) { act = a; }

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
            Display t = findPresentationDisplay();
            if (t == null) {
                if (pres != null) log("보조 화면 없음 -> 닫음");
                dismiss();
                return;
            }
            if (pres != null && pres.getDisplay() != null && pres.getDisplay().getDisplayId() == t.getDisplayId()) return;
            dismiss();
            show(t);
        } catch (Throwable e) { log("refresh fail " + e); }
    }

    private void show(Display d) {
        try {
            Point sz = new Point();
            d.getRealSize(sz);
            log("show on display id=" + d.getDisplayId() + " name=" + d.getName() + " flags=0x" + Integer.toHexString(d.getFlags()) + " real=" + sz.x + "x" + sz.y + " own=" + act.getWindowManager().getDefaultDisplay().getDisplayId());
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
        try { pres.dismiss(); } catch (Throwable t) { log("dismiss fail " + t); }
        pres = null;
        holder = null;
        log("presentation 닫음");
    }

    private class Pres extends Presentation {
        Pres(Context c, Display d) { super(c, d); }

        @Override
        protected void onCreate(Bundle b) {
            super.onCreate(b);
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL);
            SurfaceView sv = new SurfaceView(getContext());
            sv.getHolder().addCallback(new SurfaceHolder.Callback() {
                public void surfaceCreated(SurfaceHolder hd) { holder = hd; log("surfaceCreated"); draw(); }
                public void surfaceChanged(SurfaceHolder hd, int fmt, int w, int hh) { holder = hd; svW = w; svH = hh; log("surfaceChanged " + w + "x" + hh); draw(); }
                public void surfaceDestroyed(SurfaceHolder hd) { log("surfaceDestroyed"); holder = null; }
            });
            sv.setOnTouchListener(new View.OnTouchListener() {
                public boolean onTouch(View v, MotionEvent e) { touch(v, e); return true; }
            });
            setContentView(sv);
        }
    }

    private void touch(View v, MotionEvent e) {
        try {
            int a = e.getActionMasked();
            int n = e.getPointerCount();
            if (a == MotionEvent.ACTION_MOVE) {
                long now = SystemClock.uptimeMillis();
                if (now - lastMoveMs < 80) return;
                lastMoveMs = now;
                for (int i = 0; i < n; i++) log("MOVE p" + e.getPointerId(i) + " x=" + (int) e.getX(i) + " y=" + (int) e.getY(i));
                lastX = e.getX(0); lastY = e.getY(0);
                lastTouch = "MOVE " + (int) lastX + "," + (int) lastY;
            } else {
                int idx = e.getActionIndex();
                String nm = MotionEvent.actionToString(a);
                int x = (int) e.getX(idx), y = (int) e.getY(idx);
                log(nm + " p" + e.getPointerId(idx) + " x=" + x + " y=" + y + " n=" + n + " view=" + v.getWidth() + "x" + v.getHeight()
                    + " dev=" + e.getDeviceId() + " src=0x" + Integer.toHexString(e.getSource()) + " disp=" + (v.getDisplay() != null ? v.getDisplay().getDisplayId() : -1));
                if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) { lastX = -1; lastY = -1; }
                else { lastX = x; lastY = y; }
                lastTouch = nm + " " + x + "," + y;
            }
            draw();
        } catch (Throwable t) { log("touch fail " + t); }
    }

    private void draw() {
        SurfaceHolder hd = holder;
        if (hd == null) return;
        Canvas c = null;
        try {
            c = hd.lockCanvas();
            if (c == null) return;
            c.drawColor(0xFF0B3C3C);
            Paint p = new Paint();
            p.setAntiAlias(true);
            p.setColor(0xFFE0FFFF);
            p.setTextSize(44);
            c.drawText("KYUHACHI X DUAL  " + BUILD, 40, 90, p);
            p.setTextSize(34);
            c.drawText("surface " + svW + " x " + svH, 40, 150, p);
            c.drawText("touch: " + lastTouch, 40, 210, p);
            if (lastX >= 0) {
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(5);
                p.setColor(0xFFFFE000);
                c.drawCircle(lastX, lastY, 44, p);
                c.drawLine(lastX - 70, lastY, lastX + 70, lastY, p);
                c.drawLine(lastX, lastY - 70, lastX, lastY + 70, p);
            }
        } catch (Throwable t) {
            log("draw fail " + t);
        } finally {
            if (c != null) { try { hd.unlockCanvasAndPost(c); } catch (Throwable t) { } }
        }
    }

    private synchronized void log(String s) {
        Log.i(TAG, s);
        try {
            if (lf == null) {
                File dir = act.getExternalFilesDir(null);
                if (dir == null) dir = act.getFilesDir();
                File ld = new File(dir, "logs");
                ld.mkdirs();
                lf = new FileWriter(new File(ld, "kh_dual_step1.txt"), true);
                lf.write(tf.format(new Date()) + " == KhDual " + BUILD + " pid=" + android.os.Process.myPid() + "\n");
            }
            lf.write(tf.format(new Date()) + " " + s + "\n");
            lf.flush();
        } catch (Throwable t) { }
    }
}
