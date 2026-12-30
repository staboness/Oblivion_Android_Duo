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

    private static void graphics(Path game) throws IOException {
        int[] panel = {1920, 1080};
        assert LauncherSettings.aspects(panel)[LauncherSettings.SCREEN].equals("Auto (16:9)");
        int[][] wide = LauncherSettings.modes(panel, LauncherSettings.SCREEN);
        int[][] narrow = LauncherSettings.modes(panel, 2);
        assert wide[0][0] == 1920 && wide[0][1] == 1080;
        assert narrow[0][0] == 1440 && narrow[0][1] == 1080;
        assert narrow[LauncherSettings.matchMode(narrow, 540)][0] == 720;
        assert wide[LauncherSettings.matchMode(wide, 540)][0] == 960;
        assert LauncherSettings.matchMode(narrow, 0) == 0;
        assert LauncherSettings.modes(new int[]{2160, 1080}, LauncherSettings.SCREEN)[0][0] == 2160;
        assert GraphicsPreset.recommended(8L << 30, 1280, 720) == GraphicsPreset.HIGH;
        assert GraphicsPreset.recommended(2L << 30, 1920, 1080) == GraphicsPreset.VERY_LOW;
        List<String> ini = settings(game, Map.of("distant", false, "aa", 2, "bloom", true));
        assert ini.containsAll(List.of("bDisplayLODLand=0", "bDisplayLODBuildings=0", "bDisplayLODTrees=0",
                "iMultiSample=4", "bUseBlurShader=1", "bDoHighDynamicRange=0"));
        ini = settings(game, Map.of("land", false, "buildings", true, "trees", false, "aa", 2,
                "effect", 2, "bloom", true));
        assert ini.containsAll(List.of("bDisplayLODLand=0", "bDisplayLODBuildings=1", "bDisplayLODTrees=0",
                "iMultiSample=0", "bUseBlurShader=0", "bDoHighDynamicRange=1"));
        ini = settings(game, Map.of("hdr", true, "effect", 0, "aa", 1));
        assert ini.containsAll(List.of("iMultiSample=2", "bUseBlurShader=0", "bDoHighDynamicRange=0"));
    }

    public static void main(String[] args) throws IOException {
        if (!TestLauncher.class.desiredAssertionStatus()) throw new IllegalStateException("Use -ea");
        Path game = Files.createDirectory(Path.of(args[0], "game"));
        Path data = Files.createDirectory(game.resolve("DATA"));
        plugins(game, data);
        movies(game, data);
        graphics(game);
        System.out.println("DLC discovery, plugin lists, movies, display modes and graphics passed");
    }
}
