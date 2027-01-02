package com.tj.oblivion;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.graphics.PorterDuff;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import android.graphics.drawable.RippleDrawable;
import android.graphics.drawable.StateListDrawable;
import android.graphics.Typeface;
import android.view.Gravity;
import android.widget.Button;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

final class ObuiAppearance {
    private static final Pattern TOKEN = Pattern.compile("--([a-z-]+)\\s*:\\s*(#[0-9a-fA-F]{8}|#[0-9a-fA-F]{6})\\s*;");
    private static final Pattern PAPER_IMAGE = Pattern.compile("--paper-image\\s*:\\s*url\\([\\\"']?([a-zA-Z0-9_./-]+)[\\\"']?\\)");
    private final Map<String, Integer> colors = new HashMap<>();
    private final byte[] paperImage;
    private final boolean multiply;
    private final String material, arcaneLayout;
    private Bitmap paperBitmap;

    ObuiAppearance(Map<String, byte[]> files) {
        byte[] css = files.get("theme.css");
        String theme = css == null ? "" : new String(css, StandardCharsets.UTF_8);
        material = word(theme, "material");
        arcaneLayout = word(theme, "arcane-layout");
        Matcher image = PAPER_IMAGE.matcher(theme);
        paperImage = image.find() ? files.get(image.group(1)) : null;
        multiply = Pattern.compile("background-blend-mode\\s*:\\s*multiply\\b").matcher(theme).find();
        Matcher values = TOKEN.matcher(theme);
        while (values.find()) {
            String hex = values.group(2);
            if (hex.length() == 9) hex = "#" + hex.substring(7) + hex.substring(1, 7);
            colors.put(values.group(1), Color.parseColor(hex));
        }
    }

    private static String word(String css, String name) {
        Matcher match = Pattern.compile("--" + name + "\\s*:\\s*([a-z-]+)\\s*;").matcher(css);
        return match.find() ? match.group(1) : "";
    }

    boolean collection() { return !arcaneLayout.isEmpty(); }
    boolean arcaneGrid() { return "grid".equals(arcaneLayout) || "stone".equals(arcaneLayout); }
    boolean arcaneBook() { return "manuscript".equals(arcaneLayout); }
    Typeface typeface() {
        return "plain".equals(material) || "console".equals(material) || "liquid".equals(material)
                ? Typeface.SANS_SERIF : Typeface.SERIF;
    }

    boolean stone() { return "stone".equals(material); }

    private Drawable panel(Context context, boolean selected, boolean outline) {
        int base = token(context, selected ? "selected" : "surface", R.color.launcher_parchment);
        if (!colors.containsKey(selected ? "selected" : "surface")) base = paper(context);
        if (stone()) {
            int edge = token(context, outline ? "focus" : "edge", R.color.launcher_rule);
            return new StonePanelDrawable(base, edge, outline, context.getResources().getDisplayMetrics().density);
        }
        if ("glass".equals(material)) return glassPanel(context, base, selected, outline);
        GradientDrawable box = new GradientDrawable();
        if ("liquid".equals(material)) {
            int light = (base & 0xFF000000)
                    | (Math.min(255, ((base >> 16) & 255) + 22) << 16)
                    | (Math.min(255, ((base >> 8) & 255) + 22) << 8)
                    | Math.min(255, (base & 255) + 22);
            box.setOrientation(GradientDrawable.Orientation.TOP_BOTTOM);
            if (android.os.Build.VERSION.SDK_INT >= 29) {
                box.setColors(new int[]{light, base, base, light}, new float[]{0, .28f, .9f, 1});
            } else box.setColors(new int[]{light, base});
        } else box.setColor(base);
        box.setCornerRadius(dp(context, "liquid".equals(material) ? 14 : arcaneBook() ? 1 : 5));
        box.setStroke(dp(context, outline ? 2 : 1), token(context, outline ? "focus" : "edge",
                R.color.launcher_rule));
        return box;
    }

    // Arcane Glass uses the same parchment, edge and selection colours as
    // the WebView. The highlight is in the background so labels stay sharp.
    private Drawable glassPanel(Context context, int base, boolean selected, boolean outline) {
        int stroke = dp(context, outline ? 2 : 1);
        int radius = dp(context, 9);
        int edge = token(context, selected || outline ? "focus" : "edge", R.color.launcher_rule);
        int tint = base & 0x00ffffff;
        int shade = edge & 0x00ffffff;
        GradientDrawable pane = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{0xfafffff8, tint | 0xdc000000, tint | 0x95000000,
                        shade | 0x49000000, tint | 0xd0000000});
        pane.setCornerRadius(radius);
        pane.setStroke(stroke, edge);

