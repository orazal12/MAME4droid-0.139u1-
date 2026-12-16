/*
 * MAME2118 - modern ROM list frontend.
 * Based on MAME4droid by David Valdeita (Seleuco). GPL / MAME license.
 */

package com.seleuco.mame4droid;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.preference.PreferenceManager;
import android.view.KeyEvent;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.ListView;
import android.widget.TextView;

import com.seleuco.mame4droid.helpers.PrefsHelper;
import com.seleuco.mame4droid.prefs.UserPreferences;

import java.io.File;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

public class RomListActivity extends Activity {

    private List<File> romFiles = new ArrayList<File>();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setTitle("");
        if (android.os.Build.VERSION.SDK_INT >= 11 && getActionBar() != null)
            getActionBar().hide();
        setContentView(R.layout.romlist);

        TextView subtitle = (TextView) findViewById(R.id.romSubtitle);
        TextView emptyText = (TextView) findViewById(R.id.romEmpty);
        ListView listView = (ListView) findViewById(R.id.romList);

        Button settingsBtn = (Button) findViewById(R.id.settingsBtn);
        settingsBtn.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                startActivity(new Intent(RomListActivity.this, UserPreferences.class));
            }
        });

        loadRoms();

        ArrayAdapter<File> adapter = new ArrayAdapter<File>(this, R.layout.rom_row, romFiles) {
            @Override
            public View getView(int position, View convertView, ViewGroup parent) {
                View row = convertView;
                if (row == null) {
                    row = LayoutInflater.from(parent.getContext()).inflate(R.layout.rom_row, parent, false);
                }
                File f = getItem(position);
                TextView title = (TextView) row.findViewById(R.id.rowTitle);
                TextView sub = (TextView) row.findViewById(R.id.rowSub);
                String name = f.getName();
                if (name.toLowerCase(Locale.US).endsWith(".zip"))
                    name = name.substring(0, name.length() - 4);
                title.setText(name);
                sub.setText(formatSize(f.length()) + "  •  " + f.getName());
                return row;
            }
        };
        listView.setAdapter(adapter);
        listView.setOnItemClickListener(new AdapterView.OnItemClickListener() {
            public void onItemClick(AdapterView<?> parent, View view, int position, long id) {
                File f = romFiles.get(position);
                Intent intent = new Intent(Intent.ACTION_VIEW);
                intent.setData(Uri.fromFile(f));
                intent.setClass(RomListActivity.this, MAME4droid.class);
                startActivity(intent);
            }
        });

        // Counter like the native menu: "Game: 1/20", follows D-pad selection.
        listView.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                subtitle.setText("Game: " + (position + 1) + "/" + romFiles.size());
            }

            public void onNothingSelected(AdapterView<?> parent) {
            }
        });

        // Left/Right jump a full page (handy with thousands of ROMs).
        listView.setOnKeyListener(new View.OnKeyListener() {
            public boolean onKey(View v, int keyCode, KeyEvent event) {
                if (event.getAction() != KeyEvent.ACTION_DOWN)
                    return false;
                int step = Math.max(1, listView.getChildCount());
                int pos = listView.getSelectedItemPosition();
                if (keyCode == KeyEvent.KEYCODE_DPAD_LEFT) {
                    listView.setSelection(Math.max(0, pos - step));
                    return true;
                }
                if (keyCode == KeyEvent.KEYCODE_DPAD_RIGHT) {
                    listView.setSelection(Math.min(romFiles.size() - 1, pos + step));
                    return true;
                }
                return false;
            }
        });

        if (romFiles.isEmpty()) {
            listView.setVisibility(View.GONE);
            emptyText.setVisibility(View.VISIBLE);
            subtitle.setText("No games found");
            emptyText.setText("No games found.\nCopy your zipped ROMs to:\n" + primaryRomsDir().getAbsolutePath());
        } else {
            subtitle.setText("Game: 1/" + romFiles.size());
            listView.setSelection(0);
            listView.post(new Runnable() {
                public void run() {
                    listView.requestFocus();
                }
            });
        }
    }

    private void loadRoms() {
        romFiles.clear();
        Map<String, File> byName = new LinkedHashMap<String, File>();

        String prefDir = PreferenceManager.getDefaultSharedPreferences(this)
                .getString(PrefsHelper.PREF_ROMsDIR, null);
        List<File> dirs = new ArrayList<File>();
        if (prefDir != null && prefDir.length() != 0) {
            dirs.add(new File(prefDir));
        } else {
            dirs.add(new File(getExternalFilesDir(null), "roms"));
            dirs.add(new File(Environment.getExternalStorageDirectory(), "MAME4droid/roms"));
            dirs.add(new File(Environment.getExternalStorageDirectory(), "ROMs"));
        }

        for (File dir : dirs) {
            File[] files = dir.listFiles();
            if (files == null)
                continue;
            for (File f : files) {
                if (f.isFile() && f.getName().toLowerCase(Locale.US).endsWith(".zip")) {
                    String key = f.getName().toLowerCase(Locale.US);
                    if (!byName.containsKey(key))
                        byName.put(key, f);
                }
            }
            // With an explicit prefs dir, that is the only source (like the core).
            if (prefDir != null && prefDir.length() != 0)
                break;
        }

        romFiles.addAll(byName.values());
        Collections.sort(romFiles, new Comparator<File>() {
            public int compare(File a, File b) {
                return a.getName().compareToIgnoreCase(b.getName());
            }
        });
    }

    private File primaryRomsDir() {
        File ext = getExternalFilesDir(null);
        if (ext != null)
            return new File(ext, "roms");
        return new File(Environment.getExternalStorageDirectory(), "MAME4droid/roms");
    }

    private static String formatSize(long bytes) {
        if (bytes < 1024 * 1024)
            return (bytes / 1024) + " KB";
        return String.format(Locale.US, "%.1f MB", bytes / (1024.0 * 1024.0));
    }
}
