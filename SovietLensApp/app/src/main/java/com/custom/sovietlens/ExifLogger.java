package com.custom.sovietlens;

import android.os.Environment;
import com.sony.scalar.sysutil.PlainCalendar;
import com.sony.scalar.sysutil.TimeUtil;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.Locale;

public final class ExifLogger {
    public static final String FILE_NAME = "SOVIET_LENS.csv";
    static final String HEADER = "DateTime,LensModel,FocalLength,FocalLength35mm,FNumber,Adapter,RingFNumber\n";

    private ExifLogger() {
    }

    public static final class Shot {
        public final String stamp;
        public final String model;
        public final String focal;
        public final String focal35;
        public final String fNumber;
        public final String adapter;
        public final String ring;

        Shot(String stamp, String model, String focal, String focal35, String fNumber, String adapter, String ring) {
            this.stamp = stamp;
            this.model = model;
            this.focal = focal;
            this.focal35 = focal35;
            this.fNumber = fNumber;
            this.adapter = adapter;
            this.ring = ring;
        }
    }

    public static Shot prepare(LensProfile lens, double ringAperture, boolean focalReducer) {
        double focal = OpticsMath.getEffectiveFocalLength(lens.focalLengthMm, focalReducer);
        double fNumber = OpticsMath.getEffectiveAperture(ringAperture, focalReducer);
        int focal35 = (int) Math.round(focal * OpticsMath.CROP_FACTOR);
        String adapter = focalReducer ? "0.71" : "1";
        return new Shot(
                cameraStamp(),
                lens.exifName(focalReducer),
                formatDecimal(focal),
                Integer.toString(focal35),
                formatDecimal(fNumber),
                adapter,
                formatDecimal(ringAperture));
    }

    public static synchronized boolean append(Shot shot) {
        FileOutputStream out = null;
        try {
            File file = logFile();
            boolean fresh = !file.exists() || file.length() == 0L;
            out = new FileOutputStream(file, true);
            if (fresh) {
                out.write(HEADER.getBytes("UTF-8"));
            }
            out.write(line(shot).getBytes("UTF-8"));
            out.flush();
            out.getFD().sync();
            return true;
        } catch (IOException ex) {
            return false;
        } finally {
            if (out != null) {
                try {
                    out.close();
                } catch (IOException ignored) {
                }
            }
        }
    }

    static String line(Shot shot) {
        return shot.stamp + "," + csv(shot.model) + "," + shot.focal + "," + shot.focal35
                + "," + shot.fNumber + "," + shot.adapter + "," + shot.ring + "\n";
    }

    static File logFile() {
        return new File(storageRoot(), FILE_NAME);
    }

    static File storageRoot() {
        String[] candidates = new String[] {"/mnt/sd", "/mnt/sdcard", "/mnt/extsd"};
        File writable = null;
        for (int i = 0; i < candidates.length; i++) {
            File dir = new File(candidates[i]);
            if (!dir.isDirectory() || !dir.canWrite()) {
                continue;
            }
            if (new File(dir, "DCIM").isDirectory()) {
                return dir;
            }
            if (writable == null) {
                writable = dir;
            }
        }
        if (writable != null) {
            return writable;
        }
        File external = Environment.getExternalStorageDirectory();
        if (external != null) {
            return external;
        }
        return new File("/mnt/sd");
    }

    private static String cameraStamp() {
        try {
            PlainCalendar calendar = TimeUtil.getCurrentCalendar();
            return formatWallClock(calendar.year, calendar.month, calendar.day,
                    calendar.hour, calendar.minute, calendar.second);
        } catch (Throwable ignored) {
            return "";
        }
    }

    static String formatWallClock(int year, int month, int day, int hour, int minute, int second) {
        return String.format(Locale.US, "%04d:%02d:%02d %02d:%02d:%02d",
                year, month, day, hour, minute, second);
    }

    private static String formatDecimal(double value) {
        return String.format(Locale.US, "%.1f", value);
    }

    private static String csv(String value) {
        if (value.indexOf(',') < 0 && value.indexOf('"') < 0 && value.indexOf('\n') < 0) {
            return value;
        }
        StringBuffer escaped = new StringBuffer(value.length() + 2);
        escaped.append('"');
        for (int i = 0; i < value.length(); i++) {
            char ch = value.charAt(i);
            if (ch == '"') {
                escaped.append('"');
            }
            escaped.append(ch);
        }
        escaped.append('"');
        return escaped.toString();
    }
}
