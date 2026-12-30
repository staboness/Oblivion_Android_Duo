package com.tj.oblivion;

/** Mobile quality profiles. Resolution, frame pacing and movies remain user choices. */
enum GraphicsPreset {
    VERY_LOW("Very Low", 0, 0, 0, 0, 0, false, false, false, false, false, false),
    LOW("Low",           1, 0, 0, 0, 0, false, false, false, true,  true,  false),
    MEDIUM("Medium",     1, 0, 1, 0, 1, false, true,  false, true,  true,  true),
    HIGH("High",         2, 1, 2, 1, 1, true,  true,  true,  true,  true,  true),
    ULTRA("Ultra High",  2, 2, 2, 2, 1, true,  true,  true,  true,  true,  true);

    final String label;
    final int texture, shadow, fade, aa, effect;
    final boolean actors, grass, water, landscape, buildings, trees;

    GraphicsPreset(String label, int texture, int shadow, int fade, int aa, int effect,
                   boolean actors, boolean grass, boolean water, boolean landscape, boolean buildings, boolean trees) {
        this.label = label;
        this.texture = texture;
        this.shadow = shadow;
        this.fade = fade;
        this.aa = aa;
        this.effect = effect;
        this.actors = actors;
        this.grass = grass;
        this.water = water;
        this.landscape = landscape;
        this.buildings = buildings;
        this.trees = trees;
    }

    // Only used on explicit Autodetect. This is a conservative starting
    // point for the selected pixel count, not a GPU benchmark.
    static GraphicsPreset recommended(long memoryBytes, int width, int height) {
        long mib = memoryBytes >> 20;
        long pixels = (long) width * height;
        if (mib < 3000) return VERY_LOW;
        if (mib < 5500 || pixels > 2560L*1440) return LOW;
        return mib >= 7000 && pixels <= 1280L*720 ? HIGH : MEDIUM;
    }
}
