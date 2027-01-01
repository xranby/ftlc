import java.util.*;
public class Heap {
    static class Tree { Tree l, r; int v; Tree(int d) { v = d; if (d > 0) { l = new Tree(d - 1); r = new Tree(d - 1); } } int check() { return 1 + (l == null ? 0 : l.check() + r.check()); } }
    public static void main(String[] a) {
        Tree keep = new Tree(16); long sum = 0; for (int i = 0; i < 400; i++) sum += new Tree(12).check(); System.out.println(sum + " " + keep.check());
        Map<Integer, String> m = new HashMap<>(); for (int i = 0; i < 300000; i++) { m.put(i, "v" + i); if (i % 3 == 0) m.remove(i / 2); } int n = 0; for (var e : m.entrySet()) if (e.getValue().equals("v" + e.getKey())) n++; System.out.println(m.size() + " " + n);
        List<byte[]> big = new ArrayList<>(); for (int i = 0; i < 3000; i++) { byte[] b = new byte[100000 + i]; b[i] = (byte) i; if (i % 100 == 0) big.add(b); } int t = 0; for (int i = 0; i < big.size(); i++) t += big.get(i)[i * 100]; System.out.println(t); String s = ""; for (int i = 0; i < 3000; i++) s += i % 10; System.out.println(s.length() + " " + s.hashCode());
        Random r = new Random(42); System.out.println(r.nextInt() + " " + r.nextInt(100) + " " + r.nextDouble() + " " + r.nextLong() + " " + r.nextGaussian() + " " + r.nextBoolean()); List<Integer> l = new ArrayList<>(); for (int i = 0; i < 20; i++) l.add(i); Collections.shuffle(l, new Random(7)); System.out.println(l); int[] q = new Random(1).ints(50000, 0, 1000000).toArray(); Arrays.sort(q); boolean ok = true; for (int i = 1; i < q.length; i++) ok &= q[i - 1] <= q[i]; System.out.println(ok + " " + q[0] + " " + Arrays.binarySearch(q, q[777]) / 1000);
    }
}
