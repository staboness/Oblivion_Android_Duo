package com.tj.oblivion;

import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.Shader;
import android.graphics.drawable.Drawable;

/** Moonstone plates, with the same 45-degree cuts as the journal. */
final class StonePanelDrawable extends Drawable {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path rim = new Path(), face = new Path(), carving = new Path();
    private final float density;
    private final int base, edge;
    private final boolean focused;
    private Shader bevel, surface;
    private int alpha = 255;

    StonePanelDrawable(int base, int edge, boolean focused, float density) {
        this.base = base;
        this.edge = edge;
        this.focused = focused;
        this.density = density;
    }

    private static void plate(Path path, Rect r, float cut, float inset) {
        float l = r.left + inset, t = r.top + inset;
        float w = r.right - inset, b = r.bottom - inset;
        // A parallel offset of an octagon shortens the diagonals too.
        float d = cut - .58578644f * inset;
        path.rewind();
        path.moveTo(l + d, t);
        path.lineTo(w - d, t);
        path.lineTo(w, t + d);
        path.lineTo(w, b - d);
        path.lineTo(w - d, b);
        path.lineTo(l + d, b);
        path.lineTo(l, b - d);
        path.lineTo(l, t + d);
        path.close();
    }

    @Override protected void onBoundsChange(Rect r) {
        if (r.isEmpty()) return;
        float size = Math.min(r.width(), r.height());
        float cut = Math.min(12f * density, .18f * size);
        float inset = Math.min(3f * density, .062f * size);
        plate(rim, r, cut, inset * .24f);
        plate(face, r, cut, inset);
        carving.rewind();
        carving.moveTo(r.left + cut + inset, r.top + inset * 1.65f);
        carving.lineTo(r.right - cut - inset, r.top + inset * 1.65f);
        carving.moveTo(r.left + cut + inset, r.bottom - inset * 1.65f);
        carving.lineTo(r.right - cut - inset, r.bottom - inset * 1.65f);
        bevel = new LinearGradient(r.left, r.top, r.left + size * .5f, r.bottom,
                new int[]{0xffc4d6ee, edge, 0xff43536c, 0xff192538},
                null, Shader.TileMode.CLAMP);
        surface = new LinearGradient(r.left, r.top, r.left, r.bottom,
                new int[]{focused ? 0xff506785 : 0xff34455b, base, base},
                new float[]{0f, .8f, 1f}, Shader.TileMode.CLAMP);
    }

    @Override public void draw(Canvas c) {
        if (getBounds().isEmpty()) return;
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(0xffffffff);
        paint.setAlpha(alpha);
        paint.setShader(bevel);
        c.drawPath(rim, paint);
        paint.setShader(surface);
        c.drawPath(face, paint);
        paint.setShader(null);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(density * (focused ? 1.25f : .65f));
        paint.setColor(edge);
        paint.setAlpha(alpha);
        c.drawPath(rim, paint);
        paint.setStrokeWidth(density * .6f);
        paint.setAlpha(alpha * 2 / 3);
        c.drawPath(face, paint);
        paint.setAlpha(alpha / 3);
        c.drawPath(carving, paint);
    }

    @Override public void setAlpha(int value) { alpha = value; invalidateSelf(); }
    @Override public int getAlpha() { return alpha; }
    @Override public void setColorFilter(ColorFilter filter) { paint.setColorFilter(filter); invalidateSelf(); }
    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
}
