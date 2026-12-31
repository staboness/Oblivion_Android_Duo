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
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.TreeSet;

/** Explicit changes to the enabled list only. The game still owns load order. */
final class PluginSelection {
    static final String BASE = "Oblivion.esm";
    private static final Charset ANSI = Charset.forName("windows-1252");
    private static final int LIMIT = 2 * 1024 * 1024;
    private final File game, directory;
    private final File source;
    private final byte[] original;
    private final String contents;
    final Map<String, Entry> entries = new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    final Set<String> initial = names();

    static Set<String> names() { return new TreeSet<>(String.CASE_INSENSITIVE_ORDER); }

    static final class Entry {
        final String name;
        final List<String> masters = new ArrayList<>();
        String error;

        Entry(String name) { this.name = name; }

        void inspect(File file) throws IOException {
            if (!ANSI.newEncoder().canEncode(name) || !name.equals(name.trim())
                    || name.startsWith("#") || name.startsWith(";") || name.contains("\n") || name.contains("\r"))
                throw new IOException("Unsupported filename");
            try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
                // Never load the body of an ESM, even if its header is damaged.
                if (in.length() < 20 || in.readInt() != 0x54455334) throw new IOException("Invalid TES4 header");
                int size = Integer.reverseBytes(in.readInt());
                if (size < 18 || size > LIMIT || size > in.length() - 20) throw new IOException("Invalid TES4 size");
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
            initial.add(name);
        }
        initial.add(BASE);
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
    }

    private void visit(String name, Set<String> enabled, Set<String> pending, Set<String> done,
                       List<String> order) throws IOException {
        if (done.contains(name)) return;
        Entry item = entries.get(name);
        if (item == null || item.error != null) throw new IOException(name + " — " + (item == null ? "missing" : item.error));
        if (!pending.add(name)) throw new IOException("Circular dependency — " + name);
        for (String parent : item.masters) {
            if (!enabled.contains(parent)) throw new IOException(name + " requires " + parent);
            visit(parent, enabled, pending, done, order);
        }
        pending.remove(name);
        done.add(name);
        order.add(item.name);
    }

    private byte[] render(Set<String> enabled) throws IOException {
        if (!enabled.contains(BASE) || enabled.size() > 255) throw new IOException("Oblivion.esm required, 255 plugins maximum");
        Set<String> done = names(), pending = names(), kept = names();
        List<String> order = new ArrayList<>();
        visit(BASE, enabled, pending, done, order);
        for (String name : enabled) visit(name, enabled, pending, done, order);

        // Retain original comments, casing, line endings and relative list order.
        String eol = contents.contains("\n") && !contents.contains("\r\n") ? "\n" : "\r\n";
        StringBuilder text = new StringBuilder();
        for (String line : contents.split("(?<=\\n)")) {
            String name = line.trim();
            if (initial.contains(name)) {
                if (!enabled.contains(name)) continue;
                kept.add(name);
            }
            text.append(line);
        }
        if (!kept.contains(BASE)) text.insert(0, entries.get(BASE).name + eol);
        for (String name : order) if (!name.equalsIgnoreCase(BASE) && !kept.contains(name)) {
            if (text.length() != 0 && text.charAt(text.length()-1) != '\n') text.append(eol);
            text.append(name).append(eol);
        }
        return text.toString().getBytes(ANSI);
    }

    void save(Set<String> choices) throws IOException {
        Set<String> enabled = names();
        enabled.addAll(choices);
        if (enabled.equals(initial)) return;
        PluginSelection current = new PluginSelection(game);
        if (!java.util.Objects.equals(source, current.source) || !Arrays.equals(original, current.original)
                || !current.initial.equals(initial)) throw new IOException("Plugin list changed. Reload first.");
        byte[] next = current.render(enabled);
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
