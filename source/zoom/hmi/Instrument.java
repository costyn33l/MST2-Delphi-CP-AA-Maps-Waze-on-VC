import java.io.*;
import java.util.jar.*;
import jdk.internal.org.objectweb.asm.*;
import jdk.internal.org.objectweb.asm.tree.*;

/** Offline JDK 8 tool. Only the matching MapScale class and Wheel go into the overlay. */
public final class Instrument implements Opcodes {
    static final String MAP = "de/vw/mib/bap/mqbab2/navsd/functions/MapScale";
    static final String SERVICE = "de/vw/mib/bap/mqbab2/common/api/navigation/NavigationService";

    static byte[] instrument(InputStream input) throws IOException {
        ClassNode cls = new ClassNode();
        new ClassReader(input).accept(cls, 0);
        if (!MAP.equals(cls.name)) throw new IOException("Unexpected MapScale class");
        int calls = 0, constructors = 0;
        for (MethodNode m : cls.methods) {
            int local = m.maxLocals;
            for (AbstractInsnNode op : m.instructions.toArray()) {
                if (op.getOpcode() == RETURN && "<init>".equals(m.name)) {
                    m.instructions.insertBefore(op, new MethodInsnNode(INVOKESTATIC,
                            "aanav/Wheel", "init", "()V", false));
                    constructors++;
                }
                if (!(op instanceof MethodInsnNode)) continue;
                MethodInsnNode call = (MethodInsnNode)op;
                if ("aanav/Wheel".equals(call.owner)) throw new IOException("Already instrumented");
                if (!SERVICE.equals(call.owner) || !"setMapScaleSteps".equals(call.name)) continue;
                boolean two = "(II)V".equals(call.desc);
                if (call.getOpcode() != INVOKEINTERFACE || (!two && !"(I)V".equals(call.desc)))
                    throw new IOException("Unknown scale API: " + call.desc);
                // Save the signed step. Leave receiver and both arguments unchanged.
                InsnList before = new InsnList();
                if (two) before.add(new InsnNode(SWAP));
                before.add(new InsnNode(DUP));
                before.add(new VarInsnNode(ISTORE, local));
                if (two) before.add(new InsnNode(SWAP));
                m.instructions.insertBefore(op, before);
                InsnList after = new InsnList();
                after.add(new VarInsnNode(ILOAD, local));
                after.add(new MethodInsnNode(INVOKESTATIC, "aanav/Wheel", "observe", "(I)V", false));
                m.instructions.insert(op, after);
                calls++;
            }
        }
        if (calls == 0 || constructors == 0) throw new IOException("No supported MapScale binding");
        ClassWriter writer = new ClassWriter(ClassWriter.COMPUTE_MAXS);
        cls.accept(writer);
        return writer.toByteArray();
    }

    public static void main(String[] args) throws IOException {
        try (JarFile stock = new JarFile(args[0])) {
            JarEntry entry = stock.getJarEntry(MAP + ".class");
            if (entry == null) throw new IOException("Missing " + MAP);
            byte[] updated = instrument(stock.getInputStream(entry));
            File output = new File(args[1], MAP + ".class");
            output.getParentFile().mkdirs();
            try (FileOutputStream stream = new FileOutputStream(output)) { stream.write(updated); }
        }
    }
}
