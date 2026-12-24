package com.custom.sovietlens;

import com.sony.scalar.hardware.CameraEx;

final class CameraExif {
    private CameraExif() {
    }

    static boolean write(CameraEx camera, LensProfile lens, double ringAperture, boolean focalReducer) {
        try {
            CameraEx.ExifInfo exif = new CameraEx.ExifInfo();
            double focal = OpticsMath.getEffectiveFocalLength(lens.focalLengthMm, focalReducer);
            double fNumber = OpticsMath.getEffectiveAperture(ringAperture, focalReducer);
            int fRational = (int) Math.round(fNumber * 10.0);
            int focalRational = (int) Math.round(focal * 10.0);
            exif.fNumberNumer = fRational;
            exif.fNumberDenom = 10;
            exif.fNumberMinNumer = fRational;
            exif.fNumberMinDenom = 10;
            exif.focalLengthNumer = focalRational;
            exif.focalLengthDenom = 10;
            exif.lensName = lens.exifName(focalReducer);
            exif.writeMode = true;
            camera.setExifInfo(exif);
            return true;
        } catch (Throwable ignored) {
            return false;
        }
    }
}
