package opendoja.probes;

import opendoja.g3d.Software3DContext;
import opendoja.g3d.SoftwareTexture;

import java.awt.Graphics2D;
import java.awt.image.BufferedImage;

public final class UiIndexedTextureColorKeyProbe {
    private static final int BACKGROUND = 0xFF123456;
    private static final int MAGENTA = 0xFFFF00FF;
    private static final int GREEN = 0xFF00FF00;

    private UiIndexedTextureColorKeyProbe() {
    }

    public static void main(String[] args) {
        BufferedImage target = new BufferedImage(16, 8, BufferedImage.TYPE_INT_ARGB);
        Graphics2D graphics = target.createGraphics();
        try {
            graphics.setColor(new java.awt.Color(BACKGROUND, true));
            graphics.fillRect(0, 0, target.getWidth(), target.getHeight());

            Software3DContext context = new Software3DContext();
            context.setUiParallelView(target.getWidth(), target.getHeight());
            context.renderUiPrimitive(
                    graphics,
                    target,
                    0,
                    0,
                    target.getWidth(),
                    target.getHeight(),
                    4,
                    12288,
                    1,
                    new int[]{
                            -8, 4, 0,
                            8, 4, 0,
                            8, -4, 0,
                            -8, -4, 0
                    },
                    null,
                    new int[]{
                            0, 1,
                            2, 1,
                            2, 0,
                            0, 0
                    },
                    SoftwareTexture.fromIndexed(
                            2,
                            1,
                            new int[]{MAGENTA, GREEN},
                            new byte[]{0, 1},
                            true
                    ),
                    Software3DContext.identity(),
                    32,
                    1f,
                    false,
                    0f,
                    0f,
                    true,
                    true,
                    true
            );
        } finally {
            graphics.dispose();
        }

        int backgroundPixels = 0;
        int greenPixels = 0;
        int magentaPixels = 0;
        for (int y = 0; y < target.getHeight(); y++) {
            for (int x = 0; x < target.getWidth(); x++) {
                switch (target.getRGB(x, y)) {
                    case BACKGROUND -> backgroundPixels++;
                    case GREEN -> greenPixels++;
                    case MAGENTA -> magentaPixels++;
                    default -> {
                    }
                }
            }
        }
        if (backgroundPixels == 0 || greenPixels == 0 || magentaPixels != 0) {
            throw new IllegalStateException("Palette-zero color key failed: background="
                    + backgroundPixels + " green=" + greenPixels + " magenta=" + magentaPixels);
        }
    }
}
