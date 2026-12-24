package com.custom.sovietlens;

public final class OpticsMath {
    public static final double COC_MM = 0.019;
    public static final double CROP_FACTOR = 1.53;
    public static final double REDUCER = 0.71;

    private OpticsMath() {
    }

    public static double getEffectiveFocalLength(int baseFocal, boolean hasFocalReducer) {
        double focal = baseFocal;
        if (hasFocalReducer) {
            focal = focal * REDUCER;
        }
        return focal;
    }

    public static double getEffectiveAperture(double aperture, boolean hasFocalReducer) {
        if (hasFocalReducer) {
            return aperture * REDUCER;
        }
        return aperture;
    }

    public static double getHyperfocalMeters(int baseFocal, double aperture, boolean hasFocalReducer) {
        double focal = getEffectiveFocalLength(baseFocal, hasFocalReducer);
        double stop = getEffectiveAperture(aperture, hasFocalReducer);
        return ((focal * focal) / (stop * COC_MM)) / 1000.0;
    }

    public static double[] getDofBounds(int baseFocal, double aperture, double distMeters, boolean hasFocalReducer) {
        double hyperfocal = getHyperfocalMeters(baseFocal, aperture, hasFocalReducer);
        double near = (hyperfocal * distMeters) / (hyperfocal + distMeters);
        double far = Double.POSITIVE_INFINITY;
        if (distMeters < hyperfocal) {
            far = (hyperfocal * distMeters) / (hyperfocal - distMeters);
        }
        return new double[] {near, far};
    }

    public static int getMinShutterDenominator(int baseFocal, boolean hasFocalReducer) {
        double equivalent = getEffectiveFocalLength(baseFocal, hasFocalReducer) * CROP_FACTOR;
        if (equivalent >= 220.0) {
            return 500;
        }
        if (equivalent >= 130.0) {
            return 250;
        }
        if (equivalent >= 80.0) {
            return 160;
        }
        if (equivalent < 50.0) {
            return 60;
        }
        return 100;
    }
}
