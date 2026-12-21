package lpsh.nativeclient.history;

import lpsh.nativeclient.text.LocaleText;

import java.io.IOException;

final class MatchHistoryText {
    private static volatile LocaleText catalog;

    private MatchHistoryText() {
    }

    static String get(String key, String fallback) {
        try {
            LocaleText value = catalog;
            if (value == null) {
                value = LocaleText.load(System.getProperty("lpsh.locale", "en-US"));
                catalog = value;
            }
            return value.getOrDefault("native:match-history:" + key, fallback);
        } catch (IOException exception) {
            return fallback;
        }
    }
}
