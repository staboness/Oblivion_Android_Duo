package com.tj.oblivion;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.Charset;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;

/** Persist activation and ordering together. Never change Data file timestamps. */
final class PluginSelection {
    static final String EXTRA_ORDER = "duo_plugin_order";
    static final String MARKER = "# Oblivion Duo load order";
    static final String BASE = "Oblivion.esm";
    private static final Charset ANSI = Charset.forName("windows-1252");
    private static final int LIMIT = 2 * 1024 * 1024;
    private final File game, directory;
    private final File source;
    private final byte[] original;
    private final String contents;
    final Map<String, Entry> entries = new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private final Set<String> initial = names();
    final List<String> initialOrder = new ArrayList<>();

    static Set<String> names() { return new TreeSet<>(String.CASE_INSENSITIVE_ORDER); }

    static final class Entry {
        final String name;
        final List<String> masters = new ArrayList<>();
        String error;
        boolean master;
        long modified, length;

        Entry(String name) { this.name = name; }

        void inspect(File file) throws IOException {
            modified = file.lastModified();
            length = file.length();
            if (!ANSI.newEncoder().canEncode(name) || !name.equals(name.trim())
                    || name.startsWith("#") || name.startsWith(";") || name.contains("\n") || name.contains("\r"))
                throw new IOException("Unsupported filename");
            try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
                // Never load the body of an ESM, even if its header is damaged.
                if (in.length() < 20 || in.readInt() != 0x54455334) throw new IOException("Invalid TES4 header");
                int size = Integer.reverseBytes(in.readInt());
                if (size < 18 || size > LIMIT || size > in.length() - 20) throw new IOException("Invalid TES4 size");
                master = (Integer.reverseBytes(in.readInt()) & 1) != 0;
                byte[] header = new byte[size];
                in.seek(20);
                in.readFully(header);
                ByteBuffer b = ByteBuffer.wrap(header).order(ByteOrder.LITTLE_ENDIAN);
                boolean hedr = false;
                while (b.hasRemaining()) {
                    if (b.remaining() < 6) throw new IOException("Truncated header");
                    int type = b.getInt(), n = b.getShort() & 65535;
                    if (n > b.remaining()) throw new IOException("Truncated field");
                    if (type == 0x52444548 && n >= 12) hedr = true; // HEDR
                    if (type == 0x5453414d) { // MAST
                        if (n < 2 || n > 260 || header[b.position()+n-1] != 0 || masters.size() >= 254)
                            throw new IOException("Invalid dependency");
                        masters.add(new String(header, b.position(), n - 1, ANSI));
                    }
                    b.position(b.position() + n);
                }
                if (!hedr) throw new IOException("Missing HEDR");
            }
        }
    }

    private static byte[] read(File file) throws IOException {
        if (file == null) return null;
        if (!file.isFile() || file.length() > LIMIT) throw new IOException("Invalid Plugins.txt");
        return Files.readAllBytes(file.toPath());
    }

    PluginSelection(File game) throws IOException {
        this.game = game;
        directory = new File(game, "port/save/Documents/Oblivion");
        source = GameFiles.findCi(directory, "Plugins.txt");
        original = read(source);
        Map<String, File> files = OblivionPlugins.files(game, true);
        if (!files.containsKey(BASE)) throw new IOException("Missing Data/Oblivion.esm");
        contents = original == null ? String.join("\r\n", OblivionPlugins.defaults(files))
                : ANSI.newDecoder().decode(ByteBuffer.wrap(original)).toString();
        if (contents.indexOf(0) >= 0 || contents.startsWith("\u00ef\u00bb\u00bf"))
            throw new IOException("Unsupported Plugins.txt encoding");
        for (String line : contents.split("\\r?\\n")) {
            String name = line.trim();
            if (name.isEmpty() || name.startsWith("#") || name.startsWith(";")) continue;
            if (!OblivionPlugins.isPlugin(name) || name.startsWith("*") || name.indexOf('\r') >= 0)
                throw new IOException("Unsupported Plugins.txt format");
            if (initial.add(name)) initialOrder.add(name);
        }
        if (initial.add(BASE)) initialOrder.add(0, BASE);
        for (File file : files.values()) {
            if (!OblivionPlugins.isPlugin(file.getName())) continue;
            Entry entry = new Entry(file.getName());
            try {
                entry.inspect(file);
                if (!OblivionPlugins.complete(files, entry.name)) entry.error = "Missing official BSA";
            } catch (IOException e) {
                entry.error = e.getMessage() == null ? "Cannot read file" : e.getMessage();
            }
            entries.put(entry.name, entry);
        }
        for (String name : initial)
            if (!entries.containsKey(name)) entries.computeIfAbsent(name, Entry::new).error = "Missing from Data";
        initialOrder.replaceAll(name -> entries.get(name).name);
        // Unmanaged PC lists are activation lists. Show the effective master/time order.
        boolean ordered = contents.startsWith(MARKER + "\n") || contents.startsWith(MARKER + "\r\n");
        initialOrder.sort(Comparator.comparingInt(this::group)
                .thenComparingLong(name -> ordered ? 0 : entries.get(name).modified / 1000));
    }

    int group(String name) {
        if (BASE.equalsIgnoreCase(name)) return 0;
        return entries.get(name).master ? 1 : 2;
    }

    /** Only explicit edits opt into virtual timestamps. Other mod managers retain control. */
    static String[] appliedOrder(File game) {
        try {
            File dir = new File(game, "port/save/Documents/Oblivion");
            byte[] data = read(GameFiles.findCi(dir, "Plugins.txt"));
            if (data == null) return null;
            String[] lines = ANSI.newDecoder().decode(ByteBuffer.wrap(data)).toString().split("\\r?\\n");
            if (lines.length < 2 || !MARKER.equals(lines[0])) return null;
            List<String> active = new ArrayList<>();
            Set<String> unique = names();
            for (String line : lines) {
                String name = line.trim();
                if (name.isEmpty() || name.startsWith("#") || name.startsWith(";")) continue;
                if (!OblivionPlugins.isPlugin(name) || name.length() > 255 || name.contains("/")
                        || name.contains("\\") || name.indexOf(0) >= 0 || !unique.add(name)
                        || active.size() >= 255) return null;
                active.add(name);
            }
            if (!active.isEmpty() && BASE.equalsIgnoreCase(active.get(0))) return active.toArray(new String[0]);
        } catch (IOException | SecurityException ignored) {
            // A third-party file in a different format keeps the original game behavior.
        }
        return null;
    }

    private void visit(String name, Set<String> enabled, Set<String> pending, Set<String> done) throws IOException {
        if (done.contains(name)) return;
        Entry item = entries.get(name);
        if (item == null || item.error != null) throw new IOException(name + " — " + (item == null ? "missing" : item.error));
        if (!pending.add(name)) throw new IOException("Circular dependency — " + name);
        for (String parent : item.masters) {
            if (!enabled.contains(parent)) throw new IOException(name + " requires " + parent);
            visit(parent, enabled, pending, done);
        }
        pending.remove(name);
        done.add(name);
    }

    private byte[] render(List<String> order) throws IOException {
        Set<String> enabled = names();
        enabled.addAll(order);
        if (order.isEmpty() || !order.get(0).equalsIgnoreCase(BASE) || order.size() > 255
                || order.size() != enabled.size()) throw new IOException("Oblivion.esm must load first. Limit 255 plugins.");
        Set<String> done = names(), pending = names();
        for (String name : order) visit(name, enabled, pending, done);
        done.clear();
        int last = 0;
        for (String name : order) {
            if (group(name) < last) throw new IOException("Masters must load before regular plugins.");
            last = group(name);
            for (String parent : entries.get(name).masters)
                if (!done.contains(parent)) throw new IOException(parent + " must load before " + name);
            done.add(name);
        }

        // Rewrite only plugin slots. Preserve comments, spelling and the file's line endings.
        String eol = contents.contains("\n") && !contents.contains("\r\n") ? "\n" : "\r\n";
        String[] lines = contents.split("\\r?\\n", -1);
        Map<String, String> spelling = new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
        for (String line : lines) if (initial.contains(line.trim())) spelling.put(line.trim(), line);
        StringBuilder text = new StringBuilder(MARKER).append(eol);
        int next = 0;
        for (int i = 0; i < lines.length; i++) {
            String line = lines[i], key = line.trim();
            if (key.equals(MARKER) || (i == lines.length - 1 && line.isEmpty())) continue;
            if (initial.contains(key)) {
                if (!enabled.contains(key) || next >= order.size()) continue;
                String name = order.get(next++);
                line = spelling.getOrDefault(name, entries.get(name).name);
            }
            text.append(line).append(eol);
        }
        while (next < order.size()) {
            String name = order.get(next++);
            text.append(spelling.getOrDefault(name, entries.get(name).name)).append(eol);
        }
        return text.toString().getBytes(ANSI);
    }

    private boolean unchanged(PluginSelection current) {
        if (!java.util.Objects.equals(source, current.source) || !Arrays.equals(original, current.original)
                || !initialOrder.equals(current.initialOrder) || !entries.keySet().equals(current.entries.keySet()))
            return false;
        for (Entry entry : entries.values()) {
            Entry now = current.entries.get(entry.name);
            if (!entry.name.equals(now.name) || entry.modified != now.modified || entry.length != now.length
                    || !entry.masters.equals(now.masters) || entry.master != now.master
                    || !java.util.Objects.equals(entry.error, now.error)) return false;
        }
        return true;
    }

    void save(List<String> order) throws IOException {
        if (order.equals(initialOrder)) return;
        PluginSelection current = new PluginSelection(game);
        if (!unchanged(current)) throw new IOException("Plugins changed. Reopen this section first.");
        byte[] next = current.render(order);
        if (next.length > LIMIT) throw new IOException("Plugin list too large");
        Path dir = Files.createDirectories(directory.toPath());
        Path temp = Files.createTempFile(dir, "plugins-", ".tmp");
        try {
            Files.write(temp, next);
            if (source == null) {
                Files.move(temp, dir.resolve("Plugins.txt"));
            } else {
                if (!Arrays.equals(original, read(source))) throw new IOException("Plugin list changed. Reload first.");
                Path backup = Files.createTempFile(dir, "Plugins-", ".bak");
                Files.write(backup, original);
                Files.move(temp, source.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
            }
        } finally {
            Files.deleteIfExists(temp);
        }
    }
}
