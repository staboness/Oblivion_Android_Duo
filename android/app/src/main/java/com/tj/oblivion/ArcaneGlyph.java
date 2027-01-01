package com.tj.oblivion;

import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.drawable.Drawable;

/** Small, original line illustrations for the trusted native tool sheet. */
final class ArcaneGlyph extends Drawable {
    private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final int kind, size;

    ArcaneGlyph(int color, int kind, int size) {
        this.kind = kind;
        this.size = size;
        ink.setColor(color);
        ink.setStyle(Paint.Style.STROKE);
        ink.setStrokeWidth(1.6f);
        ink.setStrokeCap(Paint.Cap.ROUND);
        ink.setStrokeJoin(Paint.Join.ROUND);
    }

    @Override public int getIntrinsicWidth() { return size; }
    @Override public int getIntrinsicHeight() { return size; }
    @Override public void setAlpha(int alpha) { ink.setAlpha(alpha); invalidateSelf(); }
    @Override public void setColorFilter(ColorFilter filter) { ink.setColorFilter(filter); invalidateSelf(); }
    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }

    private void polygon(Canvas c, float... points) {
        Path p = new Path();
        p.moveTo(points[0], points[1]);
        for (int i=2; i<points.length; i+=2) p.lineTo(points[i], points[i+1]);
        p.close();
        c.drawPath(p, ink);
    }

    @Override public void draw(Canvas c) {
        int save = c.save();
        c.translate(getBounds().left, getBounds().top);
        c.scale(getBounds().width()/24f, getBounds().height()/24f);
        switch (kind) {
            case 0: // Shield
                polygon(c,12,2,21,6,20,14,17,19,12,22,7,19,4,14,3,6); break;
            case 1: // NoClip
                c.drawRect(5,3,19,21,ink);
                c.drawLine(1,17,23,7,ink); break;
            case 2: { // Heart
                Path heart = new Path();
                heart.moveTo(12,21);
                heart.cubicTo(9,17,2,13,2,8);
                heart.cubicTo(2,2,9,1,12,7);
                heart.cubicTo(15,1,22,2,22,8);
                heart.cubicTo(22,13,15,17,12,21);
                c.drawPath(heart,ink); break;
            }
            case 3: // Magicka
                polygon(c,12,2,15,9,22,12,15,15,12,22,9,15,2,12,9,9); break;
            case 4: case 7: // Fatigue / charge
                polygon(c,14,2,4,14,11,14,10,22,21,10,13,10); break;
            case 5: // Destination
                polygon(c,12,22,4,12,4,6,8,2,16,2,20,6,20,12);
                c.drawCircle(12,9,3,ink); break;
            case 6: // Item
                polygon(c,12,2,21,7,21,17,12,22,3,17,3,7);
                c.drawLine(3,7,12,12,ink); c.drawLine(12,12,21,7,ink);
                c.drawLine(12,12,12,22,ink); break;
            default: // Repair
                c.drawLine(5,20,17,8,ink); polygon(c,9,3,14,1,23,10,20,15,9,4); break;
        }
        c.restoreToCount(save);
    }
}
