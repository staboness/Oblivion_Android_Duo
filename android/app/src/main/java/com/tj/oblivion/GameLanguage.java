package com.tj.oblivion;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;

/** Detect the installed language from localized class names, not from filenames
 * or a possibly stale INI. Only inspect the small CLAS group in the base ESM. */
final class GameLanguage {
    private GameLanguage() {}
    private static final String[] IDS = {"Warrior", "Mage", "Thief", "Archer", "Knight", "Barbarian"};
    private static final String[][] NAMES = {
        {"en", "Warrior", "Mage", "Thief", "Archer", "Knight", "Barbarian"},
        {"ru", "Воин", "Маг", "Вор", "Лучник", "Рыцарь", "Варвар"},
        {"de", "Krieger", "Magier", "Dieb", "Bogenschütze", "Ritter", "Barbar"},
        {"fr", "Guerrier", "Mage", "Voleur", "Archer", "Chevalier", "Barbare"},
        {"es", "Guerrero", "Mago", "Ladrón", "Arquero", "Caballero", "Bárbaro"},
        {"it", "Guerriero", "Mago", "Ladro", "Arciere", "Cavaliere", "Barbaro"},
        {"pl", "Wojownik", "Mag", "Złodziej", "Łucznik", "Rycerz", "Barbarzyńca"}
    };

    static String detect(File game) {
        try {
            File data = GameFiles.findCi(game, "Data");
            File esm = data == null ? null : GameFiles.findCi(data, PluginSelection.BASE);
            if (esm == null) return null;
            try (RandomAccessFile in = new RandomAccessFile(esm, "r")) {
                if (in.readInt() != 0x54455334) return null; // TES4
                long offset = 20L + Integer.reverseBytes(in.readInt());
                long end = in.length();
                for (int i = 0; i < 64 && offset >= 20 && offset <= end - 20; i++) {
                    in.seek(offset);
                    if (in.readInt() != 0x47525550) return null; // GRUP
                    int size = Integer.reverseBytes(in.readInt());
                    if (size < 20 || offset + size > end) return null;
                    if (in.readInt() == 0x434c4153) { // CLAS
                        if (size > 512 * 1024) return null;
                        byte[] bytes = new byte[size - 20];
                        in.seek(offset + 20);
                        in.readFully(bytes);
                        return score(ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN));
                    }
                    offset += size;
                }
            }
        } catch (IOException | SecurityException ignored) {
            // Detection must never block launching an otherwise usable install.
        }
        return null;
    }

    private static String score(ByteBuffer b) {
        int[] votes = new int[NAMES.length];
        int seen = 0;
        while (b.remaining() >= 20) {
            if (b.getInt() != 0x53414c43) break;
            int size = b.getInt(), flags = b.getInt();
            b.position(b.position() + 8);
            if (size < 0 || size > b.remaining()) break;
            int end = b.position() + size;
            int id = -1;
            byte[] label = null;
            while ((flags & 0x40000) == 0 && end - b.position() >= 6) {
                int type = b.getInt(), length = b.getShort() & 65535;
                if (length > end - b.position()) break;
                if (length > 1 && length <= 128 && b.get(b.position() + length - 1) == 0) {
                    if (type == 0x44494445) { // EDID
                        String key = new String(b.array(), b.position(), length - 1, StandardCharsets.US_ASCII);
                        for (int i = 0; i < IDS.length; i++) if (IDS[i].equalsIgnoreCase(key)) id = i;
                    } else if (type == 0x4c4c5546) { // FULL
                        label = java.util.Arrays.copyOfRange(b.array(), b.position(), b.position() + length - 1);
                    }
                }
                b.position(b.position() + length);
            }
            b.position(end);
            if (id < 0 || label == null || (seen & (1 << id)) != 0) continue;
            seen |= 1 << id;
            for (int i = 0; i < NAMES.length; i++) {
                String text = new String(label, GameText.charsetFor(NAMES[i][0])).trim();
                if (NAMES[i][id + 1].equalsIgnoreCase(text)) votes[i]++;
            }
            if (seen == (1 << IDS.length) - 1) break;
        }
        int best = 1;
        String tag = null;
        for (int i = 0; i < votes.length; i++) {
            if (votes[i] > best) { best = votes[i]; tag = NAMES[i][0]; }
            else if (votes[i] == best) tag = null;
        }
        return tag;
    }
}
