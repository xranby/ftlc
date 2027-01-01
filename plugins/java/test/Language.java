import java.util.*;
import java.util.function.*;
public class Language {
    sealed interface Shape permits Circle, Square, Rect {}
    record Circle(double r) implements Shape {}
    record Square(double s) implements Shape {}
    record Rect(double w, double h) implements Shape {}
    enum Color { RED, GREEN { @Override String nice() { return "grass"; } }, BLUE; String nice() { return name().toLowerCase(); } }
    static double area(Shape s) { return switch (s) { case Circle c -> Math.PI * c.r() * c.r(); case Square q -> q.s() * q.s(); case Rect(double w, double h) when w == h -> w * w; case Rect(var w, var h) -> w * h; }; }
    static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
    static int tryIt(int n) { try { if (n == 0) return 1; if (n == 1) throw new IllegalStateException("one"); return 10 / (n - 2); } catch (ArithmeticException e) { System.out.println("caught " + e.getMessage()); return -1; } finally { System.out.println("finally " + n); } }
    interface Greeter { String greet(String n); default Greeter twice() { return x -> greet(greet(x)); } }
    static class Counter { private int n; Counter inc() { n++; return this; } class View { int get() { return n; } } View view() { return new View(); } }
    static <T extends Comparable<T>> T max(List<? extends T> l) { T b = null; for (T t : l) if (b == null || t.compareTo(b) > 0) b = t; return b; }
    static int order(int a, int b, int c) { return a * 100 + b * 10 + c; }
    public static void main(String[] args) {
        System.out.println(fib(20) + " " + Integer.MAX_VALUE + 1 + " " + (Integer.MAX_VALUE + 1) + " " + (-7 / 2) + " " + (-7 % 3) + " " + (-7 >>> 28) + " " + (-7 >> 1) + " " + (1 << 33) + " " + (1L << 33));
        System.out.println((byte) 200 + " " + (char) 66 + " " + (int) 3.99e10 + " " + (long) Double.NaN + " " + 'a' + 1 + " " + (char) ('a' + 1) + " " + 0.1f + " " + 1e10 + " " + 1.0e-5 + " " + 100.0 + " " + (float) 1e10);
        int i = 0; i = i++ + ++i; System.out.println(i + " " + order(i++, i++, i++));
        int[] a = {5, 3, 1}; int k = 0; a[k++] = a[k] + k; System.out.println(Arrays.toString(a)); a[1] += 10; a[2]++; System.out.println(Arrays.toString(a));
        for (Shape s : new Shape[] {new Circle(1), new Square(2), new Rect(3, 3), new Rect(2, 5)}) System.out.println(s + " " + area(s));
        for (Color c : Color.values()) { switch (c) { case RED: System.out.print("r "); case GREEN: System.out.print("g "); break; default: System.out.print("other "); } System.out.println(c + " " + c.nice() + " " + c.ordinal() + " " + Color.valueOf("BLUE").compareTo(c)); }
        for (int n = 0; n < 4; n++) try { System.out.println(tryIt(n)); } catch (IllegalStateException e) { System.out.println(e); }
        Greeter g = n -> "Hi " + n; System.out.println(g.twice().greet("Bo"));
        Counter c = new Counter().inc().inc(); Counter.View v = c.view(); c.inc(); System.out.println(v.get());
        List<String> l = new ArrayList<>(List.of("pear", "fig", "apple")); Collections.sort(l); System.out.println(l + " " + max(l)); l.sort(Comparator.comparing(String::length).thenComparing(Comparator.reverseOrder())); System.out.println(l);
        Map<String, Integer> m = new HashMap<>(); for (String s : "the cat and the dog and the bird".split(" ")) m.merge(s, 1, Integer::sum); System.out.println(new TreeMap<>(m));
        StringBuilder sb = new StringBuilder(); outer: for (int x = 0; x < 5; x++) for (int y = 0; y < 5; y++) { if (y == 3) continue outer; if (x == 3) break outer; sb.append(x * y).append(','); } System.out.println(sb.reverse());
        Function<Integer, Function<Integer, Integer>> add = x -> y -> x + y; System.out.println(add.apply(3).apply(4)); Supplier<List<String>> sup = ArrayList::new; List<String> e = sup.get(); e.add("x"); System.out.println(e);
        Object o = 42; if (o instanceof Integer n && n > 40) System.out.println("big " + (n + 1)); if (!(o instanceof String str)) System.out.println("no string"); else System.out.println(str.length());
        String t = switch (l.size()) { case 1, 2 -> "few"; case 3 -> { String q = "three"; yield q + "!"; } default -> "many"; }; System.out.println(t);
        try { Object x = "s"; Integer n = (Integer) x; } catch (ClassCastException ex) { System.out.println("CCE"); } try { a[3] = 1; } catch (ArrayIndexOutOfBoundsException ex) { System.out.println(ex.getMessage()); } try { String s = null; s.length(); } catch (NullPointerException ex) { System.out.println("NPE"); }
        long sum = 0; for (long q = 0; q < 1000000; q++) sum += q * q % 7; System.out.println(sum); System.out.printf("%5.2f|%-6s|%06d|%x|%,d|%e%n", 3.14159, "ab", 42, 255, 1234567, 12345.678);
        int[][] grid = new int[3][4]; grid[1][2] = 7; System.out.println(Arrays.deepToString(grid)); Runnable r = () -> System.out.println("run " + l.get(0)); r.run(); var text = """
            Hello
              "block" \
            end
            """; System.out.print(text); System.out.println("hash " + "hello".hashCode() + " " + new Rect(1, 2).equals(new Rect(1, 2)) + " " + List.of(1, 2, 3).hashCode() + " " + Objects.hash(1, "a", 2.5));
        char ch = 'x'; ch += 1; System.out.println(ch); short sh = (short) 40000; System.out.println(sh); Integer i1 = 127, i2 = 127, i3 = 1000, i4 = 1000; System.out.println((i1 == i2) + " " + (i3 == i4) + " " + i3.equals(i4));
    }
}
