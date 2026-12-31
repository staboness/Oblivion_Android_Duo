package com.tj.oblivion;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.channels.FileChannel;
import java.nio.charset.Charset;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Pattern;
import java.util.zip.DataFormatException;
import java.util.zip.Inflater;

/** TES4 records only. File order is supplied by the running DataHandler, never by listFiles(). */
final class CheatCatalog {
    static final int ITEM = 7, CELL = 8, WORLD = 9, MARKER = 10;
    static final Charset TEXT = Charset.forName("windows-1252");
    private static final Pattern WORDS = Pattern.compile(
            "(?<=[a-z])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])|(?<=[a-zA-Z])(?=\\d)|(?<=\\d)(?=[a-zA-Z])|_+");
    private static final Pattern EDITOR = Pattern.compile("[a-zA-Z0-9_' -]{1,180}");
    private static final Map<Integer, String> ITEMS = new HashMap<>();
    static {
        String[] types = {"WEAP", "ARMO", "AMMO", "BOOK", "CLOT", "ALCH", "INGR", "APPA", "MISC", "SLGM", "KEYM", "SGST", "LIGH"};
        String[] names = {"Weapons", "Armor", "Ammo", "Books", "Clothing", "Potions", "Ingredients",
                "Apparatus", "Miscellaneous", "Soul Gems", "Keys", "Sigil Stones", "Lights"};
        for (int i = 0; i < types.length; i++) ITEMS.put(tag(types[i]), names[i]);
    }

    static final class Entry {
        final int action, id, x, y;
        final String name, category, plugin, editor, hex, search;
        Entry(int action, Record r, String name, String category, String editor) {
            this.action = action;
            this.name = name;
            this.category = category;
            this.editor = editor;
            id = r.id;
            plugin = r.plugin;
            x = r.x;
            y = r.y;
            String h = Integer.toHexString(id).toUpperCase(Locale.ROOT);
            hex = "00000000".substring(h.length()) + h;
            search = (name + " " + r.editor + " " + category + " " + plugin + " " + hex).toLowerCase(Locale.ROOT);
        }
    }

    final List<Entry> items = new ArrayList<>(), locations = new ArrayList<>();
    final List<String> warnings = new ArrayList<>();
    private static final int GRUP = tag("GRUP"), TES4 = tag("TES4"), MAST = tag("MAST"),
            WRLD = tag("WRLD"), REFR = tag("REFR"), CELL_TAG = tag("CELL"), XMRK = tag("XMRK"),
            XCLC = tag("XCLC"), FULL = tag("FULL"), EDID = tag("EDID"), XXXX = tag("XXXX"),
            DATA = tag("DATA"), LIGH = tag("LIGH");
    private static int tag(String s) {
        return s.charAt(0) | s.charAt(1) << 8 | s.charAt(2) << 16 | s.charAt(3) << 24;
    }

    private static final class Record {
        int type, id, world, x, y;
        String editor = "", full = "", plugin;
        boolean coords, marker, carryable, deleted;
    }

    static String readable(String editor) {
        String s = WORDS.matcher(editor).replaceAll(" ").trim();
        if (s.startsWith("IC ")) s = "Imperial City " + s.substring(3);
        if (s.startsWith("SE ")) s = "Shivering Isles " + s.substring(3);
        return s;
    }

    private static String label(Record r) {
        // FULL is already localized by the plugin. Prefer its English spelling
        // and punctuation over guesses made from a construction-set ID.
        if (!r.full.isEmpty() && (r.full.chars().anyMatch(c -> c >= 'A' && c <= 'Z' || c >= 'a' && c <= 'z')
                || r.editor.isEmpty())) return r.full;
        return readable(r.editor);
    }

    static CheatCatalog read(File folder, String[] plugins) {
        return read(folder, plugins, TEXT);
    }

