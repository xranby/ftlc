// MIT License, see LICENSE

// Native methods that are compiled with the program, see Natives.c and FTLC_JAVA_NATIVE.
public class Natives {
    private final int own = 40;
    private static native long make(String name);
    private static native String name(long at);
    private static native int sum(int[] a, boolean on, byte b, char c, short s, float f, double d, String text);
    private native int mine(int more);
    private static native void fill(byte[] to, int from, int n);
    private static native Object[] pair(Object a, Object b);
    private static native void refuse(String why);

    public static void main(String[] args) {
        System.loadLibrary("natives");
        long at = make("gamp");
        System.out.println(at != 0);
        System.out.println(name(at) + " " + name(0));
        System.out.println(sum(new int[] {1, 2, 3}, true, (byte) -7, 'A', (short) -300, 2.5f, .25, "four"));
        System.out.println(new Natives().mine(2));
        byte[] b = new byte[6];
        fill(b, 1, 4);
        System.out.println(java.util.Arrays.toString(b));
        Object[] two = pair("x", 5);
        System.out.println(two.length + " " + two[0] + two[1]);
        try {
            refuse("not now");
        } catch (IllegalStateException e) {
            System.out.println(e.getMessage());
        }
        try {
            fill(b, 4, 4);
        } catch (ArrayIndexOutOfBoundsException e) {
            System.out.println("outside");
        }
        // What Java has otherwise than C
        System.out.println(Math.pow(1, Double.NaN) + " " + Math.pow(-1, Double.POSITIVE_INFINITY) + " " + Math.pow(Double.NaN, 0) + " " + Math.pow(2, 10));
    }
}
