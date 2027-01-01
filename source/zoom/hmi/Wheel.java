package aanav;

import java.io.File;
import java.io.FileOutputStream;

/** Observer only. The original navigation service has already handled the call. */
public final class Wheel {
    private static Wheel instance;
    private final File target;
    private int plus, minus;

    Wheel(String file) { target = new File(file); publish(' '); }

    public static synchronized void init() {
        try {
            if (instance == null) instance = new Wheel("/dev/shmem/aanav.zoom");
        } catch (Throwable ignored) { }
    }

    public static synchronized void observe(int steps) {
        try {
            init();
            if (instance != null) instance.accept(steps);
        } catch (Throwable ignored) { }
    }

    synchronized void accept(int steps) {
        if (steps == 1 || steps == 127) plus = (plus + 1) % 100000000;
        if (steps == -1 || steps == -128) minus = (minus + 1) % 100000000;
        // Only the CarPlay worker knows when the current session ends.
        publish(steps == 127 ? '+' : steps == -128 ? '-' : ' ');
    }

    private void publish(char hold) {
        File tmp = null;
        try {
            String a = "00000000" + plus, b = "00000000" + minus;
            String line = a.substring(a.length()-8) + hold + b.substring(b.length()-8) + "\n";
            // Same directory, one rename. Never truncate the live file.
            tmp = File.createTempFile("aanav-zoom-", ".tmp", target.getAbsoluteFile().getParentFile());
            FileOutputStream out = new FileOutputStream(tmp);
            try { out.write(line.getBytes("US-ASCII")); } finally { out.close(); }
            if (tmp.renameTo(target)) tmp = null;
        } catch (Throwable ignored) {
            // Keep the original navigation call independent of file errors.
        } finally {
            if (tmp != null) tmp.delete();
        }
    }
}