    static CheatCatalog read(File folder, String[] plugins, Charset displayText) {
        CheatCatalog catalog = new CheatCatalog();
        Map<Integer, Record> records = new HashMap<>();
        Map<String, Integer> slots = new HashMap<>();
        Map<String, File> files = new HashMap<>();
        File[] children = folder.listFiles(f -> f.isDirectory() && f.getName().equalsIgnoreCase("Data"));
        File[] data = children == null || children.length == 0 ? null : children[0].listFiles();
        if (data != null) for (File file : data) files.put(file.getName().toLowerCase(Locale.ROOT), file);
        for (int i = 0; i < plugins.length; i++) slots.put(plugins[i].toLowerCase(Locale.ROOT), i);
        for (int i = 0; i < plugins.length; i++) {
            if (Thread.currentThread().isInterrupted()) return catalog;
            String key = plugins[i].toLowerCase(Locale.ROOT);
            File file = files.get(key);
            if (file == null || !(key.endsWith(".esm") || key.endsWith(".esp"))) {
                catalog.warnings.add(plugins[i]);
                continue;
            }
            try (FileChannel channel = new FileInputStream(file).getChannel()) {
                long n = channel.size();
                if (n < 20 || n > Integer.MAX_VALUE) throw new IOException("Invalid plugin size");
                ByteBuffer b = channel.map(FileChannel.MapMode.READ_ONLY, 0, n).order(ByteOrder.LITTLE_ENDIAN);
                if (b.getInt(0) != TES4) throw new IOException("Not TES4");
                Reader reader = new Reader(plugins[i], slots, i, displayText);
                reader.group(b, 0, b.limit(), 0, 0);
                // Commit only complete plugins. A broken or missing master must
                // never silently redirect an ID to a different mod.
                for (Record r : reader.rows) {
                    if (r.deleted) records.remove(r.id);
                    else records.put(r.id, r);
                }
            } catch (IOException | DataFormatException | IllegalArgumentException e) {
                catalog.warnings.add(plugins[i]);
            }
        }
        for (Record r : records.values()) {
            if (Thread.currentThread().isInterrupted()) return catalog;
            if (r.type == WRLD) continue;
            String name = label(r);
            if (r.type == CELL_TAG) {
                if (!name.isEmpty() && EDITOR.matcher(r.editor).matches()) {
                    catalog.locations.add(new Entry(CELL, r, name, r.coords ? "Exteriors" : "Interiors", r.editor));
                } else if (r.coords) {
                    Record world = records.get(r.world);
                    if (world == null || !EDITOR.matcher(world.editor).matches()) continue;
                    String area = name.isEmpty() ? label(world) : name;
                    catalog.locations.add(new Entry(WORLD, r, area + " · " + r.x + ", " + r.y,
                            name.isEmpty() ? "World Grid" : "Exteriors", world.editor));
                }
            } else if (!name.isEmpty()) {
                if (r.marker) catalog.locations.add(new Entry(MARKER, r, name, "Landmarks", ""));
                else if (r.type != LIGH || r.carryable)
                    catalog.items.add(new Entry(ITEM, r, name, ITEMS.get(r.type), ""));
            }
        }
        Comparator<Entry> order = Comparator.comparing((Entry e) -> e.name, String.CASE_INSENSITIVE_ORDER)
                .thenComparing(e -> e.hex);
        catalog.items.sort(order);
        catalog.locations.sort(Comparator.comparingInt((Entry e) ->
                e.action == MARKER ? 0 : e.action == CELL ? 1 : 2).thenComparing(order));
        return catalog;
    }

    private static final class Reader {
        final List<Record> rows = new ArrayList<>();
        final String plugin;
        final Map<String, Integer> slots;
        final int[] refs = new int[256];
        int masters;
        final Charset displayText;
        Reader(String plugin, Map<String, Integer> slots, int self, Charset displayText) {
            this.displayText = displayText;
            this.plugin = plugin;
            this.slots = slots;
            Arrays.fill(refs, -1);
            refs[0] = self;
        }
        int resolve(int id) throws IOException {
            int slot = refs[id >>> 24];
            if (slot < 0) throw new IOException("Unresolved master");
            return slot << 24 | (id & 0xFFFFFF);
        }

