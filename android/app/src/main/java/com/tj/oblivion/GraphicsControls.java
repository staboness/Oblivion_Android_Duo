package com.tj.oblivion;

import android.view.View;
import android.widget.AdapterView;
import android.widget.CheckBox;
import android.widget.Spinner;
import java.util.Map;
import java.util.function.Supplier;

/** Reflect the actual graphics settings after a manual edit or a launcher rebuild. */
final class GraphicsControls implements AdapterView.OnItemSelectedListener {
    private static final GraphicsPreset[] PRESETS = GraphicsPreset.values();
    private final Spinner quality, texture, shadow, fade, aa, effect;
    private final CheckBox actors, grass, water, land, buildings, trees;
    private final View hdrNote;
    private final Supplier<GraphicsPreset> auto;
    private boolean applying;

    static String[] names() {
        String[] result = new String[PRESETS.length + 2];
        result[0] = "Custom";
        result[1] = "Autodetect";
        for (int i = 0; i < PRESETS.length; ++i) result[i+2] = PRESETS[i].label;
        return result;
    }

    GraphicsControls(Spinner quality, View hdrNote, Map<String, Spinner> fields,
                     Map<String, CheckBox> checks, Supplier<GraphicsPreset> auto) {
        this.quality = quality;
        this.hdrNote = hdrNote;
        this.auto = auto;
        texture = fields.get("texq");
        shadow = fields.get("shadow");
        fade = fields.get("fade");
        aa = fields.get("aa");
        effect = fields.get("effect");
        actors = checks.get("shadows");
        grass = checks.get("grass");
        water = checks.get("water");
        land = checks.get("land");
        buildings = checks.get("buildings");
        trees = checks.get("trees");
        refresh();
        for (Spinner field : new Spinner[]{quality, texture, shadow, fade, aa, effect})
            field.setOnItemSelectedListener(this);
        for (CheckBox check : new CheckBox[]{actors, grass, water, land, buildings, trees})
            check.setOnCheckedChangeListener((button, checked) -> refresh());
    }

    private boolean matches(GraphicsPreset p) {
        return texture.getSelectedItemPosition() == p.texture && shadow.getSelectedItemPosition() == p.shadow
                && fade.getSelectedItemPosition() == p.fade && aa.getSelectedItemPosition() == p.aa
                && effect.getSelectedItemPosition() == p.effect && actors.isChecked() == p.actors
                && grass.isChecked() == p.grass && water.isChecked() == p.water
                && land.isChecked() == p.landscape && buildings.isChecked() == p.buildings
                && trees.isChecked() == p.trees;
    }

    private void refresh() {
        if (applying) return;
        boolean hdr = effect.getSelectedItemPosition() == 2;
        aa.setEnabled(!hdr);
        aa.setAlpha(hdr ? .45f : 1f);
        hdrNote.setVisibility(hdr ? View.VISIBLE : View.GONE);
        int match = 0;
        for (int i = 0; i < PRESETS.length; ++i)
            if (matches(PRESETS[i])) { match = i + 2; break; }
        if (quality.getSelectedItemPosition() != match) quality.setSelection(match);
    }

    @Override public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
        if (applying || parent.getSelectedItemPosition() != position) return;
        if (parent == quality && position > 0) {
            GraphicsPreset p = position == 1 ? auto.get() : PRESETS[position-2];
            if (!matches(p)) {
                applying = true;
                texture.setSelection(p.texture);
                shadow.setSelection(p.shadow);
                fade.setSelection(p.fade);
                aa.setSelection(p.aa);
                effect.setSelection(p.effect);
                actors.setChecked(p.actors);
                grass.setChecked(p.grass);
                water.setChecked(p.water);
                land.setChecked(p.landscape);
                buildings.setChecked(p.buildings);
                trees.setChecked(p.trees);
                applying = false;
            }
        }
        refresh();
    }

    @Override public void onNothingSelected(AdapterView<?> parent) {}
}
