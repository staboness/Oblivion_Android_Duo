package com.tj.oblivion;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

/** Small TES4 fixtures. No game assets needed. */
public final class TestPlugins {
    private static byte[] text(String s) { return s.getBytes(StandardCharsets.US_ASCII); }
    private static ByteBuffer buffer(int n) { return ByteBuffer.allocate(n).order(ByteOrder.LITTLE_ENDIAN); }
    private static byte[] concat(byte[]... parts) {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        for (byte[] part : parts) out.writeBytes(part);
        return out.toByteArray();
    }
    private static byte[] field(String tag, byte[] bytes) {
        return buffer(6 + bytes.length).put(text(tag)).putShort((short)bytes.length).put(bytes).array();
    }
    private static byte[] record(String tag, int id, int flags, byte[] bytes) {
        return buffer(20 + bytes.length).put(text(tag)).putInt(bytes.length).putInt(flags)
                .putInt(id).putInt(0).put(bytes).array();
    }
    private static byte[] header(String... masters) {
        byte[] fields = field("HEDR", new byte[12]);
        for (String parent : masters)
            fields = concat(fields, field("MAST", text(parent + "\0")), field("DATA", new byte[8]));
        return record("TES4", 0, masters.length == 0 ? 1 : 0, fields);
    }
    private static byte[] item(int id, String label) {
        return record("WEAP", id, 0, field("FULL", text(label + "\0")));
    }
    private static byte[] gameClass(String id, String label, GameText locale) {
        return record("CLAS", 1, 0, concat(field("EDID", text(id + "\0")),
                field("FULL", (label + "\0").getBytes(locale.charset))));
    }
    private static void rejected(PluginSelection selection, List<String> names, String reason) {
        try {
            selection.save(names);
            throw new AssertionError("Unexpected write: " + reason);
        } catch (IOException expected) {
            assert expected.getMessage().contains(reason) : expected;
        }
    }

