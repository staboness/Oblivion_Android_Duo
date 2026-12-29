package com.tj.oblivion;

import android.content.SharedPreferences;
import java.io.IOException;
import java.lang.reflect.Proxy;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.List;
import java.util.Map;

/** Host-only launch checks using a temporary game folder and synthetic headers. */
public final class TestLauncher {
    private static void header(Path path, String magic) throws IOException {
        Files.writeString(path, magic + "0123456789012345");
    }

    private static void plugins(Path game, Path data) throws IOException {
        Path save = game.resolve("port/save");
        Path list = save.resolve("Documents/Oblivion/Plugins.txt");
        header(data.resolve("Oblivion.esm"), "TES4");
        header(data.resolve("Unrequested.esp"), "TES4");
        header(data.resolve("DLCShiveringIsles.esp"), "TES4");
        header(data.resolve("Knights.esp"), "TES4");
        header(data.resolve("Knights.bsa"), "bad!");
        Files.writeString(data.resolve("DLCList.txt"),
                "# Test installation\r\nUnrequested.esp\r\nKNIGHTS.esp\r\nknights.esp\r\n");
        OblivionPlugins.prepare(game.toFile(), save.toFile());
        assert Files.notExists(list) : "Never enable incomplete or unknown plugins";
        for (String part : List.of("Meshes", "Textures", "Sounds", "Voices")) {
            header(data.resolve("DLCShiveringIsles - " + part + ".bsa"), "BSA\0");
        }
        header(data.resolve("Knights.bsa"), "BSA\0");
        header(data.resolve("dlcspelltomes.ESP"), "TES4");
        OblivionPlugins.prepare(game.toFile(), save.toFile());
        assert Files.readString(list).equals(
                "Oblivion.esm\r\nKnights.esp\r\nDLCShiveringIsles.esp\r\ndlcspelltomes.ESP\r\n");
        byte[] custom = {35, 32, (byte) 0xf0, 10};
        Files.write(list, custom);
        OblivionPlugins.prepare(game.toFile(), save.toFile());
        assert Arrays.equals(Files.readAllBytes(list), custom) : "Never overwrite an existing list";
        Files.delete(list);
        Files.delete(data.resolve("DLCList.txt"));
        Path disabled = list.resolveSibling("plugins.TXT");
        Files.createFile(disabled);
        OblivionPlugins.prepare(game.toFile(), save.toFile());
        assert Files.list(disabled.getParent()).count() == 1 && Files.size(disabled) == 0;
        Files.delete(disabled);
        OblivionPlugins.prepare(game.toFile(), save.toFile());
        assert Files.readAllLines(list).size() == 4 : "DLC detection without DLCList.txt";
    }

    private static List<String> settings(Path game, Map<String, Object> values) throws IOException {
        SharedPreferences prefs = (SharedPreferences) Proxy.newProxyInstance(
                TestLauncher.class.getClassLoader(), new Class<?>[]{SharedPreferences.class},
                (proxy, method, args) -> values.getOrDefault(args[0], args[1]));
        Path ini = game.resolve("Oblivion.ini");
        LauncherSettings.writePrefs(ini.toFile(), new int[]{1280, 720}, prefs, game.toFile());
        return Files.readAllLines(ini);
    }

    private static void movies(Path game, Path data) throws IOException {
        Files.writeString(game.resolve("Oblivion.ini"),
                "[General]\nsMainMenuMovie=\nsIntroSequence=\nsCustom=keep\n");
        assert settings(game, Map.of()).contains("sMainMenuMovie=");
        Path video = Files.createDirectory(data.resolve("video"));
        Files.writeString(video.resolve("Map loop.bik"), "test");
        Files.writeString(video.resolve("Logo.bik"), "test");
        Files.createFile(video.resolve("Empty.bik"));
        Files.writeString(game.resolve("Oblivion_default.ini"),
                "[General]\nSIntroSequence=Logo.bik, missing.bik, Empty.bik\n");
        List<String> lines = settings(game, Map.of());
        assert lines.contains("sMainMenuMovie=Map loop.bik") && lines.contains("sIntroSequence=");
        lines = settings(game, Map.of("menu_movie", false, "skipvid", false));
        assert lines.contains("sMainMenuMovie=") && lines.contains("sIntroSequence=Logo.bik");
        lines = settings(game, Map.of());
        assert lines.contains("sMainMenuMovie=Map loop.bik") && lines.contains("sCustom=keep");
    }

    public static void main(String[] args) throws IOException {
        if (!TestLauncher.class.desiredAssertionStatus()) throw new IllegalStateException("Use -ea");
        Path game = Files.createDirectory(Path.of(args[0], "game"));
        Path data = Files.createDirectory(game.resolve("DATA"));
        plugins(game, data);
        movies(game, data);
        System.out.println("DLC discovery, custom plugin lists and menu movies passed");
    }
}
