package com.tj.oblivion;

/** Average over the actual polling interval, independent of the UI refresh rate. */
final class FrameRate {
    private long start = -1;
    private long first;
    private double fps;

    boolean sample(long nowNs, long totalFrames) {
        long dt = nowNs - start;
        if (start < 0 || dt < 0 || totalFrames < first || dt > 3_000_000_000L) {
            start = nowNs;
            first = totalFrames;
            fps = 0;
            return false;
        }
        if (dt < 900_000_000L) return false;
        fps = (totalFrames - first) * 1_000_000_000.0 / dt;
        start = nowNs;
        first = totalFrames;
        return true;
    }

    double fps() { return fps; }
    double milliseconds() { return fps == 0 ? 0 : 1000.0 / fps; }
}
