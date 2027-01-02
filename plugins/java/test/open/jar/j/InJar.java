package j;
public class InJar implements Comparable<InJar> { int n = 7; public double sum(int a, double b) { return a + b + n; } public static String name() { return "jar"; } public void fail() { throw new IllegalStateException("as planned"); } public int compareTo(InJar o) { return n - o.n; } public String toString() { return "InJar" + n; } }
