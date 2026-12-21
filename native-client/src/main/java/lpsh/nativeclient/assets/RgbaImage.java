package lpsh.nativeclient.assets;

public record RgbaImage(int width, int height, int[] pixels) {
    public RgbaImage {
        if (width <= 0 || height <= 0 || pixels.length != width * height) {
            throw new IllegalArgumentException("Invalid RGBA image dimensions");
        }
        // Image producers transfer ownership of their freshly allocated pixel
        // buffer. Per-frame defensive copies are prohibitive for 4x rendering.
    }
}
