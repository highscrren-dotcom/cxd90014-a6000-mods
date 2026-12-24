package com.custom.sovietlens;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.hardware.Camera;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.Window;
import android.view.WindowManager;
import android.widget.LinearLayout;
import com.github.ma1co.openmemories.framework.DisplayManager;
import com.sony.scalar.hardware.CameraEx;
import com.sony.scalar.sysutil.ScalarInput;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

public class MainActivity extends Activity implements SurfaceHolder.Callback, CameraEx.ShutterListener {
    private static final double[] DISTANCES = new double[] {0.5, 0.7, 1.0, 1.5, 2.0, 3.0, 5.0, 8.0, 15.0};

    private final List pendingShots = new ArrayList();
    private DisplayManager displayManager;
    private SurfaceHolder surfaceHolder;
    private OsdOverlay overlay;
    private CameraEx cameraEx;
    private Camera normalCamera;
    private ExposureController exposure;
    private int lensIndex;
    private int apertureIndex;
    private int distanceIndex = 5;
    private boolean focalReducer;
    private boolean blackAndWhite;
    private boolean exifAccepted;
    private volatile boolean logFailed;
    private String openError;

    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(Color.rgb(16, 16, 16));

        overlay = new OsdOverlay(this);
        overlay.setBackgroundColor(Color.rgb(16, 16, 16));
        root.addView(overlay, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.FILL_PARENT, 150));

        SurfaceView surface = new SurfaceView(this);
        surfaceHolder = surface.getHolder();
        surfaceHolder.setType(SurfaceHolder.SURFACE_TYPE_PUSH_BUFFERS);
        root.addView(surface, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.FILL_PARENT, 0, 1f));
        setContentView(root);
        refreshHud();
    }

    protected void onResume() {
        super.onResume();
        try {
            displayManager = DisplayManager.create(this);
            displayManager.setColorDepth(DisplayManager.ColorDepth.LOW);
        } catch (Throwable ex) {
            openError = "экран: " + ex.getClass().getSimpleName();
        }
        notifyAppInfo();
        setAutoPowerOff(false);
        surfaceHolder.addCallback(this);
        refreshHud();
    }

    protected void onPause() {
        surfaceHolder.removeCallback(this);
        closeCamera();
        setAutoPowerOff(true);
        if (displayManager != null) {
            try {
                displayManager.setColorDepth(DisplayManager.ColorDepth.LOW);
            } catch (Throwable ignored) {
            }
            displayManager.release();
            displayManager = null;
        }
        super.onPause();
    }

    public void surfaceCreated(SurfaceHolder holder) {
        openCamera();
        if (normalCamera == null) {
            refreshHud();
            return;
        }
        try {
            normalCamera.setPreviewDisplay(holder);
            normalCamera.startPreview();
            if (exposure != null) {
                exposure.apply(blackAndWhite, currentFloor());
            }
        } catch (IOException ex) {
            openError = "превью: " + ex.getClass().getSimpleName();
        }
        refreshHud();
    }

    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
    }

    public void surfaceDestroyed(SurfaceHolder holder) {
        if (normalCamera != null) {
            try {
                normalCamera.stopPreview();
            } catch (Throwable ignored) {
            }
        }
    }

    public void onShutter(int status, CameraEx camera) {
        try {
            camera.cancelTakePicture();
        } catch (Throwable ignored) {
        }
        final ExifLogger.Shot shot;
        synchronized (pendingShots) {
            if (pendingShots.isEmpty()) {
                shot = null;
            } else {
                shot = (ExifLogger.Shot) pendingShots.remove(0);
            }
        }
        final boolean saved = status == CameraEx.ShutterListener.STATUS_OK && shot != null && ExifLogger.append(shot);
        if (shot != null && status == CameraEx.ShutterListener.STATUS_OK && !saved) {
            logFailed = true;
        }
        runOnUiThread(new Runnable() {
            public void run() {
                if (normalCamera != null) {
                    try {
                        normalCamera.startPreview();
                    } catch (Throwable ignored) {
                    }
                }
                refreshHud();
                if (overlay != null) {
                    overlay.hud.status = saved ? "кадр записан в лог" : overlay.hud.status;
                    overlay.invalidate();
                }
            }
        });
    }

    public boolean onKeyDown(int keyCode, KeyEvent event) {
        if (handleKey(event.getScanCode(), event)) {
            return true;
        }
        if (event.getScanCode() != keyCode && handleKey(keyCode, event)) {
            return true;
        }
        return super.onKeyDown(keyCode, event);
    }

    public boolean onKeyUp(int keyCode, KeyEvent event) {
        if (knownKey(event.getScanCode()) || knownKey(keyCode)) {
            return true;
        }
        return super.onKeyUp(keyCode, event);
    }

    private boolean handleKey(int code, KeyEvent event) {
        if (!knownKey(code)) {
            return false;
        }
        if (event.getRepeatCount() > 0 && !dialKey(code)) {
            return true;
        }
        if (code == ScalarInput.ISV_KEY_UP) {
            shiftLens(1);
        } else if (code == ScalarInput.ISV_KEY_DOWN) {
            shiftLens(-1);
        } else if (code == ScalarInput.ISV_DIAL_1_CLOCKWISE || code == ScalarInput.ISV_DIAL_2_CLOCKWISE) {
            shiftAperture(1);
        } else if (code == ScalarInput.ISV_DIAL_1_COUNTERCW || code == ScalarInput.ISV_DIAL_2_COUNTERCW) {
            shiftAperture(-1);
        } else if (code == ScalarInput.ISV_KEY_AEL) {
            focalReducer = !focalReducer;
            applyExposure();
        } else if (code == ScalarInput.ISV_KEY_FN || code == ScalarInput.ISV_KEY_LEFT) {
            blackAndWhite = !blackAndWhite;
            applyExposure();
        } else if (code == ScalarInput.ISV_KEY_ENTER) {
            distanceIndex = (distanceIndex + 1) % DISTANCES.length;
        } else if (code == ScalarInput.ISV_KEY_RIGHT) {
            distanceIndex = (distanceIndex + DISTANCES.length - 1) % DISTANCES.length;
        } else if (code == ScalarInput.ISV_KEY_MENU || code == ScalarInput.ISV_KEY_SK1) {
            if (exposure != null) {
                exposure.setKeeper(!exposure.keeper());
            }
        } else if (code == ScalarInput.ISV_KEY_S1_1 || code == ScalarInput.ISV_KEY_CUSTOM1) {
            magnify();
        } else if (code == ScalarInput.ISV_KEY_S2) {
            shoot();
        } else if (code == ScalarInput.ISV_KEY_DELETE || code == ScalarInput.ISV_KEY_SK2) {
            finish();
        }
        refreshHud();
        return true;
    }

    private static boolean dialKey(int code) {
        return code == ScalarInput.ISV_DIAL_1_CLOCKWISE
                || code == ScalarInput.ISV_DIAL_1_COUNTERCW
                || code == ScalarInput.ISV_DIAL_2_CLOCKWISE
                || code == ScalarInput.ISV_DIAL_2_COUNTERCW;
    }

    private static boolean knownKey(int code) {
        return code == ScalarInput.ISV_KEY_UP
                || code == ScalarInput.ISV_KEY_DOWN
                || code == ScalarInput.ISV_KEY_LEFT
                || code == ScalarInput.ISV_KEY_RIGHT
                || code == ScalarInput.ISV_KEY_ENTER
                || code == ScalarInput.ISV_KEY_FN
                || code == ScalarInput.ISV_KEY_AEL
                || code == ScalarInput.ISV_KEY_MENU
                || code == ScalarInput.ISV_KEY_SK1
                || code == ScalarInput.ISV_KEY_S1_1
                || code == ScalarInput.ISV_KEY_S1_2
                || code == ScalarInput.ISV_KEY_S2
                || code == ScalarInput.ISV_KEY_CUSTOM1
                || code == ScalarInput.ISV_KEY_DELETE
                || code == ScalarInput.ISV_KEY_SK2
                || dialKey(code);
    }

    private void shiftLens(int delta) {
        int count = LensProfile.PRESETS.length;
        lensIndex = (lensIndex + delta + count) % count;
        apertureIndex = 0;
        applyExposure();
    }

    private void shiftAperture(int delta) {
        LensProfile lens = currentLens();
        int next = apertureIndex + delta;
        if (next < 0) {
            next = 0;
        }
        if (next >= lens.stopCount()) {
            next = lens.stopCount() - 1;
        }
        apertureIndex = next;
    }

    private void applyExposure() {
        if (exposure == null) {
            return;
        }
        exposure.apply(blackAndWhite, currentFloor());
    }

    private int currentFloor() {
        return OpticsMath.getMinShutterDenominator(currentLens().focalLengthMm, focalReducer);
    }

    private LensProfile currentLens() {
        return LensProfile.PRESETS[lensIndex];
    }

    private void magnify() {
        if (cameraEx == null) {
            return;
        }
        try {
            cameraEx.setAutoPreviewMagnification();
            openError = null;
        } catch (Throwable ex) {
            openError = "лупа недоступна";
        }
    }

    private void shoot() {
        if (cameraEx == null) {
            return;
        }
        LensProfile lens = currentLens();
        double ring = lens.apertureAt(apertureIndex);
        exifAccepted = CameraExif.write(cameraEx, lens, ring, focalReducer);
        ExifLogger.Shot shot = ExifLogger.prepare(lens, ring, focalReducer);
        synchronized (pendingShots) {
            pendingShots.add(shot);
        }
        try {
            cameraEx.burstableTakePicture();
        } catch (Throwable ex) {
            synchronized (pendingShots) {
                if (!pendingShots.isEmpty()) {
                    pendingShots.remove(pendingShots.size() - 1);
                }
            }
            openError = "спуск: " + ex.getClass().getSimpleName();
        }
    }

    private void openCamera() {
        if (cameraEx != null) {
            return;
        }
        openError = null;
        try {
            cameraEx = CameraEx.open(0, null);
        } catch (Throwable ex) {
            cameraEx = null;
            openError = "камера: " + ex.getClass().getSimpleName();
            return;
        }
        if (cameraEx == null) {
            openError = "камера не открылась";
            return;
        }
        try {
            normalCamera = cameraEx.getNormalCamera();
            exposure = new ExposureController(cameraEx);
            cameraEx.setShutterListener(this);
        } catch (Throwable ex) {
            openError = "камера: " + ex.getClass().getSimpleName();
            return;
        }
        try {
            cameraEx.setShutterSpeedChangeListener(new CameraEx.ShutterSpeedChangeListener() {
            public void onShutterSpeedChange(final CameraEx.ShutterSpeedInfo info, CameraEx camera) {
                runOnUiThread(new Runnable() {
                    public void run() {
                        if (exposure == null) {
                            return;
                        }
                        exposure.onSpeed(info.currentShutterSpeed_n, info.currentShutterSpeed_d);
                        refreshHud();
                    }
                });
            }
        });
        } catch (Throwable ignored) {
        }
        try {
            cameraEx.setAutoISOSensitivityListener(new CameraEx.AutoISOSensitivityListener() {
                public void onChanged(final int iso, CameraEx camera) {
                    runOnUiThread(new Runnable() {
                        public void run() {
                            if (exposure == null) {
                                return;
                            }
                            exposure.onIso(iso);
                            refreshHud();
                        }
                    });
                }
            });
        } catch (Throwable ignored) {
        }
    }

    private void closeCamera() {
        Camera cam = normalCamera;
        CameraEx ex = cameraEx;
        normalCamera = null;
        cameraEx = null;
        exposure = null;
        if (cam != null) {
            try {
                cam.stopPreview();
            } catch (Throwable ignored) {
            }
        }
        if (ex != null) {
            try {
                ex.stopPreviewMagnification();
            } catch (Throwable ignored) {
            }
            try {
                ex.release();
            } catch (Throwable ignored) {
            }
        }
    }

    private void refreshHud() {
        if (overlay == null) {
            return;
        }
        LensProfile lens = currentLens();
        double ring = lens.apertureAt(apertureIndex);
        double focal = OpticsMath.getEffectiveFocalLength(lens.focalLengthMm, focalReducer);
        double effectiveAperture = OpticsMath.getEffectiveAperture(ring, focalReducer);
        double hyperfocal = OpticsMath.getHyperfocalMeters(lens.focalLengthMm, ring, focalReducer);
        double focus = DISTANCES[distanceIndex];
        double[] bounds = OpticsMath.getDofBounds(lens.focalLengthMm, ring, focus, focalReducer);
        int floor = currentFloor();
        OsdOverlay.Hud hud = overlay.hud;
        hud.title = lens.name + (focalReducer ? "  ·  0.71x  ·  " : "  ·  M42  ·  ")
                + String.format(Locale.US, "%.0f мм", focal);
        String apertureText = String.format(Locale.US, "f/%.1f", ring);
        if (focalReducer) {
            apertureText = apertureText + String.format(Locale.US, " → f/%.1f", effectiveAperture);
        }
        String isoText = "ISO меню";
        if (exposure != null && exposure.liveIso() > 0) {
            isoText = "ISO " + exposure.liveIso();
        }
        String color = exposure == null ? (blackAndWhite ? "Ч/Б" : "цвет") : exposure.colorNote();
        hud.exposure = apertureText + "  ·  min 1/" + floor + "  ·  " + color + "  ·  " + isoText;
        hud.dof = "ГФ " + meters(hyperfocal) + "  ·  фокус " + meters(focus)
                + "  ·  " + meters(bounds[0]) + " – " + meters(bounds[1]);
        hud.warning = openError != null || logFailed;
        if (openError != null) {
            hud.status = openError;
        } else if (exposure != null && exposure.note().length() > 0) {
            hud.status = exposure.note();
            if (logFailed) {
                hud.status = hud.status + "  ·  лог не записан";
            }
        } else if (logFailed) {
            hud.status = "лог не записан";
        } else {
            hud.status = exifAccepted ? "EXIF камеры + CSV" : "EXIF через CSV";
        }
        overlay.invalidate();
    }

    private static String meters(double value) {
        if (Double.isInfinite(value)) {
            return "inf";
        }
        if (value >= 20.0) {
            return String.format(Locale.US, "%.0f м", value);
        }
        if (value >= 10.0) {
            return String.format(Locale.US, "%.1f м", value);
        }
        return String.format(Locale.US, "%.2f м", value);
    }

    private void notifyAppInfo() {
        Intent intent = new Intent("com.android.server.DAConnectionManagerService.AppInfoReceive");
        intent.putExtra("package_name", getComponentName().getPackageName());
        intent.putExtra("class_name", getComponentName().getClassName());
        sendBroadcast(intent);
    }

    private void setAutoPowerOff(boolean enable) {
        Intent intent = new Intent("com.android.server.DAConnectionManagerService.apo");
        intent.putExtra("apo_info", enable ? "APO/NORMAL" : "APO/NO");
        sendBroadcast(intent);
    }
}
