package com.custom.sovietlens;

import android.hardware.Camera;
import android.util.Pair;
import com.sony.scalar.hardware.CameraEx;

import java.util.List;

final class ExposureController {
    private final CameraEx cameraEx;
    private final Camera camera;
    private int floorDenom = 100;
    private boolean nativeFloor;
    private boolean keeper = true;
    private boolean isoAuto;
    private int liveIso;
    private int lastSlowDenom = -1;
    private int stuck;
    private int originalLimit;
    private boolean hadOriginal;
    private String colorNote = "цвет";
    private String note = "";

    ExposureController(CameraEx cameraEx) {
        this.cameraEx = cameraEx;
        this.camera = cameraEx.getNormalCamera();
    }

    void setKeeper(boolean keeper) {
        this.keeper = keeper;
        stuck = 0;
    }

    boolean keeper() {
        return keeper;
    }

    int liveIso() {
        return liveIso;
    }

    String colorNote() {
        return colorNote;
    }

    String note() {
        return note;
    }

    void onIso(int iso) {
        if (iso > 0) {
            liveIso = iso;
        }
    }

    void apply(boolean blackAndWhite, int floorDenom) {
        this.floorDenom = floorDenom;
        stuck = 0;
        lastSlowDenom = -1;
        nativeFloor = false;
        if (camera == null) {
            note = "нет камеры";
            return;
        }
        try {
            Camera.Parameters params = camera.getParameters();
            CameraEx.ParametersModifier modifier = cameraEx.createParametersModifier(params);
            applyColor(modifier, blackAndWhite);
            applyDrive(modifier);
            applyIso(modifier);
            boolean triedLimit = armLimit(modifier, floorDenom);
            try {
                camera.setParameters(params);
            } catch (RuntimeException rejected) {
                triedLimit = false;
                note = "параметры отклонены";
                applyWithoutLimit(blackAndWhite);
            }
            if (triedLimit) {
                confirmLimit(floorDenom);
            } else if (note.length() == 0) {
                note = "мин. выдержка шагом";
            }
        } catch (Throwable ex) {
            note = "экспозиция: " + ex.getClass().getSimpleName();
        }
        kickCurrentSpeed();
    }

    void onSpeed(int numerator, int denominator) {
        if (!keeper || nativeFloor) {
            return;
        }
        if (numerator <= 0 || denominator <= 0) {
            return;
        }
        if ((long) numerator * floorDenom <= (long) denominator) {
            stuck = 0;
            note = "выдержка не короче 1/" + floorDenom;
            return;
        }
        if (denominator == lastSlowDenom) {
            stuck++;
            if (stuck > 2) {
                note = "выдержка не сдвигается, режим P или A";
                return;
            }
        } else {
            stuck = 0;
            lastSlowDenom = denominator;
        }
        try {
            cameraEx.incrementShutterSpeed();
            note = "держу 1/" + floorDenom;
        } catch (Throwable ex) {
            keeper = false;
            note = "шаг выдержки недоступен";
        }
    }

    private void applyWithoutLimit(boolean blackAndWhite) {
        Camera.Parameters params = camera.getParameters();
        CameraEx.ParametersModifier modifier = cameraEx.createParametersModifier(params);
        applyColor(modifier, blackAndWhite);
        applyDrive(modifier);
        applyIso(modifier);
        camera.setParameters(params);
        note = "мин. выдержка шагом";
    }

    private void applyColor(CameraEx.ParametersModifier modifier, boolean blackAndWhite) {
        String want = blackAndWhite
                ? CameraEx.ParametersModifier.COLOR_MODE_MONO
                : CameraEx.ParametersModifier.COLOR_MODE_STANDARD;
        List modes = modifier.getSupportedColorModes();
        if (modes != null && modes.contains(want)) {
            modifier.setColorMode(want);
            colorNote = blackAndWhite ? "Ч/Б" : "цвет";
        } else if (blackAndWhite) {
            colorNote = "ч/б нет в камере";
        } else {
            colorNote = "цвет";
        }
    }

    private void applyDrive(CameraEx.ParametersModifier modifier) {
        List drives = modifier.getSupportedDriveModes();
        if (drives != null && drives.contains(CameraEx.ParametersModifier.DRIVE_MODE_SINGLE)) {
            modifier.setDriveMode(CameraEx.ParametersModifier.DRIVE_MODE_SINGLE);
        }
    }

    private void applyIso(CameraEx.ParametersModifier modifier) {
        List isos = modifier.getSupportedISOSensitivities();
        if (isos != null && isos.contains(Integer.valueOf(0))) {
            modifier.setISOSensitivity(0);
            isoAuto = true;
        }
    }

    private boolean armLimit(CameraEx.ParametersModifier modifier, int floorDenom) {
        hadOriginal = false;
        if (!modifier.isSupportedAutoShutterSpeedLowLimit()) {
            return false;
        }
        originalLimit = modifier.getAutoShutterSpeedLowLimit();
        hadOriginal = true;
        modifier.setAutoShutterSpeedLowLimit(floorDenom);
        return true;
    }

    private void confirmLimit(int floorDenom) {
        int read = Integer.MIN_VALUE;
        try {
            read = readLimit();
        } catch (Throwable ignored) {
        }
        if (read == floorDenom) {
            nativeFloor = true;
            note = "лимит камеры 1/" + floorDenom;
            return;
        }
        nativeFloor = false;
        if (hadOriginal) {
            restoreLimit(originalLimit);
        }
        note = "мин. выдержка шагом";
    }

    private void restoreLimit(int original) {
        try {
            Camera.Parameters params = camera.getParameters();
            CameraEx.ParametersModifier modifier = cameraEx.createParametersModifier(params);
            modifier.setAutoShutterSpeedLowLimit(original);
            camera.setParameters(params);
        } catch (Throwable ignored) {
        }
    }

    private int readLimit() {
        Camera.Parameters params = camera.getParameters();
        CameraEx.ParametersModifier modifier = cameraEx.createParametersModifier(params);
        return modifier.getAutoShutterSpeedLowLimit();
    }

    private void kickCurrentSpeed() {
        if (nativeFloor || !keeper) {
            return;
        }
        try {
            Camera.Parameters params = camera.getParameters();
            CameraEx.ParametersModifier modifier = cameraEx.createParametersModifier(params);
            Pair speed = modifier.getShutterSpeed();
            if (speed != null) {
                onSpeed(number(speed.first), number(speed.second));
            }
        } catch (Throwable ignored) {
        }
    }

    private static int number(Object value) {
        if (value instanceof Number) {
            return ((Number) value).intValue();
        }
        return -1;
    }
}
