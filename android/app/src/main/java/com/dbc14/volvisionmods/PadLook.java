package com.dbc14.volvisionmods;

/** How the touch buttons look: only colours and a kind of drawing, no picture files. */
final class PadLook {
    static final int PLASMA = 0, GLASS = 1, GLOW = 2, FLAT = 3, CLEAR = 4, PAD = 5;

    final String name; final int kind;
    final int top, mid, low;      // the face, from above to below
    final int rim, press, icon;   // the edge, the face while it is held, the picture
    PadLook(String name, int kind, int top, int mid, int low, int rim, int press, int icon) {
        this.name = name; this.kind = kind; this.top = top; this.mid = mid; this.low = low;
        this.rim = rim; this.press = press; this.icon = icon;
    }
    static final PadLook[] ALL = {
        new PadLook("CRICKET", PLASMA, 0x78141A16, 0x780D1410, 0x78070B08, 0xFF62D61E, 0xFF8CFF2E, 0xFFF4FFEA),
        new PadLook("GLASS", GLASS, 0x96C8C8D2, 0x6E5A5A64, 0x6E323238, 0xFF41C41F, 0xFF7DFF3A, 0xFFE4E4E6),
        new PadLook("NEON", GLOW, 0x6E101424, 0x78080A16, 0x82040510, 0xFF35C9FF, 0xFFFFFFFF, 0xFFFFFFFF),
        new PadLook("FLAT", FLAT, 0x38000000, 0x38000000, 0x38000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF),
        new PadLook("CLEAR", CLEAR, 0x70000000, 0x70000000, 0x70000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF),
        new PadLook("GREEN PAD", PAD, 0xF04A4A52, 0xF0202026, 0xF00C0C10, 0xFF4CD41C, 0xFF4CD41C, 0xFFFFFFFF),        // a whole gamepad: PadWhole
    };
}
