package com.n0n3m4.DIII4A;

import java.io.*;
import java.util.*;
import java.util.zip.*;
import java.util.regex.*;

/** Validates user content and publishes a complete PK3 in one rename. */
final class AscendantMods {
    private static final Pattern ROOT = Pattern.compile("(?:^|/)(players|maps|scripts|skills|textures|models|sounds?|effects|levelshots)/", Pattern.CASE_INSENSITIVE);
    private static final Pattern TYPES = Pattern.compile(".*\\.(iqm|md3|bsp|skin|shader|phys|grfx|cfg|arena|png|jpg|jpeg|tga|dds|wav|ogg|psys)$");
    private static final long MAX_PACK = 1024L * 1024 * 1024;

    private static long copy(InputStream source, OutputStream target, long limit) throws IOException {
        byte[] buffer = new byte[64 * 1024];
        long total = 0;
        for (int n; (n = source.read(buffer)) != -1;) {
            total += n;
            if (total > limit) throw new IOException("Pack exceeds size limit");
            target.write(buffer, 0, n);
        }
        return total;
    }

    static final class Result {
        final int added;
        final int kept;

        Result(int added, int kept) {
            this.added = added;
            this.kept = kept;
        }
    }

    static synchronized Result install(InputStream source, File root) throws IOException {
        File game = new File(root, "quake3/ZEQ2");
        if (!AscendantData.ready(root)) throw new IOException("Ascendant base data is missing");
        File input = File.createTempFile(".asc-input-", ".tmp", game);
        File staged = null;
        try {
            try (InputStream in = source; OutputStream out = new FileOutputStream(input)) { copy(in, out, MAX_PACK); }
            try (ZipFile zip = new ZipFile(input)) {
                if (zip.size() > 10000) throw new IOException("Too many ZIP entries");
                Map<String, ZipEntry> entries = new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
                Set<String> characters = new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
                List<String> maps = new ArrayList<>();
                long total = 0;
                Enumeration<? extends ZipEntry> all = zip.entries();
                while (all.hasMoreElements()) {
                    ZipEntry entry = all.nextElement();
                    String name = entry.getName().replace('\\','/');
                    if (name.startsWith("/") || name.indexOf(':') >= 0 ||
                        name.matches(".*(?:^|/)\\.{1,2}(?:/|$).*") || name.indexOf(0) >= 0) throw new IOException("Unsafe ZIP path");
                    if (entry.isDirectory() || name.startsWith("__MACOSX/")) continue;
                    Matcher m = ROOT.matcher(name);
                    if (!m.find()) continue;
                    String path = name.substring(m.start(1));
                    String lower = path.toLowerCase(Locale.ROOT);
                    if (!TYPES.matcher(lower).matches()) continue;
                    if (!path.matches("[A-Za-z0-9_.()/ \\-]{1,63}") || path.matches(".*[. ]/.*"))
                        throw new IOException("Unsupported resource path: " + path);
                    if (entries.put(path, entry) != null) throw new IOException("Duplicate resource: " + path);
                    if (entry.getSize() < 0 || entry.getSize() > 128L*1024*1024 ||
                        (total += entry.getSize()) > MAX_PACK) throw new IOException("Pack exceeds size limit");
                    if (lower.matches("maps/[a-z0-9_-]+\\.bsp")) maps.add(path);
                    if (lower.startsWith("players/") && path.split("/").length > 2) characters.add(path.split("/")[1]);
                }
                if (characters.isEmpty() && maps.isEmpty()) throw new IOException("No maps/*.bsp or players/ found");
                Set<String> previous = new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
                for (String folder : new String[]{"players", "maps", "scripts", "skills", "textures", "models",
                                                   "sound", "sounds", "effects", "levelshots"}) {
                    indexLooseFiles(new File(game, folder), folder, previous);
                }
                Set<String> shaders = new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
                File[] packs = game.listFiles((dir, name) -> name.toLowerCase(Locale.ROOT).endsWith(".pk3"));
                if (packs != null) for (File pack : packs) {
                    if (pack.length() == 0) continue;
                    try (ZipFile installed = new ZipFile(pack)) {
                        Enumeration<? extends ZipEntry> items = installed.entries();
                        while (items.hasMoreElements()) {
                            ZipEntry item = items.nextElement();
                            previous.add(item.getName());
                            if (isShader(item.getName()) && item.getSize() <= 2 * 1024 * 1024) {
                                addShaders(shaders, readText(installed.getInputStream(item)));
                            }
                        }
                    }
                }
                File[] looseShaders = new File(game, "scripts").listFiles((dir, name) -> name.toLowerCase(Locale.ROOT).endsWith(".shader"));
                if (looseShaders != null) for (File shader : looseShaders) {
                    if (shader.length() <= 2 * 1024 * 1024) addShaders(shaders, readText(new FileInputStream(shader)));
                }
                int originalCount = entries.size();
                for (Iterator<String> path = entries.keySet().iterator(); path.hasNext();) {
                    if (previous.contains(path.next())) path.remove();
                }
                int kept = originalCount - entries.size();
                if (entries.isEmpty()) return new Result(0, kept);
                maps.retainAll(entries.keySet());
                Set<String> changedCharacters = new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
                for (String path : entries.keySet()) {
                    if (path.toLowerCase(Locale.ROOT).startsWith("players/")) changedCharacters.add(path.split("/")[1]);
                }
                characters.retainAll(changedCharacters);
                Set<String> resources = new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
                resources.addAll(previous);
                resources.addAll(entries.keySet());
                for (String id : characters) {
                    String player = "players/" + id + "/";
                    if (!resources.contains(player + "animation.cfg") ||
                        (!resources.contains(player + "tier1/body.iqm") &&
                         !(resources.contains(player + "tier1/lower.md3") && resources.contains(player + "tier1/upper.md3") &&
                           resources.contains(player + "tier1/head.md3")))) {
                        throw new IOException("Incomplete character: " + id);
                    }
                    String iconPrefix = (player + "icon_").toLowerCase(Locale.ROOT);
                    boolean hasIcon = false;
                    for (String resource : resources) {
                        String lower = resource.toLowerCase(Locale.ROOT);
                        if (lower.startsWith(iconPrefix) && lower.substring(player.length()).matches("icon_[^/]+[.](png|tga|jpe?g|bmp)")) {
                            hasIcon = true;
                            break;
                        }
                    }
                    if (!hasIcon) throw new IOException("Missing roster icon: " + id);
                }
                for (Map.Entry<String, ZipEntry> item : entries.entrySet()) {
                    String key = item.getKey();
                    String lower = key.toLowerCase(Locale.ROOT);
                    if (lower.endsWith(".bsp")) checkMagic(zip, item.getValue(), "IBSP");
                    if (lower.endsWith(".md3")) checkMagic(zip, item.getValue(), "IDP3");
                    if (lower.endsWith(".iqm")) checkMagic(zip, item.getValue(), "INTERQUAKEMODEL");
                    if (isShader(key)) {
                        String body = readText(zip.getInputStream(item.getValue()));
                        addShaders(shaders, body);
                        Matcher map = Pattern.compile("(?im)^\\s*(?:map|clampmap)\\s+([^\\s{}]+)").matcher(body);
                        while (map.find()) {
                            String texture = map.group(1).replace('\\','/').replace("\"", "");
                            if (!texture.startsWith("$") && !texture.startsWith("*") &&
                                !hasTexture(game, entries, previous, texture)) {
                                throw new IOException("Missing texture: " + texture + " (" + key + ")");
                            }
                        }
                    }
                }
                for (Map.Entry<String, ZipEntry> item : entries.entrySet()) {
                    String key = item.getKey();
                    if (!key.toLowerCase(Locale.ROOT).endsWith(".skin")) continue;
                    Matcher skin = Pattern.compile("(?im)^\\s*(?!tag_)[^,\\r\\n/]+,\\s*([^\\s,]+)").matcher(readText(zip.getInputStream(item.getValue())));
                    while (skin.find()) {
                        String material = skin.group(1).replace('\\','/');
                        if (!material.equalsIgnoreCase("*off") && !shaders.contains(material) &&
                            !hasTexture(game, entries, previous, material)) {
                            throw new IOException("Missing shader or texture: " + material + " (" + key + ")");
                        }
                    }
                }
                staged = File.createTempFile(".asc-pack-", ".tmp", game);
                try (ZipOutputStream out = new ZipOutputStream(new FileOutputStream(staged))) {
                    for (String id : characters) {
                        out.putNextEntry(new ZipEntry("players/"+id+"/"));
                        out.closeEntry();
                    }
                    for (Map.Entry<String,ZipEntry> file : entries.entrySet()) {
                        out.putNextEntry(new ZipEntry(file.getKey()));
                        try (InputStream in = zip.getInputStream(file.getValue())) {
                            if(copy(in,out,file.getValue().getSize())!=file.getValue().getSize()) throw new IOException("Truncated ZIP entry");
                        }
                        out.closeEntry();
                    }
                    for(String map:maps){
                        String arena=map.substring(0,map.length()-4)+".arena";
                        if (entries.containsKey(arena)) continue;
                        if(previous.contains(arena)) continue;
                        String id=map.substring(5,map.length()-4);
                        out.putNextEntry(new ZipEntry(arena));
                        out.write(("{ map "+id+" longname "+id+" type free }\n").getBytes("US-ASCII"));
                        out.closeEntry();
                    }
                }
                if (!staged.renameTo(new File(game,"asc_mod_"+UUID.randomUUID().toString().replace("-","")+".pk3")))
                    throw new IOException("Could not publish pack");
                return new Result(entries.size(), kept);
            }
        } finally {
            input.delete();
            if (staged != null) staged.delete();
        }
    }

