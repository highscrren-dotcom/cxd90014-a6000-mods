package com.custom.sovietlens;

public final class LensProfile {
    public final String name;
    public final int focalLengthMm;
    public final double maxAperture;
    private final double[] apertureStops;

    public LensProfile(String name, int focalLengthMm, double maxAperture, double[] apertureStops) {
        this.name = name;
        this.focalLengthMm = focalLengthMm;
        this.maxAperture = maxAperture;
        this.apertureStops = new double[apertureStops.length];
        System.arraycopy(apertureStops, 0, this.apertureStops, 0, apertureStops.length);
    }

    public int stopCount() {
        return apertureStops.length;
    }

    public double apertureAt(int index) {
        if (index < 0) {
            index = 0;
        }
        if (index >= apertureStops.length) {
            index = apertureStops.length - 1;
        }
        return apertureStops[index];
    }

    public String exifName(boolean focalReducer) {
        if (focalReducer) {
            return name + " + Focal Reducer 0.71x";
        }
        return name;
    }

    public static final LensProfile[] PRESETS = new LensProfile[] {
        new LensProfile("Helios-44-2 58/2", 58, 2.0, new double[] {2.0, 2.8, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Industar-61 L/Z 50/2.8", 50, 2.8, new double[] {2.8, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Industar-50-2 50/3.5", 50, 3.5, new double[] {3.5, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Jupiter-37A 135/3.5", 135, 3.5, new double[] {3.5, 4.0, 5.6, 8.0, 11.0, 16.0, 22.0}),
        new LensProfile("Jupiter-11 135/4", 135, 4.0, new double[] {4.0, 5.6, 8.0, 11.0, 16.0, 22.0}),
        new LensProfile("Mir-1V 37/2.8", 37, 2.8, new double[] {2.8, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Zenitar-M 50/1.7", 50, 1.7, new double[] {1.7, 2.0, 2.8, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Volna-9 50/2.8 Macro", 50, 2.8, new double[] {2.8, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Helios-44M-4 58/2", 58, 2.0, new double[] {2.0, 2.8, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Jupiter-9 85/2", 85, 2.0, new double[] {2.0, 2.8, 4.0, 5.6, 8.0, 11.0, 16.0}),
        new LensProfile("Helios-40-2 85/1.5", 85, 1.5, new double[] {1.5, 2.0, 2.8, 4.0, 5.6, 8.0, 11.0, 16.0, 22.0}),
        new LensProfile("Tair-11A 135/2.8", 135, 2.8, new double[] {2.8, 4.0, 5.6, 8.0, 11.0, 16.0, 22.0})
    };
}
