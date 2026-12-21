package lpsh.localization;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class Main {
    private Main() {}

    public static void main(String[] args) throws Exception {
        if (args.length == 0) {
            usage();
            System.exit(2);
        }
        String command = args[0].toLowerCase(java.util.Locale.ROOT);
        Map<String, String> options = parseOptions(args);
        ResourceCompiler compiler = new ResourceCompiler();
        switch (command) {
            case "extract" -> {
                Path base = requiredPath(options, "base");
                Path edited = requiredPath(options, "edited");
                Path output = requiredPath(options, "output");
                String locale = options.getOrDefault("locale", "en-US");
                Catalog catalog = compiler.extract(base, edited);
                catalog.write(output, locale);
                System.out.println("Extracted " + catalog.size() + " messages to " + output);
            }
            case "migrate" -> {
                Path source = requiredPath(options, "source");
                Path base = requiredPath(options, "base");
                Path edited = requiredPath(options, "edited");
                Path output = requiredPath(options, "output");
                Catalog previous = options.containsKey("previous") ? Catalog.read(Path.of(options.get("previous"))) : new Catalog();
                Catalog catalog = JapaneseBaseline.migrate(compiler.extract(source, null), compiler.extract(base, edited), previous);
                List<String> problems = compiler.validate(catalog);
                if (!problems.isEmpty()) {
                    for (String problem : problems) System.err.println(problem);
                    throw new IllegalArgumentException("Migration did not write the catalog: " + problems.size() + " validation issue(s)");
                }
                catalog.write(output, options.getOrDefault("locale", "en-US"));
                System.out.println("Japanese-reference catalog: " + output + " (" + catalog.size() + " messages)");
            }
            case "build" -> {
                Path base = requiredPath(options, "base");
                Path catalogPath = requiredPath(options, "catalog");
                Path output = requiredPath(options, "output");
                Catalog catalog = Catalog.read(catalogPath);
                List<String> problems = compiler.validate(catalog);
                if (!problems.isEmpty()) {
                    for (String problem : problems) System.err.println(problem);
                    throw new IllegalArgumentException("Localization validation failed with " + problems.size() + " issue(s)");
                }
                compiler.build(base, catalog, output);
                System.out.println("Built localized JAR: " + output);
            }
            case "validate" -> {
                Catalog catalog = Catalog.read(requiredPath(options, "catalog"));
                List<String> problems = compiler.validate(catalog);
                for (String problem : problems) System.out.println(problem);
                if (!problems.isEmpty()) System.exit(1);
                System.out.println("Validation passed: " + catalog.size() + " messages");
            }
            case "native" -> {
                Catalog catalog = Catalog.read(requiredPath(options, "catalog"));
                NativeMessages.addMissingTo(catalog);
                Path output = requiredPath(options, "output");
                catalog.writeNativeBundle(output);
                System.out.println("Built UTF-8 native locale bundle: " + output);
            }
            case "preservation" -> {
                Path input = requiredPath(options, "input");
                Path output = requiredPath(options, "output");
                PreservationPatches.apply(input, output);
                System.out.println("Applied Lost Planet preservation patches: " + output);
            }
            case "gui" -> {
                Path catalogPath = requiredPath(options, "catalog");
                String locale = options.getOrDefault("locale", localeFromName(catalogPath));
                Catalog catalog = Catalog.read(catalogPath);
                NativeMessages.addMissingTo(catalog);
                EditorFrame.open(catalogPath, locale, catalog);
            }
            default -> {
                usage();
                System.exit(2);
            }
        }
    }

    private static Map<String, String> parseOptions(String[] args) {
        Map<String, String> result = new HashMap<>();
        for (int i = 1; i < args.length; i++) {
            String raw = args[i];
            if (!raw.startsWith("--")) throw new IllegalArgumentException("Expected option, got " + raw);
            String name = raw.substring(2);
            if (i + 1 >= args.length) throw new IllegalArgumentException("Missing value for --" + name);
            result.put(name, args[++i]);
        }
        return result;
    }

    private static Path requiredPath(Map<String, String> options, String name) {
        String value = options.get(name);
        if (value == null || value.isBlank()) throw new IllegalArgumentException("Missing --" + name);
        return Path.of(value);
    }

    private static String localeFromName(Path catalog) {
        String name = catalog.getFileName().toString();
        int dot = name.lastIndexOf('.');
        return dot < 0 ? name : name.substring(0, dot);
    }

    private static void usage() {
        System.out.println("""
                Lost Planet localization tool
                  extract --base JAR --edited DIRECTORY --locale LOCALE --output PO
                  migrate --source ORIGINAL_JAR --base PATCHED_JAR --edited DIRECTORY [--previous PO] --output PO
                  build --base JAR --catalog PO --output JAR
                  validate --catalog PO
                  native --catalog PO --output PROPERTIES
                  preservation --input JAR --output JAR
                  gui --catalog PO [--locale LOCALE]
                """);
    }
}
