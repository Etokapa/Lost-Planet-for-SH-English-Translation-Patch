package lpsh.nativeclient.text;

import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.Properties;

public final class LocaleText {
    private final Properties entries;

    private LocaleText(Properties entries) {
        this.entries = entries;
    }

    public static LocaleText load(String locale) throws IOException {
        String normalized = locale == null || locale.isBlank() ? "en-US" : locale;
        String resource = "/locales/" + normalized + ".properties";
        InputStream input = LocaleText.class.getResourceAsStream(resource);
        if (input == null && !"en-US".equals(normalized)) {
            input = LocaleText.class.getResourceAsStream("/locales/en-US.properties");
        }
        if (input == null) {
            throw new IOException("Locale bundle not found: " + resource);
        }
        Properties properties = new Properties();
        InputStream selected = input;
        try (selected; InputStreamReader reader = new InputStreamReader(selected, StandardCharsets.UTF_8)) {
            properties.load(reader);
        }
        return new LocaleText(properties);
    }

    public String get(String context) {
        return entries.getProperty(context, context);
    }

    public String getOrDefault(String context, String fallback) {
        return entries.getProperty(context, fallback);
    }

    public int size() {
        return entries.size();
    }

    public boolean containsJapanese(String context) {
        return get(context).codePoints().anyMatch(codePoint ->
                Character.UnicodeScript.of(codePoint) == Character.UnicodeScript.HIRAGANA
                        || Character.UnicodeScript.of(codePoint) == Character.UnicodeScript.KATAKANA
                        || Character.UnicodeScript.of(codePoint) == Character.UnicodeScript.HAN);
    }
}
