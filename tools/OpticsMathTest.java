package com.custom.sovietlens;

public class OpticsMathTest {
    public static void main(String[] args) {
        double hyperfocal = OpticsMath.getHyperfocalMeters(58, 2.0, false);
        expectNear(hyperfocal, 88.52631578947368, "helios hyperfocal");
        double reduced = OpticsMath.getHyperfocalMeters(58, 2.0, true);
        expectNear(reduced, hyperfocal * OpticsMath.REDUCER, "reducer scales hyperfocal");

        double[] bounds = OpticsMath.getDofBounds(58, 2.0, 3.0, false);
        if (!(bounds[0] < 3.0 && bounds[0] < bounds[1] && bounds[1] < 4.0)) {
            fail("helios dof at 3 m: " + bounds[0] + " " + bounds[1]);
        }
        double[] far = OpticsMath.getDofBounds(58, 2.0, 100.0, false);
        if (!Double.isInfinite(far[1])) {
            fail("focus beyond hyperfocal should reach infinity");
        }

        expectInt(OpticsMath.getMinShutterDenominator(58, false), 160, "helios");
        expectInt(OpticsMath.getMinShutterDenominator(58, true), 100, "helios reducer");
        expectInt(OpticsMath.getMinShutterDenominator(50, false), 100, "industar");
        expectInt(OpticsMath.getMinShutterDenominator(135, false), 250, "jupiter");
        expectInt(OpticsMath.getMinShutterDenominator(135, true), 250, "jupiter reducer");
        expectInt(OpticsMath.getMinShutterDenominator(37, false), 100, "mir");
        expectInt(OpticsMath.getMinShutterDenominator(37, true), 60, "mir reducer");
        expectInt(OpticsMath.getMinShutterDenominator(85, false), 250, "jupiter-9");
        expectInt(OpticsMath.getMinShutterDenominator(85, true), 160, "jupiter-9 reducer");
        expectInt(OpticsMath.getMinShutterDenominator(300, false), 500, "tair-3");
        expectInt(OpticsMath.getMinShutterDenominator(300, true), 500, "tair-3 reducer");
        if (LensProfile.PRESETS.length != 12) {
            fail("expected twelve lenses");
        }
        if (!"Helios-44-2 58/2".equals(LensProfile.PRESETS[0].name)) {
            fail("default lens moved");
        }
        System.out.println("optics ok");
    }

    private static void expectNear(double actual, double expected, String label) {
        if (Math.abs(actual - expected) > 1e-6) {
            fail(label + " " + actual + " != " + expected);
        }
    }

    private static void expectInt(int actual, int expected, String label) {
        if (actual != expected) {
            fail(label + " " + actual + " != " + expected);
        }
    }

    private static void fail(String message) {
        throw new RuntimeException(message);
    }
}
