package org.gerktig.blobbytv;

import android.Manifest;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * SDL host activity. The native game lives in libblobby.so (last entry = main library).
 * On start, images from Pictures/Blobby-BackGrounds are converted to game backgrounds
 * (800x600 BMP with the net added) and placed in the game's data folder.
 */
public class BlobbyActivity extends SDLActivity {
    private static final String TAG = "Blobby";
    private static final int REQ_STORAGE = 1001;
    private static final int W = 800;
    private static final int H = 600;

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",
            "physfs",
            "blobby"
        };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT >= 23
                && checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] { Manifest.permission.READ_EXTERNAL_STORAGE }, REQ_STORAGE);
        } else {
            importBackgroundsAsync();
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        Log.i(TAG, "window focus " + hasFocus);
    }

    /** After pointer capture is released Android TV can leave the surface without view focus: ask for it back. */
    @Override
    public void onPointerCaptureChanged(boolean hasCapture) {
        super.onPointerCaptureChanged(hasCapture);
        Log.i(TAG, "pointer capture " + hasCapture);
        if (!hasCapture && mSurface != null) {
            mSurface.post(new Runnable() {
                @Override
                public void run() {
                    mSurface.setFocusable(true);
                    mSurface.setFocusableInTouchMode(true);
                    mSurface.requestFocus();
                }
            });
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQ_STORAGE && grantResults.length > 0
                && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
            importBackgroundsAsync();
        } else if (requestCode == REQ_STORAGE) {
            Log.w(TAG, "storage permission denied, custom backgrounds are not imported");
        }
    }

    private void importBackgroundsAsync() {
        new Thread(new Runnable() {
            @Override
            public void run() {
                try {
                    importBackgrounds();
                } catch (Throwable t) {
                    Log.e(TAG, "background import failed", t);
                }
            }
        }, "blobby-bg-import").start();
    }

    private static boolean isImage(String name) {
        String n = name.toLowerCase();
        return n.endsWith(".jpg") || n.endsWith(".jpeg") || n.endsWith(".png")
                || n.endsWith(".bmp") || n.endsWith(".webp") || n.endsWith(".gif");
    }

    private void importBackgrounds() throws IOException {
        File srcDir = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_PICTURES),
                "Blobby-BackGrounds");
        File dstDir = new File(getFilesDir(), "backgrounds");
        File listFile = new File(getFilesDir(), "imported_backgrounds.txt");
        if (!dstDir.exists() && !dstDir.mkdirs()) {
            Log.w(TAG, "cannot create " + dstDir);
            return;
        }

        // names imported last time, so that deleted source images disappear from the game again
        Set<String> previous = new HashSet<String>();
        if (listFile.exists()) {
            java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(listFile));
            try {
                String line;
                while ((line = r.readLine()) != null) {
                    previous.add(line.trim());
                }
            } finally {
                r.close();
            }
        }

        File[] files = srcDir.listFiles();
        if (files == null) {
            Log.i(TAG, "no folder " + srcDir + " (create it and put pictures there)");
            files = new File[0];
        }
        Arrays_sort(files);

        Bitmap overlay = null;
        List<String> imported = new ArrayList<String>();
        StringBuilder settings = new StringBuilder();
        for (File f : files) {
            if (!f.isFile() || !isImage(f.getName())) {
                continue;
            }
            String clean = f.getName().substring(0, f.getName().lastIndexOf('.'));

            // options encoded in the file name: _net (already has a net), _noshadow, _dy30 (shadows 30 px lower), _a120 (shadow opacity 0..255)
            boolean hasNet = clean.toLowerCase().contains("_net");
            clean = clean.replaceAll("(?i)_net", "");
            boolean noShadow = clean.toLowerCase().contains("_noshadow");
            clean = clean.replaceAll("(?i)_noshadow", "");
            Integer dy = null;
            Integer alpha = null;
            Matcher m = Pattern.compile("(?i)_dy(-?\\d+)").matcher(clean);
            if (m.find()) {
                dy = Integer.valueOf(m.group(1));
                clean = m.replaceFirst("");
            }
            m = Pattern.compile("(?i)_a(\\d+)").matcher(clean);
            if (m.find()) {
                alpha = Integer.valueOf(m.group(1));
                clean = m.replaceFirst("");
            }
            String name = clean.replaceAll("[^A-Za-z0-9_-]", "-");
            if (noShadow || dy != null || alpha != null) {
                settings.append(name);
                if (noShadow) {
                    settings.append(" shadow=0");
                }
                if (dy != null) {
                    settings.append(" shadow_dy=").append(dy);
                }
                if (alpha != null) {
                    settings.append(" shadow_alpha=").append(alpha);
                }
                settings.append('\n');
            }

            File out = new File(dstDir, name + ".bmp");
            imported.add(name);
            if (out.exists() && out.lastModified() >= f.lastModified()) {
                continue; // already converted
            }
            if (overlay == null && !hasNet) {
                InputStream is = getAssets().open("net_overlay.png");
                try {
                    overlay = BitmapFactory.decodeStream(is);
                } finally {
                    is.close();
                }
            }
            try {
                convert(f, out, hasNet ? null : overlay);
                Log.i(TAG, "imported background " + name);
            } catch (Throwable t) {
                Log.w(TAG, "cannot convert " + f, t);
                imported.remove(name);
            }
        }

        // shadow settings from the file names (read by the game together with the bundled ones)
        File userSettings = new File(getFilesDir(), "background_settings_user.txt");
        if (settings.length() > 0) {
            FileOutputStream so = new FileOutputStream(userSettings);
            try {
                so.write(settings.toString().getBytes("UTF-8"));
            } finally {
                so.close();
            }
        } else if (userSettings.exists()) {
            userSettings.delete();
        }

        for (String old : previous) {
            if (!imported.contains(old)) {
                File gone = new File(dstDir, old + ".bmp");
                if (gone.delete()) {
                    Log.i(TAG, "removed background " + old);
                }
            }
        }

        FileOutputStream fos = new FileOutputStream(listFile);
        try {
            StringBuilder sb = new StringBuilder();
            for (String n : imported) {
                sb.append(n).append('\n');
            }
            fos.write(sb.toString().getBytes("UTF-8"));
        } finally {
            fos.close();
        }
    }

    private static void Arrays_sort(File[] files) {
        List<File> l = new ArrayList<File>();
        Collections.addAll(l, files);
        Collections.sort(l);
        for (int i = 0; i < files.length; i++) {
            files[i] = l.get(i);
        }
    }

    /** decode, crop to 4:3, scale to 800x600, add net, write 24 bit BMP */
    private void convert(File in, File out, Bitmap overlay) throws IOException {
        BitmapFactory.Options bounds = new BitmapFactory.Options();
        bounds.inJustDecodeBounds = true;
        BitmapFactory.decodeFile(in.getAbsolutePath(), bounds);
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) {
            throw new IOException("not an image");
        }
        int sample = 1;
        while (bounds.outWidth / (sample * 2) >= W && bounds.outHeight / (sample * 2) >= H) {
            sample *= 2;
        }
        BitmapFactory.Options opts = new BitmapFactory.Options();
        opts.inSampleSize = sample;
        opts.inPreferredConfig = Bitmap.Config.ARGB_8888;
        Bitmap src = BitmapFactory.decodeFile(in.getAbsolutePath(), opts);
        if (src == null) {
            throw new IOException("decode failed");
        }

        int sw = src.getWidth();
        int sh = src.getHeight();
        int cw = sw;
        int ch = sh;
        if (sw * H > sh * W) {            // too wide
            cw = sh * W / H;
        } else {                           // too tall
            ch = sw * H / W;
        }
        Bitmap cropped = Bitmap.createBitmap(src, (sw - cw) / 2, (sh - ch) / 2, cw, ch);
        Bitmap scaled = Bitmap.createScaledBitmap(cropped, W, H, true);
        Bitmap result = scaled.copy(Bitmap.Config.ARGB_8888, true);
        if (overlay != null) {
            new Canvas(result).drawBitmap(overlay, 0, 0, null);
        }

        int[] px = new int[W * H];
        result.getPixels(px, 0, W, 0, 0, W, H);
        File tmp = new File(out.getParentFile(), out.getName() + ".tmp");
        BufferedOutputStream os = new BufferedOutputStream(new FileOutputStream(tmp), 1 << 16);
        try {
            int rowBytes = W * 3;               // 2400, multiple of 4: no padding needed
            int dataSize = rowBytes * H;
            byte[] header = new byte[54];
            header[0] = 'B';
            header[1] = 'M';
            putInt(header, 2, 54 + dataSize);
            putInt(header, 10, 54);
            putInt(header, 14, 40);
            putInt(header, 18, W);
            putInt(header, 22, H);              // positive = bottom-up rows
            header[26] = 1;
            header[28] = 24;
            putInt(header, 34, dataSize);
            os.write(header);
            byte[] row = new byte[rowBytes];
            for (int y = H - 1; y >= 0; y--) {
                for (int x = 0; x < W; x++) {
                    int p = px[y * W + x];
                    row[x * 3] = (byte) (p & 0xff);            // B
                    row[x * 3 + 1] = (byte) ((p >> 8) & 0xff); // G
                    row[x * 3 + 2] = (byte) ((p >> 16) & 0xff);// R
                }
                os.write(row);
            }
        } finally {
            os.close();
        }
        if (out.exists() && !out.delete()) {
            throw new IOException("cannot replace " + out);
        }
        if (!tmp.renameTo(out)) {
            throw new IOException("cannot rename " + tmp);
        }
        src.recycle();
        result.recycle();
    }

    private static void putInt(byte[] b, int off, int v) {
        b[off] = (byte) v;
        b[off + 1] = (byte) (v >> 8);
        b[off + 2] = (byte) (v >> 16);
        b[off + 3] = (byte) (v >> 24);
    }
}