        void group(ByteBuffer b, int pos, int end, int world, int depth) throws IOException, DataFormatException {
            if (depth > 16) throw new IOException("Invalid group nesting");
            while (pos < end) {
                if (Thread.currentThread().isInterrupted()) throw new IOException("Cancelled");
                if (end - pos < 20) throw new IOException("Short header");
                int type = b.getInt(pos), size = b.getInt(pos + 4), flags = b.getInt(pos + 8);
                if (type == GRUP) {
                    if (size < 20 || size > end - pos) throw new IOException("Bad group size");
                    int kind = b.getInt(pos + 12);
                    // Top groups are signatures. World-children groups store the parent FormID.
                    if (kind != 0 || flags == WRLD || flags == CELL_TAG || ITEMS.containsKey(flags))
                        group(b, pos + 20, pos + size, kind == 1 ? resolve(flags) : world, depth + 1);
                    pos += size;
                    continue;
                }
                int raw = b.getInt(pos + 12);
                pos += 20;
                if (size < 0 || size > end - pos) throw new IOException("Bad record size");
                boolean relevant = type == TES4 || type == CELL_TAG || type == WRLD || ITEMS.containsKey(type)
                        || type == REFR && (flags & 0x420) != 0; // persistent map markers, deletions
                if (relevant) {
                    Record r = new Record();
                    r.type = type;
                    r.plugin = plugin;
                    r.id = resolve(raw);
                    r.world = world;
                    r.deleted = (flags & 0x20) != 0;
                    if (!r.deleted) {
                        if ((flags & 0x40000) != 0) {
                            ByteBuffer unpacked = inflate(b, pos, size);
                            fields(unpacked, 0, unpacked.limit(), r);
                        } else fields(b, pos, pos + size, r);
                    }
                    if (type != TES4 && (type != REFR || r.marker || r.deleted)) rows.add(r);
                }
                pos += size;
            }
        }

        void fields(ByteBuffer b, int pos, int end, Record r) throws IOException {
            int extended = -1;
            while (pos < end) {
                if (end - pos < 6) throw new IOException("Short field");
                int key = b.getInt(pos);
                int n = extended < 0 ? b.getShort(pos + 4) & 0xFFFF : extended;
                extended = -1;
                pos += 6;
                if (n < 0 || n > end - pos) throw new IOException("Bad field size");
                if (key == XXXX && n == 4) {
                    extended = b.getInt(pos);
                    if (extended < 0) throw new IOException("Bad extended size");
                } else if (key == MAST && r.type == TES4) {
                    Integer index = slots.get(string(b, pos, n, TEXT).toLowerCase(Locale.ROOT));
                    if (index == null || masters == 254) throw new IOException("Missing master");
                    refs[masters + 1] = refs[masters];
                    refs[masters++] = index;
                } else if (key == EDID) r.editor = string(b, pos, n, TEXT);
                else if (key == FULL && r.full.isEmpty()) r.full = string(b, pos, n, displayText);
                else if (key == XMRK) r.marker = true;
                else if (key == XCLC && n >= 8) {
                    r.x = b.getInt(pos);
                    r.y = b.getInt(pos + 4);
                    r.coords = true;
                } else if (r.type == LIGH && key == DATA && n >= 16) r.carryable = (b.getInt(pos + 12) & 2) != 0;
                pos += n;
            }
        }
    }

    private static String string(ByteBuffer b, int pos, int n, Charset charset) {
        byte[] raw = new byte[Math.min(n, 512)];
        b.position(pos);
        b.get(raw);
        int i = 0;
        while (i < raw.length && raw[i] != 0) ++i;
        return new String(raw, 0, i, charset).trim();
    }

    private static ByteBuffer inflate(ByteBuffer b, int pos, int size) throws DataFormatException {
        if (size < 4 || size > 16 * 1024 * 1024) throw new DataFormatException("Bad compressed size");
        int length = b.getInt(pos);
        if (length <= 0 || length > 16 * 1024 * 1024) throw new DataFormatException("Bad inflated size");
        byte[] source = new byte[size - 4], bytes = new byte[length];
        b.position(pos + 4);
        b.get(source);
        Inflater z = new Inflater();
        try {
            z.setInput(source);
            if (z.inflate(bytes) != length || !z.finished()) throw new DataFormatException("Invalid compressed data");
            return ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN);
        } finally {
            z.end();
        }
    }
}