        GradientDrawable gloss = new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{0x61ffffff, 0x12ffffff, 0x84ffffff, 0x19ffffff, 0x00ffffff,
                        0x00ffffff, 0x36ffffff, 0x0affffff});
        gloss.setCornerRadius(radius - stroke);
        gloss.setStroke(dp(context, 1), 0xcafffffa);
        LayerDrawable layers = new LayerDrawable(new Drawable[]{pane, gloss});
        layers.setLayerInset(1, stroke, stroke, stroke, stroke);
        return layers;
    }

    Drawable arcaneAction(Context context, boolean selected) {
        return collectionButton(context, selected, arcaneGrid());
    }

    private Drawable collectionButton(Context context, boolean selected, boolean filled) {
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[]{android.R.attr.state_focused}, panel(context, true, true));
        states.addState(new int[]{android.R.attr.state_pressed}, panel(context, true, true));
        if (selected || filled) states.addState(new int[]{}, panel(context, selected, false));
        else states.addState(new int[]{}, new ColorDrawable(Color.TRANSPARENT));
        return ripple(context, states);
    }

    private int token(Context context, String name, int fallback) {
        Integer color = colors.get(name);
        return color != null ? color : context.getColor(fallback);
    }

    int paper(Context context) {
        return token(context, "paper", R.color.launcher_parchment);
    }

    int color(Context context, int resource) {
        if (resource == R.color.launcher_ink) return token(context, "ink", resource);
        if (resource == R.color.launcher_muted) return token(context, "muted", resource);
        if (resource == R.color.launcher_accent) return token(context, "heading", resource);
        if (resource == R.color.launcher_success) return token(context, "fatigue", resource);
        if (resource == R.color.launcher_error) return token(context, "health", resource);
        return context.getColor(resource);
    }

    private Drawable paperTexture(Context context) {
        if (paperBitmap == null && paperImage != null) {
            BitmapFactory.Options opts = new BitmapFactory.Options();
            opts.inJustDecodeBounds = true;
            BitmapFactory.decodeByteArray(paperImage, 0, paperImage.length, opts);
            opts.inJustDecodeBounds = false;
            opts.inSampleSize = 1;
            while (Math.max(opts.outWidth, opts.outHeight) / opts.inSampleSize > 2048) opts.inSampleSize *= 2;
            paperBitmap = BitmapFactory.decodeByteArray(paperImage, 0, paperImage.length, opts);
        }
        if (paperBitmap == null) return new ColorDrawable(Color.TRANSPARENT);
        BitmapDrawable bitmap = new BitmapDrawable(context.getResources(), paperBitmap);
        bitmap.setGravity(Gravity.FILL);
        bitmap.setFilterBitmap(true);
        if (multiply) bitmap.setColorFilter(paper(context), PorterDuff.Mode.MULTIPLY);
        return bitmap;
    }

    Drawable backdrop(Context context) {
        if (colors.isEmpty()) return context.getDrawable(R.drawable.launcher_parchment);
        int paper = paper(context);
        if ("plain".equals(material)) return new ColorDrawable(paper);
        int edge = token(context, "edge", R.color.launcher_side_border);
        Drawable texture = paperTexture(context);
        LayerDrawable layers = new LayerDrawable(new Drawable[]{
                rounded(context, paper), texture, new ColorDrawable(edge), new ColorDrawable(edge)
        });
        int width = dp(context, 3);
        layers.setLayerWidth(2, width);
        layers.setLayerWidth(3, width);
        layers.setLayerGravity(2, Gravity.LEFT | Gravity.FILL_VERTICAL);
        layers.setLayerGravity(3, Gravity.RIGHT | Gravity.FILL_VERTICAL);
        return layers;
    }

    Drawable tabHeader(Context context) {
        if (collection()) return panel(context, false, false);
        int edge = token(context, "edge", R.color.launcher_side_border);
        int tint = color(context, R.color.launcher_accent) & 0xFFFFFF;
        GradientDrawable wash = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{tint | 0x16000000, tint | 0x32000000});
        LayerDrawable band = new LayerDrawable(new Drawable[]{wash, new ColorDrawable(edge)});
        band.setLayerHeight(1, dp(context, 1));
        band.setLayerGravity(1, Gravity.BOTTOM | Gravity.FILL_HORIZONTAL);
        return band;
    }

    Drawable tabSelection(Context context) {
        if (collection()) return panel(context, true, true);
        int paper = paper(context) & 0xFFFFFF;
        return new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{paper | 0x58000000, paper | 0xED000000});
    }

    Drawable travelPaper(Context context) {
        int edge = token(context, "edge", R.color.launcher_side_border);
        GradientDrawable rim = new GradientDrawable();
        rim.setStroke(dp(context, 2), edge);
        GradientDrawable line = new GradientDrawable();
        line.setStroke(dp(context, 1), token(context, "rule", R.color.launcher_rule));
        // A parchment texture can be larger than the entire second display.
        // Let the question and its buttons alone measure the floating sheet.
        LayerDrawable sheet = new LayerDrawable(new Drawable[]{
                new ColorDrawable(paper(context)), paperTexture(context), rim, line
        }) {
            @Override public int getIntrinsicWidth() { return -1; }
            @Override public int getIntrinsicHeight() { return -1; }
        };
        int inset = dp(context, 5);
        sheet.setLayerInset(3, inset, inset, inset, inset);
        return sheet;
    }

    Drawable travelButton(Context context) {
        if (collection()) return collectionButton(context, false, true);
        int tint = token(context, "accent", R.color.launcher_accent) & 0xFFFFFF;
        GradientDrawable chip = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{tint | 0x07000000, tint | 0x20000000});
        chip.setCornerRadius(dp(context, 3));
        chip.setStroke(dp(context, 1), token(context, "edge", R.color.launcher_side_border));
        return ripple(context, chip);
    }

    Drawable surface(Context context) {
        if (collection()) return panel(context, false, false);
        GradientDrawable box = rounded(context, paper(context));
        box.setStroke(dp(context, 1), token(context, "rule", R.color.launcher_rule));
        return box;
    }

    Drawable focusRing(Context context) {
        GradientDrawable outer = rounded(context, Color.TRANSPARENT);
        outer.setStroke(dp(context, collection() ? 2 : 3), token(context, "focus", R.color.launcher_accent));
        if (!collection()) outer.setStroke(dp(context, 3), color(context, R.color.launcher_accent));
        GradientDrawable inner = rounded(context, Color.TRANSPARENT);
        inner.setStroke(dp(context, 1), paper(context));
        LayerDrawable ring = new LayerDrawable(new Drawable[]{outer, inner});
        int inset = dp(context, 3);
        ring.setLayerInset(1, inset, inset, inset, inset);
        return ring;
    }

    Drawable spinner(Context context) {
        Drawable arrow = context.getDrawable(R.drawable.launcher_dropdown_arrow).mutate();
        arrow.setTint(token(context, "heading", R.color.launcher_accent));
        LayerDrawable layers = new LayerDrawable(new Drawable[]{surface(context), arrow});
        layers.setLayerSize(1, dp(context, 14), dp(context, 14));
        layers.setLayerInsetEnd(1, dp(context, 10));
        layers.setLayerGravity(1, Gravity.END | Gravity.CENTER_VERTICAL);
        return ripple(context, layers);
    }

    Drawable ripple(Context context, Drawable background) {
        int highlight = token(context, "heading", R.color.launcher_accent);
        return new RippleDrawable(ColorStateList.valueOf((highlight & 0xFFFFFF) | 0x26000000),
                background, background == null ? rounded(context, Color.WHITE) : null);
    }

    void styleButton(Button button, boolean emphasized) {
        Context context = button.getContext();
        if (collection()) {
            button.setTypeface(typeface());
            button.setBackground(collectionButton(context, emphasized, true));
            button.setBackgroundTintList(null);
            button.setTextColor(color(context, R.color.launcher_ink));
            button.setAlpha(button.isEnabled() ? 1f : .45f);
            return;
        }
        int ink = emphasized ? paper(context) : color(context, R.color.launcher_accent);
        Drawable background = emphasized
                ? rounded(context, token(context, "accent", R.color.launcher_accent)) : surface(context);
        button.setBackground(ripple(context, background));
        button.setBackgroundTintList(null);
        button.setTextColor(ink);
        button.setAlpha(button.isEnabled() ? 1f : .45f);
    }

    static int dp(Context context, int value) {
        return Math.round(context.getResources().getDisplayMetrics().density * value);
    }

    private static GradientDrawable rounded(Context context, int color) {
        GradientDrawable box = new GradientDrawable();
        box.setColor(color);
        box.setCornerRadius(dp(context, 8));
        return box;
    }
}
