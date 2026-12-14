package com.n0n3m4.DIII4A;

import java.io.*;
import java.util.HashSet;
import java.util.Locale;
import java.util.zip.*;

/** Import to a new directory; never overwrite the working installation. */
final class AscendantData {
    interface Progress { void update(long bytes); }
    static boolean ready(File root) {
        File game = new File(root, "quake3/ZEQ2");
        for (String path : new String[]{"default.cfg", "vm/ui.qvm", "vm/game.qvm", "vm/cgame.qvm"}) {
            File file = new File(game, path);
            if (!file.isFile() || file.length() == 0) return false;
        }
        File[] maps = new File(game, "maps").listFiles((dir, name) -> name.endsWith(".bsp"));
        return maps != null && maps.length > 0 && new File(game, "players").isDirectory();
    }

    static File install(InputStream source, File parent, Progress progress) throws IOException {
        return install(source, parent, progress, null);
    }

    static File install(InputStream source, File parent, Progress progress, InputStream aliases) throws IOException {
        File root = new File(parent, "install-" + java.util.UUID.randomUUID());
        if (!root.mkdirs()) throw new IOException("Cannot create installation directory");
        boolean complete = false;
        try (ZipInputStream zip = new ZipInputStream(new BufferedInputStream(source))) {
            byte[] buffer = new byte[128 * 1024]; long total = 0, reported = 0;
            HashSet<String> paths = new HashSet<>(); ZipEntry entry;
            while ((entry = zip.getNextEntry()) != null) {
                String name = entry.getName().replace('\\', '/');
                if (name.startsWith("/") || name.contains(":") || name.indexOf('\0') >= 0)
                    throw new IOException("Invalid ZIP path");
                for (String part : name.split("/"))
                    if (part.equals("..")) throw new IOException("Invalid ZIP path");
                // Accept ZEQ2/... or a wrapper directory containing ZEQ2/....
                String[] parts = name.split("/"); int game = -1;
                for (int i = 0; i < parts.length; i++) if (parts[i].equals("ZEQ2")) { game = i; break; }
                if (game < 0 || game == parts.length - 1) continue;
                int offset = 0; for (int i = 0; i <= game; ++i) offset += parts[i].length() + 1;
                String relative = name.substring(offset);
                String lower = relative.toLowerCase(Locale.ROOT);
                if (lower.endsWith(".exe") || lower.endsWith(".dll") || lower.endsWith(".bak")
                    || lower.endsWith(".log") || lower.endsWith(".blend") || lower.endsWith(".blend1")) continue;
                File out = new File(root, "quake3/ZEQ2/" + relative);
                if (!out.getCanonicalPath().startsWith(root.getCanonicalPath() + File.separator))
                    throw new IOException("Invalid ZIP path");
                if (entry.isDirectory()) { if (!out.isDirectory() && !out.mkdirs()) throw new IOException("Cannot create directory"); continue; }
                if (!paths.add(relative)) throw new IOException("Duplicate ZIP entry: " + relative);
                if (paths.size() > 100000) throw new IOException("Too many ZIP entries");
                File dir = out.getParentFile();
                if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Cannot create directory");
                try (OutputStream stream = new BufferedOutputStream(new FileOutputStream(out))) {
                    int n;
                    while ((n = zip.read(buffer)) != -1) {
                        total += n;
                        if (total > 16L * 1024 * 1024 * 1024) throw new IOException("Package exceeds 16 GB");
                        stream.write(buffer, 0, n);
                        if (total - reported >= 16 * 1024 * 1024) {
                            if (root.getUsableSpace() < 64 * 1024 * 1024) throw new IOException("Not enough free storage");
                            progress.update(total); reported = total;
                        }
                    }
                }
                zip.closeEntry();
            }
            if (aliases != null) {
                File game = new File(root, "quake3/ZEQ2").getCanonicalFile();
                String prefix = game.getPath() + File.separator;
                try (BufferedReader in = new BufferedReader(new InputStreamReader(aliases, "UTF-8"))) {
                    String line;
                    while ((line = in.readLine()) != null) {
                        String[] names = line.split("\t", -1);
                        if (names.length != 2) throw new IOException("Invalid bundled file list");
                        File from = new File(game, names[0]).getCanonicalFile();
                        File to = new File(game, names[1]).getCanonicalFile();
                        if (!from.getPath().startsWith(prefix) || !to.getPath().startsWith(prefix)
                            || !from.isFile() || to.exists()) throw new IOException("Invalid bundled file");
                        if (total + from.length() > 16L * 1024 * 1024 * 1024) throw new IOException("Package exceeds 16 GB");
                        File dir = to.getParentFile();
                        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Cannot create directory");
                        try (InputStream original = new BufferedInputStream(new FileInputStream(from));
                             OutputStream duplicate = new BufferedOutputStream(new FileOutputStream(to))) {
                            int n;
                            while ((n = original.read(buffer)) != -1) { duplicate.write(buffer, 0, n); total += n; }
                        }
                        if (total - reported >= 16 * 1024 * 1024) { progress.update(total); reported = total; }
                    }
                }
            }
            if (!ready(root)) throw new IOException("Missing ZEQ2/default.cfg, vm files, maps or players");
            complete = true;
            return root;
        } finally {
            if (!complete) removeIncomplete(root);
        }
    }

    private static void removeIncomplete(File file) {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) removeIncomplete(child);
        file.delete();
    }
}
