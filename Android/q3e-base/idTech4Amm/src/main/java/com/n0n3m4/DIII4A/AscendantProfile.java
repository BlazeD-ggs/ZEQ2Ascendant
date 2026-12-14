package com.n0n3m4.DIII4A;

import android.app.Activity;
import android.content.SharedPreferences;
import android.graphics.Point;
import android.preference.PreferenceManager;
import org.json.JSONObject;
import org.json.JSONArray;
import java.io.InputStream;
import java.io.ByteArrayOutputStream;
import java.util.HashSet;

/** The player-approved profile, captured on a 2400 x 1080 display. */
final class AscendantProfile {
    static final String LAYOUT = "harm_q3e_controls_quake3_ascendant_v2";
    static final String KEYS = "harm_onscreen_key_quake3_ascendant_v2";

    static void apply(Activity activity, boolean reset) throws Exception {
        SharedPreferences prefs = PreferenceManager.getDefaultSharedPreferences(activity);
        if (!reset && prefs.contains(LAYOUT) && prefs.contains(KEYS)) {
            // The old radial selector sat under the top-four board. Migrate only
            // its stock position, leaving edited layouts, size and opacity alone.
            String[] saved = prefs.getString(LAYOUT, "").split(",", -1);
            final int panel = com.n0n3m4.q3e.Q3EGlobals.UI_WEAPON_PANEL;
            if (saved.length > panel) {
                Point bounds = new Point();
                activity.getWindowManager().getDefaultDisplay().getRealSize(bounds);
                float sx = Math.max(bounds.x, bounds.y) / 2400f;
                float sy = Math.min(bounds.x, bounds.y) / 1080f;
                String old = Math.round(-342*sx) + " " + Math.round(378*sy) + " ";
                if (saved[panel].startsWith(old)) {
                    saved[panel] = Math.round(-342*sx) + " " + Math.round(532*sy)
                            + " " + saved[panel].substring(old.length());
                    prefs.edit().putString(LAYOUT, android.text.TextUtils.join(",", saved)).apply();
                }
            }
            return;
        }
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (InputStream in = activity.getAssets().open("ascendant-controls.json")) {
            byte[] buffer = new byte[4096]; int n;
            while ((n = in.read(buffer)) != -1) bytes.write(buffer, 0, n);
        }
        JSONObject profile = new JSONObject(bytes.toString("UTF-8"));
        Point screen = new Point();
        activity.getWindowManager().getDefaultDisplay().getRealSize(screen);
        float sx = Math.max(screen.x, screen.y) / (float) profile.getInt("width");
        float sy = Math.min(screen.x, screen.y) / (float) profile.getInt("height");
        StringBuilder layout = new StringBuilder();
        for (String entry : profile.getString("layout").split(",")) {
            String[] parts = entry.split(" ");
            if (layout.length() > 0) layout.append(',');
            layout.append(Math.round(Integer.parseInt(parts[0]) * sx)).append(' ')
                .append(Math.round(Integer.parseInt(parts[1]) * sy)).append(' ')
                .append(Math.max(1, Math.round(Integer.parseInt(parts[2]) * Math.min(sx, sy))))
                .append(' ').append(parts[3]);
        }
        HashSet<String> keys = new HashSet<>();
        JSONArray array = profile.getJSONArray("keys");
        for (int i = 0; i < array.length(); i++) keys.add(array.getString(i));
        SharedPreferences.Editor edit = prefs.edit();
        if (reset || !prefs.contains(LAYOUT)) edit.putString(LAYOUT, layout.toString());
        if (reset || !prefs.contains(KEYS)) edit.putStringSet(KEYS, keys);
        edit.apply();
    }
}