    private static void indexLooseFiles(File directory, String path, Set<String> files) {
        File[] children = directory.listFiles();
        if (children == null) return;
        for (File child : children) {
            String key = path + "/" + child.getName();
            if (child.isDirectory()) indexLooseFiles(child, key, files);
            else if (child.isFile()) files.add(key);
        }
    }

    private static boolean isShader(String path) {
        String name = path.toLowerCase(Locale.ROOT);
        return name.startsWith("scripts/") && name.endsWith(".shader");
    }

    private static String readText(InputStream stream) throws IOException {
        try (InputStream in = stream; ByteArrayOutputStream out = new ByteArrayOutputStream()) {
            copy(in, out, 2 * 1024 * 1024);
            return out.toString("UTF-8");
        }
    }

    private static void addShaders(Set<String> shaders, String text) {
        Matcher names = Pattern.compile("(?m)^\\s*([a-zA-Z0-9_./()\\-]+)\\s*\\{").matcher(text);
        while (names.find()) shaders.add(names.group(1));
    }

    private static boolean hasTexture(File game, Map<String, ZipEntry> incoming, Set<String> prior, String material) {
        if (!material.matches("[A-Za-z0-9_.()/ -]+") || material.startsWith("/") ||
            Arrays.asList(material.split("/")).contains("..")) return false;
        for (String suffix : new String[]{"", ".png", ".jpg", ".jpeg", ".tga", ".dds"}) {
            String path = material + suffix;
            if (incoming.containsKey(path) || prior.contains(path) || new File(game, path).isFile()) return true;
        }
        return false;
    }

    private static void checkMagic(ZipFile zip, ZipEntry entry, String magic) throws IOException {
        try(DataInputStream in=new DataInputStream(zip.getInputStream(entry))){
            byte[] header=new byte[magic.length()];
            in.readFully(header);
            if(!magic.equals(new String(header,"US-ASCII"))) throw new IOException("Invalid model/map: "+entry.getName());
            if(magic.equals("INTERQUAKEMODEL") && in.readUnsignedByte()!=0) throw new IOException("Invalid IQM");
            int version=Integer.reverseBytes(in.readInt());
            if(version!=(magic.equals("IBSP")?46:magic.equals("IDP3")?15:2)) throw new IOException("Unsupported asset version");
        }
    }
}

