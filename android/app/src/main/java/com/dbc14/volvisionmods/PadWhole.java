package com.dbc14.volvisionmods;

import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;

/** GREEN PAD: a whole gamepad in black gloss, Shadow Xavier's layout. Triggers with cut corners, a round cross, two sticks, four coloured rings. */
final class PadWhole {
    /** the places in the 1088 x 540 design and half the width and height: A B X Y LB RB LT RT L3 R3, the cross, the sticks */
    static final int CROSS = 10, LEFT = 11, RIGHT = 12, COUNT = 13;
    static final float[][] AT = { { 940, 400, 37, 37 }, { 1005, 340, 37, 37 }, { 875, 340, 37, 37 }, { 940, 280, 37, 37 }, { 95.5f, 180.5f, 61.5f, 23.5f }, { 992.5f, 180.5f, 61.5f, 23.5f },
        { 94.5f, 92, 62.5f, 37 }, { 993.5f, 92, 62.5f, 37 }, { 502, 492, 29, 29 }, { 592, 492, 29, 29 }, { 125, 395, 80, 80 }, { 290, 410, 57, 57 }, { 800, 410, 57, 57 } };
    private static final String[] NAME = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3", "R3" };
    private static final int GREEN = 0xFF4CD41C, GLOW = 0xFF9BFF4A, RIM = 0xFFE6FFD8;
    private static final int[] RING = { 0xFF17C246, 0xFFE8100C, 0xFF2B7BFF, 0xFFFFC408 }, LETTER = { 0xFF7CFF9A, 0xFFFF8C86, 0xFF8CC4FF, 0xFFFFF08A };

    private final Paint f = new Paint(Paint.ANTI_ALIAS_FLAG), s = new Paint(Paint.ANTI_ALIAS_FLAG), t = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF box = new RectF();

    PadWhole() {
        s.setStyle(Paint.Style.STROKE); s.setStrokeJoin(Paint.Join.ROUND);
        t.setTextAlign(Paint.Align.CENTER); t.setTypeface(Typeface.create("sans-serif", Typeface.BOLD)); t.setTextSkewX(-0.2f);
    }
    private static Path poly(float... p) { Path a = new Path(); a.moveTo(p[0], p[1]); for (int i = 2; i < p.length; i += 2) a.lineTo(p[i], p[i + 1]); a.close(); return a; }
    private void line(Canvas cv, Path p, int c, int alpha, float w) { s.setColor(c); s.setAlpha(alpha); s.setStrokeWidth(w); cv.drawPath(p, s); }
    private void ring(Canvas cv, float x, float y, float r, int c, int alpha, float w) { s.setColor(c); s.setAlpha(alpha); s.setStrokeWidth(w); cv.drawCircle(x, y, r, s); }
    private void arc(Canvas cv, float x, float y, float r, int c, int alpha, float w, float from, float len) { s.setColor(c); s.setAlpha(alpha); s.setStrokeWidth(w); box.set(x - r, y - r, x + r, y + r); cv.drawArc(box, from, len, false, s); }
    private void gloss(float y0, float y1, boolean down) {
        f.setColor(0xFFFFFFFF);
        f.setShader(new LinearGradient(0, y0, 0, y1, down ? new int[] { 0xF07CE83E, 0xF03A9E16, 0xF01B5A0A } : new int[] { 0xF04A4A52, 0xF0202026, 0xF00C0C10 }, new float[] { 0f, 0.42f, 1f }, Shader.TileMode.CLAMP));
    }
    private void word(Canvas cv, String n, float x, float y, float size, int c) {
        t.setTextSize(size); t.setColor(0xFF08080A);
        for (int i = 0; i < 8; i++) cv.drawText(n, x + (float) Math.cos(i * 0.785) * size * 0.08f, y + size * 0.36f + (float) Math.sin(i * 0.785) * size * 0.08f, t);
        t.setColor(c); cv.drawText(n, x, y + size * 0.36f, t);
    }

