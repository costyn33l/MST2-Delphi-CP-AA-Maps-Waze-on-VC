#!/bin/sh
set -eu
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/zoom.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
export PATH="$JAVA_HOME/bin:$PATH"
mkdir stock
cat > NavigationService.java <<'JAVA'
package de.vw.mib.bap.mqbab2.common.api.navigation;
public interface NavigationService {
    void setMapScaleSteps(int steps);
    void setMapScaleSteps(int steps, int auto);
}
JAVA
cat > MapScale.java <<'JAVA'
package de.vw.mib.bap.mqbab2.navsd.functions;
import de.vw.mib.bap.mqbab2.common.api.navigation.NavigationService;
public class MapScale {
    public void scale(NavigationService s, int steps, int auto) {
        if (auto < 0) s.setMapScaleSteps(steps);
        else s.setMapScaleSteps(steps, auto);
    }
}
JAVA
javac -source 1.3 -target 1.3 -nowarn -d stock NavigationService.java MapScale.java
jar cf stock.jar -C stock .
sh "$here/build.sh" stock.jar overlay.jar
cat > Check.java <<'JAVA'
package aanav;
import de.vw.mib.bap.mqbab2.navsd.functions.MapScale;
import de.vw.mib.bap.mqbab2.common.api.navigation.NavigationService;
import java.nio.file.*;
public class Check implements NavigationService {
    int calls;
    public void setMapScaleSteps(int n) { assert n == 1; calls++; }
    public void setMapScaleSteps(int n,int a) { assert n == -1 && a == 42; calls++; }
    static void counts(String expected) throws Exception {
        assert new String(Files.readAllBytes(Paths.get("counts")), "US-ASCII").equals(expected+"\n");
    }
    public static void main(String[] args) throws Exception {
        Wheel wheel = new Wheel("counts");
        java.lang.reflect.Field field = Wheel.class.getDeclaredField("instance");
        field.setAccessible(true);
        field.set(null,wheel);
        Check stock = new Check();
        MapScale map = new MapScale();
        counts("00000000 00000000");
        map.scale(stock,1,-1);
        counts("00000001 00000000");
        map.scale(stock,-1,42);
        counts("00000001 00000001");
        assert stock.calls == 2;
        // A reader that opened the old snapshot must still see all its bytes.
        java.io.FileInputStream old = new java.io.FileInputStream("counts");
        wheel.accept(127);
        counts("00000002+00000001");
        byte[] previous = new byte[18];
        new java.io.DataInputStream(old).readFully(previous);
        old.close();
        assert new String(previous, "US-ASCII").equals("00000001 00000001\n");
        Thread.sleep(350);
        counts("00000002+00000001");
        wheel.accept(0);
        counts("00000002 00000001");
        wheel.accept(-128);
        counts("00000002-00000002");
        wheel.accept(1);
        counts("00000003 00000002");
        System.out.println("MapScale overlay and wheel tests passed");
    }
}
JAVA
javac -cp overlay.jar:stock.jar -d . Check.java
java -Xverify:all -ea -cp overlay.jar:stock.jar:. aanav.Check
