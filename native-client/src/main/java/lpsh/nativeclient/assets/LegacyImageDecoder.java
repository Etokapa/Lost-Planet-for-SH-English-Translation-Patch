package lpsh.nativeclient.assets;

import javax.imageio.ImageIO;
import java.awt.image.BufferedImage;
import java.io.ByteArrayInputStream;
import java.io.IOException;

public final class LegacyImageDecoder {
    private static final int MAGENTA_RGB = 0x00ff00ff;

    public RgbaImage decode(byte[] encoded, boolean magentaTransparent) throws IOException {
        BufferedImage image = ImageIO.read(new ByteArrayInputStream(encoded));
        if (image == null) {
            throw new IOException("Unsupported legacy image");
        }
        int[] pixels = image.getRGB(0, 0, image.getWidth(), image.getHeight(), null, 0, image.getWidth());
        if (magentaTransparent) {
            for (int index = 0; index < pixels.length; index++) {
                if ((pixels[index] & 0x00ffffff) == MAGENTA_RGB) {
                    pixels[index] &= 0x00ffffff;
                }
            }
        }
        return new RgbaImage(image.getWidth(), image.getHeight(), pixels);
    }
}