    /** a round button without its sign */
    void disc(Canvas cv, float x, float y, float r, int rim, float w, boolean down) {
        gloss(y - r, y + r, down); cv.drawCircle(x, y, r, f); f.setShader(null);
        Path g = new Path();
        g.addArc(new RectF(x - r * 0.82f, y - r * 0.86f, x + r * 0.82f, y + r * 0.78f), 205, 130);
        g.quadTo(x, y - r * 0.12f, x - r * 0.74f, y - r * 0.39f); g.close();
        f.setColor(0xFFFFFFFF); f.setAlpha(34); cv.drawPath(g, f);
        ring(cv, x, y, r * 0.8f, 0xFFFFFFFF, 40, r * 0.032f);
        ring(cv, x, y, r + w * 0.6f, 0xFF000000, 120, w * 1.8f); ring(cv, x, y, r, rim, 255, w);
    }
    void disc(Canvas cv, float x, float y, float r, boolean down) { disc(cv, x, y, r, down ? 0xFFFFFFFF : GREEN, r * 0.07f, down); }

    /** button i of A B X Y LB RB LT RT L3 R3; hw, hh: half its width and height */
    void button(Canvas cv, int i, float x, float y, float hw, float hh, boolean down) {
        if (i < 4) { disc(cv, x, y, hw, RING[i], hw * 0.092f, down); word(cv, NAME[i], x, y, hw * 1.03f, down ? 0xFFFFFFFF : LETTER[i]); return; }
        if (i > 7) { disc(cv, x, y, hw, down); word(cv, NAME[i], x, y, hw * 0.66f, 0xFFFFFFFF); return; }
        final boolean big = i > 5;
        final float m = i == 4 || i == 6 ? 1 : -1, k = hw / 62f, ow = x - hw * m, iw = x + hw * m, c = y - hh, d = y + hh, q = (big ? 22 : 15) * k, sl = 15 * k * m;     // (ow: the outer side)
        Path p = poly(ow + q * m, c, iw - q * 0.4f * m, c, iw, c + q * 0.4f, iw, d - q, iw - q * m, d, ow, d, ow, c + q);
        gloss(c, d, down); cv.drawPath(p, f); f.setShader(null);
        Path g = new Path();
        g.moveTo(ow + sl * 1.6f, c + hh * 0.2f); g.lineTo(iw - sl * 0.7f, c + hh * 0.2f); g.lineTo(iw - sl * 0.8f, c + hh * 0.6f); g.quadTo(x, c + hh * 0.72f, ow + sl * 1.1f, c + hh * 1.24f); g.close();
        f.setColor(0xFFFFFFFF); f.setAlpha(26); cv.drawPath(g, f);
        if (big) for (int j = 0; j < 4; j++) {                   // the grip
            float v = c + hh * (0.48f + 0.31f * j);
            s.setColor(GREEN); s.setAlpha(80); s.setStrokeWidth(1.4f * k);
            cv.drawLine(ow + sl * (1.5f - 0.12f * j), v, iw - sl * (0.6f + 0.42f * j), v - 2.5f * k, s);
        }
        line(cv, p, 0xFF000000, 120, 5 * k); line(cv, p, down ? 0xFFFFFFFF : GREEN, 250, 2.4f * k);
        word(cv, NAME[i], x + (big ? 4 : -2) * k * m, c + hh * (big ? 1.2f : 1.16f), 23 * k, 0xFFFFFFFF);
    }