    public static void main(String[] args) throws IOException {
        Path game = Files.createDirectory(Path.of(args[0], "mods"));
        Path dir = Files.createDirectory(game.resolve("Data"));
        Path list = game.resolve("port/save/Documents/Oblivion/Plugins.txt");
        Files.write(dir.resolve("Oblivion.esm"), concat(header(), item(1, "Original"), item(2, "Remove")));
        Files.write(dir.resolve("Other.esm"), header());
        Files.write(dir.resolve("Tools.ESP"), concat(header("OBLIVION.esm"), item(1, "Override"),
                item(0x01000077, "Custom"), record("WEAP", 2, 0x20, new byte[0])));
        Files.write(dir.resolve("Addon.esp"), header("Tools.esp"));
        Files.write(dir.resolve("Knights.esp"), header("Oblivion.esm"));
        Files.write(dir.resolve("Bad.esp"), header("Absent.esm"));
        Files.write(dir.resolve("Short.esp"), Arrays.copyOf(header(), 21));
        Files.write(dir.resolve("Loop.esp"), header("Loop.esp"));
        PluginSelection selection = new PluginSelection(game.toFile());
        assert selection.initialOrder.size() == 1 && Files.notExists(list);
        assert selection.entries.get("Short.esp").error != null;
        List<String> enabled = new java.util.ArrayList<>(selection.initialOrder);
        for (String name : List.of("Addon.esp", "Bad.esp", "Knights.esp", "Loop.esp")) {
            enabled.add(name);
            rejected(selection, enabled, name.equals("Knights.esp") ? "BSA" : name.equals("Loop.esp") ? "Circular" : "requires");
            enabled.remove(name);
        }
        assert Files.notExists(list);
        enabled.addAll(List.of("Tools.ESP", "Addon.esp"));
        selection.save(enabled);
        assert Files.readAllLines(list).equals(List.of(PluginSelection.MARKER, "Oblivion.esm", "Tools.ESP", "Addon.esp"));
        String manual = "# custom list\nOblivion.esm\n; comment\nTOOLS.esp\nAddon.esp\n";
        Files.writeString(list, manual);
        selection = new PluginSelection(game.toFile());
        assert PluginSelection.appliedOrder(game.toFile()) == null;
        enabled.remove("Tools.ESP");
        rejected(selection, enabled, "requires");
        enabled.remove("Addon.esp");
        selection.save(enabled);
        assert Files.readString(list).equals(PluginSelection.MARKER + "\n# custom list\nOblivion.esm\n; comment\n");
        try (var backups = Files.newDirectoryStream(list.getParent(), "*.bak")) {
            assert Files.readString(backups.iterator().next()).equals(manual);
        }
        selection = new PluginSelection(game.toFile());
        Files.writeString(list, manual);
        enabled.add("Other.esm");
        rejected(selection, enabled, "changed");
        assert Files.readString(list).equals(manual);
        Files.write(dir.resolve("Peer.esp"), header("Oblivion.esm"));
        Files.setLastModifiedTime(dir.resolve("Tools.ESP"), java.nio.file.attribute.FileTime.fromMillis(100000));
        Files.setLastModifiedTime(dir.resolve("Addon.esp"), java.nio.file.attribute.FileTime.fromMillis(200000));
        selection = new PluginSelection(game.toFile());
        PluginDraft draft = new PluginDraft(selection);
        assert !draft.changed();
        draft.enable("Oblivion.esm", false);
        assert !draft.changed() && !draft.move("Tools.ESP", 0);
        draft.enable("Other.esm", true);
        assert draft.order.get(1).equals("Other.esm") && !draft.move("Other.esm", 2);
        draft.enable("Peer.esp", true);
        assert !draft.move("Tools.ESP", 3) && !draft.move("Addon.esp", 2);
        assert draft.move("Peer.esp", 2);
        assert Files.readString(list).equals(manual);
        selection.save(draft.order);
        assert Files.readString(list).contains("TOOLS.esp");
        selection = new PluginSelection(game.toFile());
        assert selection.initialOrder.equals(draft.order);
        assert List.of(PluginSelection.appliedOrder(game.toFile())).equals(
                List.of("Oblivion.esm", "Other.esm", "Peer.esp", "TOOLS.esp", "Addon.esp"));
        draft = new PluginDraft(selection);
        assert draft.move("Peer.esp", 4) && draft.changed();
        selection.save(draft.order);
        assert new PluginSelection(game.toFile()).initialOrder.equals(draft.order);
        assert Files.getLastModifiedTime(dir.resolve("Tools.ESP")).toMillis() == 100000;
        selection = new PluginSelection(game.toFile());
        rejected(selection, List.of("Oblivion.esm", "Addon.esp", "Tools.ESP"), "load before");
        rejected(selection, List.of("Oblivion.esm", "Tools.ESP", "Other.esm"), "Masters");
        draft = new PluginDraft(selection);
        draft.enable("Peer.esp", false);
        Files.write(dir.resolve("Peer.esp"), concat(header("Tools.esp"), item(1, "Changed")));
        rejected(selection, draft.order, "changed");
        CheatCatalog catalog = CheatCatalog.read(game.toFile(),
                new String[]{"Oblivion.esm", "Other.esm", "tools.esp", "Bad.esp", "Short.esp"});
        assert catalog.items.size() == 2 && catalog.warnings.equals(List.of("Bad.esp", "Short.esp"));
        assert catalog.items.get(0).search.contains("custom") && catalog.items.get(0).hex.equals("02000077");
        assert catalog.items.get(1).name.equals("Override") && catalog.items.get(1).id == 1;
        assert CheatCatalog.read(game.toFile(), new String[]{"Oblivion.esm"}).items.get(0).name.equals("Original");
        String[] labels = {"Épée", "Серебряный клинок", "Żelazny miecz"};
        for (int i = 0; i < labels.length; ++i) {
            GameText locale = new GameText(new int[]{4, 2, 7}[i]);
            assert locale.language.equals(new String[]{"fr", "ru", "pl"}[i]);
            Files.write(dir.resolve("text.esp"), concat(header(),
                    record("WEAP", 21, 0, field("FULL", (labels[i] + "\0").getBytes(locale.charset)))));
            CheatCatalog local = CheatCatalog.read(game.toFile(), new String[]{"text.esp"}, locale.charset);
            assert local.items.get(0).name.equals(labels[i]);
        }
        assert new GameText(-1).charset.equals(CheatCatalog.TEXT);
        assert GameText.resolve(0, game.toFile(), Locale.forLanguageTag("ru")) == 2;
        String[][] names = {{"Warrior","Mage"}, {"Воин","Маг"}, {"Krieger","Magier"},
                {"Guerrier","Mage"}, {"Guerrero","Mago"}, {"Guerriero","Mago"}, {"Wojownik","Mag"}};
        for (int i = 0; i < names.length; ++i) {
            GameText locale = new GameText(i + 1);
            byte[] classes = concat(gameClass("Warrior", names[i][0], locale),
                    gameClass("Mage", names[i][1], locale));
            byte[] group = buffer(20).put(text("GRUP")).putInt(20 + classes.length).put(text("CLAS")).array();
            Files.write(dir.resolve("Oblivion.esm"), concat(header(), group, classes));
            assert GameText.resolve(0, game.toFile(), Locale.JAPANESE) == i + 1 : locale.language;
            assert GameText.resolve(2, game.toFile(), Locale.ENGLISH) == 2;
            GameText override = new GameText(2, GameLanguage.detect(game.toFile()));
            assert override.language.equals("ru");
            assert override.charset.equals(locale.charset) : "Changing UI must not change PC decoding";
        }
        Files.write(dir.resolve("Oblivion.esm"), new byte[]{1, 2});
        assert GameText.resolve(0, game.toFile(), Locale.JAPANESE) == 1;
        if (args.length > 1) {
            Files.copy(Path.of(args[1]), dir.resolve("Oblivion.esm"), java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            assert "en".equals(GameLanguage.detect(game.toFile()));
            System.out.println("Detected English from the installed game sample");
        }
        System.out.println("Plugin selection, conflicts, dependencies, backups and Arcane Tools form IDs passed");
    }
}
