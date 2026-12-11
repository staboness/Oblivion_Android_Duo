package com.tj.oblivion;

import android.os.Environment;
import java.io.File;
import java.io.IOException;
import java.nio.file.AccessDeniedException;
import java.nio.file.DirectoryIteratorException;
import java.nio.file.DirectoryStream;
import java.nio.file.FileAlreadyExistsException;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.Map;
import java.util.TreeMap;

final class OblivionSaves {
    static File directory() {
        return new File(Environment.getExternalStorageDirectory(), "OblivionSaves");
    }

    static synchronized void prepare(File destination, File legacy) throws IOException {
        Path target = destination.toPath();
        Files.createDirectories(target);
        if (!Files.isReadable(target) || !Files.isWritable(target)) throw new AccessDeniedException(target.toString());
        if (legacy == null || !legacy.isDirectory()) return;

        Path source = legacy.toPath();
        Path marker = source.resolve(".migrated-to-oblivion-saves");
        if (Files.exists(marker) || Files.isSameFile(source, target)) return;

        copySaves(source, target);
        // A later game launch must respect deletions made in the new folder.
        try {
            Files.createFile(marker);
        } catch (FileAlreadyExistsException ignored) {
            // The other app variant completed the migration.
        }
    }

    private static void copySaves(Path source, Path target) throws IOException {
        Map<String, Path> existing = new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
        try (DirectoryStream<Path> entries = Files.newDirectoryStream(target)) {
            for (Path entry : entries) existing.put(entry.getFileName().toString(), entry);
        }
        try (DirectoryStream<Path> entries = Files.newDirectoryStream(source)) {
            for (Path entry : entries) {
                String name = entry.getFileName().toString();
                Path present = existing.get(name);
                Path destination = present == null ? target.resolve(name) : present;
                if (Files.isDirectory(entry, LinkOption.NOFOLLOW_LINKS)) {
                    if (present == null || Files.isDirectory(present, LinkOption.NOFOLLOW_LINKS)) {
                        Files.createDirectories(destination);
                        copySaves(entry, destination);
                        existing.put(name, destination);
                    }
                } else if (present == null && Files.isRegularFile(entry, LinkOption.NOFOLLOW_LINKS)) {
                    Path temporary = Files.createTempFile(target, ".oblivion-save-", ".tmp");
                    try {
                        Files.copy(entry, temporary, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.COPY_ATTRIBUTES);
                        Files.move(temporary, destination);
                    } catch (FileAlreadyExistsException ignored) {
                        // Keep the save already present in the new directory.
                    } finally {
                        Files.deleteIfExists(temporary);
                    }
                    existing.put(name, destination);
                }
            }
        } catch (DirectoryIteratorException e) {
            throw e.getCause();
        }
    }

    private OblivionSaves() {}
}