    /** down: up 1, down 2, left 4, right 8 */
    void cross(Canvas cv, float x, float y, float r, int down) {
        final float k = r / 80f, a = 17 * k, b = 67 * k, q = 7 * k;
        f.setColor(0xFFFFFFFF);
        f.setShader(new LinearGradient(0, y - r, 0, y + r, new int[] { 0xE01A1A1E, 0xE00A0A0C, 0xE0141418 }, new float[] { 0f, 0.5f, 1f }, Shader.TileMode.CLAMP));
        cv.drawCircle(x, y, r, f); f.setShader(null);
        for (int i = 0; i < 4; i++) { arc(cv, x, y, r, GREEN, 255, 4.5f * k, i * 90 + 52, 76); arc(cv, x, y, r, RIM, 120, 1.6f * k, i * 90 - 34, 68); }
        Path p = poly(x - a + q, y - b, x + a - q, y - b, x + a, y - b + q, x + a, y - a, x + b - q, y - a, x + b, y - a + q, x + b, y + a - q, x + b - q, y + a, x + a, y + a, x + a, y + b - q, x + a - q, y + b, x - a + q, y + b, x - a, y + b - q, x - a, y + a,
                x - b + q, y + a, x - b, y + a - q, x - b, y - a + q, x - b + q, y - a, x - a, y - a, x - a, y - b + q);
        f.setColor(0xFF212127); cv.drawPath(p, f);
        for (int i = 0; i < 4; i++) {
            float dx = i == 3 ? 1 : i == 2 ? -1 : 0, dy = i == 1 ? 1 : i == 0 ? -1 : 0, m = 48 * k, n = 10 * k;
            boolean on = (down >> i & 1) != 0;
            if (on) { f.setColor(GREEN); cv.drawRoundRect(x + dx * 41 * k - (dx != 0 ? 24 : 15) * k, y + dy * 41 * k - (dy != 0 ? 24 : 15) * k, x + dx * 41 * k + (dx != 0 ? 24 : 15) * k, y + dy * 41 * k + (dy != 0 ? 24 : 15) * k, 5 * k, 5 * k, f); }
            f.setColor(0xFFFFFFFF);
            cv.drawPath(poly(x + dx * (m + n), y + dy * (m + n), x + dx * (m - n * 0.9f) + dy * n, y + dy * (m - n * 0.9f) + dx * n, x + dx * (m - n * 0.9f) - dy * n, y + dy * (m - n * 0.9f) - dx * n), f);
        }
        line(cv, p, RIM, 250, 2.6f * k);
        f.setColor(GREEN); cv.drawCircle(x, y, 10 * k, f);
    }

    /** the ground of a stick */
    void well(Canvas cv, float x, float y, float r) {
        f.setColor(0xFFFFFFFF); f.setShader(new RadialGradient(x, y, r, new int[] { 0xF0000000, 0xE80E0E11, 0xE81C1C21 }, new float[] { 0f, 0.62f, 1f }, Shader.TileMode.CLAMP));
        cv.drawCircle(x, y, r, f); f.setShader(null);
        ring(cv, x, y, r, GREEN, 250, r * 0.042f);
        for (int i = 0; i < 40; i++) arc(cv, x, y, r * 0.825f, GREEN, 235, r * 0.035f, i * 9, 4.4f);
    }
    /** the part of a stick that moves; r: the ground's */
    void knob(Canvas cv, boolean isLeft, float x, float y, float r) {
        final float q = r * 0.58f;
        f.setColor(0x82000000); cv.drawCircle(x, y + r * 0.07f, q * 1.08f, f);
        f.setColor(0xFFFFFFFF); f.setShader(new LinearGradient(0, y - q, 0, y + q, new int[] { 0xFF5A5E66, 0xFF2C2F35, 0xFF15171B }, new float[] { 0f, 0.5f, 1f }, Shader.TileMode.CLAMP));
        cv.drawCircle(x, y, q, f); f.setShader(null);
        ring(cv, x, y, q, GLOW, 120, r * 0.028f); ring(cv, x, y, q * 0.74f, 0xFF000000, 80, r * 0.025f);
        word(cv, isLeft ? "L" : "R", x, y, r * 0.47f, 0xFFFFFFFF);
    }

    /** the signs of the small buttons at the top: 0 back, 1 the switch, 2 start */
    void top(Canvas cv, int i, float x, float y, float r) {
        final float k = r / 29f;
        f.setColor(0xFFFFFFFF);
        if (i == 0) cv.drawPath(poly(x - 15 * k, y, x - 2 * k, y - 12 * k, x - 2 * k, y - 5 * k, x + 15 * k, y - 5 * k, x + 15 * k, y + 5 * k, x - 2 * k, y + 5 * k, x - 2 * k, y + 12 * k), f);
        else if (i == 2) cv.drawPath(poly(x - 8 * k, y - 14 * k, x + 15 * k, y, x - 8 * k, y + 14 * k), f);
        else { ring(cv, x, y, 11 * k, GREEN, 255, 5.5f * k); f.setColor(0xFFFFFFFF); cv.drawCircle(x, y, 4 * k, f); }
    }
}
