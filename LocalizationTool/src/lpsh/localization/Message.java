package lpsh.localization;

public record Message(
        String key,
        String source,
        String translation,
        String format,
        int maxLines,
        int maxColumns
) {
    public Message withTranslation(String value) {
        return new Message(key, source, value == null ? "" : value, format, maxLines, maxColumns);
    }

    public String resolved() {
        return translation == null || translation.isEmpty() ? source : translation;
    }
}
