package com.n0n3m4.DIII4A;

import android.content.Context;
import java.io.*;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Arrays;

/** Mobile VM updates are kept in the APK, independent of the Windows data package. */
final class AscendantPatch {
    private static final String TRUNKS_AURA = "effects/aura/models/TrunksSuper/tier2/idle-user.cfg";
    private static final String TRUNKS_R2_SHA256 =
            "f08a10ebb12332f2bfcdc25c75016c8b492b04e63b13b82f3929d97d97e85c97";

    private static final String BASE_ICON = "interface/portraits/trunkssuper/icon_default.png";
    private static final String SUPER_ICON = "interface/portraits/trunkssuper/tier2/icon.png";
    private static final String BASE_R2 = "e76b04bc5a40785512c3758d2f872c5969c11572b5140521b440304228ac82d3";
    private static final String SUPER_R2 = "5218aed926810e5f8db1d60b4c898c2a98960040377da3590e3ca08e8ab4fe29";

    static void apply(Context context, File root, boolean newImport) throws IOException {
        // The bundled base already carries the matching game, UI, art and effects.
        // Seed mobile input on a fresh data directory while preserving existing binds.
        File game = new File(root, "quake3/ZEQ2");
        for (String module : new String[] {"ui","cgame","game"})
            replace(context, game, "vm/" + module + ".qvm");
        if (!new File(game, "zeq2config.cfg").exists()) replace(context, game, "zeq2config.cfg");
        // Update stock content without overwriting Aura Studio or custom portraits.
        upgrade(context, game, TRUNKS_AURA, TRUNKS_AURA, 2796, TRUNKS_R2_SHA256);
        for (String dir : new String[]{"players/TrunksSuper/", "interface/portraits/trunkssuper/"}) {
            upgrade(context, game, dir + "icon_default.png", BASE_ICON, 94129, BASE_R2);
            upgrade(context, game, dir + "tier1/icon.png", BASE_ICON, 94129, BASE_R2);
            upgrade(context, game, dir + "tier2/icon.png", SUPER_ICON, 103659, SUPER_R2);
        }
    }

    private static void upgrade(Context context, File game, String name, String asset,
                                long oldSize, String expected) throws IOException {
        File file = new File(game, name);
        if (!file.exists() || matchesOriginal(file, oldSize, expected))
            replaceFrom(context, game, name, asset);
    }

    private static boolean matchesOriginal(File file, long oldSize, String expected) throws IOException {
        if (!file.isFile() || file.length() != oldSize) return false;
        try {
            byte[] hash = MessageDigest.getInstance("SHA-256").digest(read(new FileInputStream(file)));
            for (int i = 0; i < hash.length; i++) {
                if ((hash[i] & 255) != Integer.parseInt(expected.substring(2*i, 2*i+2), 16))
                    return false;
            }
            return true;
        } catch (NoSuchAlgorithmException e) {
            throw new IOException("Cannot verify installed content", e);
        }
    }

    private static byte[] read(InputStream source) throws IOException {
        try (InputStream in = source; ByteArrayOutputStream out = new ByteArrayOutputStream()) {
            byte[] buf = new byte[65536]; int n;
            while ((n = in.read(buf)) != -1) out.write(buf, 0, n);
            return out.toByteArray();
        }
    }

    private static void replace(Context context, File game, String name) throws IOException {
        replaceFrom(context, game, name, name);
    }

    private static void replaceFrom(Context context, File game, String name, String asset) throws IOException {
        byte[] payload = read(context.getAssets().open("mobile-patch/" + asset));
        File target = new File(game, name);
        if (target.isFile() && Arrays.equals(payload, read(new FileInputStream(target)))) return;
        File parent = target.getParentFile();
        if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("Cannot create " + parent);
        File temp = File.createTempFile("mobile-update-", ".tmp", parent);
        try {
            try (FileOutputStream out = new FileOutputStream(temp)) {
                out.write(payload); out.getFD().sync();
            }
            File backup = new File(parent, target.getName() + ".before-mobile-1010-" + java.util.UUID.randomUUID());
            boolean old = target.exists();
            if (old && !target.renameTo(backup)) throw new IOException("Cannot back up " + target);
            if (!temp.renameTo(target)) {
                if (old && !backup.renameTo(target)) throw new IOException("Restore backup manually: " + backup);
                throw new IOException("Cannot update " + target);
            }
        } finally { if (temp.exists()) temp.delete(); }
    }
}
