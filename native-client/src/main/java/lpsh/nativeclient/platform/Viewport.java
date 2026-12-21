package lpsh.nativeclient.platform;

public record Viewport(int x, int y, int width, int height, double scale) {
    public static Viewport fit(int framebufferWidth, int framebufferHeight, int logicalWidth, int logicalHeight) {
        if (framebufferWidth <= 0 || framebufferHeight <= 0 || logicalWidth <= 0 || logicalHeight <= 0) {
            return new Viewport(0, 0, 0, 0, 0);
        }
        double scale = Math.min(
                framebufferWidth / (double) logicalWidth,
                framebufferHeight / (double) logicalHeight);
        int width = Math.max(1, (int) Math.round(logicalWidth * scale));
        int height = Math.max(1, (int) Math.round(logicalHeight * scale));
        return new Viewport((framebufferWidth - width) / 2, (framebufferHeight - height) / 2,
                width, height, scale);
    }
}
