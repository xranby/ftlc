package h;
import java.util.*; import java.net.*; import java.io.*;
public class Hub {
    public interface Plugin { Object ask(Object o); }
    public interface Listener { void heard(String s); }
    public static final List<Listener> listeners = new ArrayList<>();
    public static final Map<String, Object> shared = new TreeMap<>();
    static Plugin load(String n) throws Exception { return (Plugin) Class.forName(n).getConstructor().newInstance(); }
    public static void main(String[] a) throws Exception {
        listeners.add(s -> System.out.println("hub heard " + s));
        listeners.add(new Listener() { int n; public void heard(String s) { System.out.println("local heard " + ++n + " " + s); } });
        Plugin one = load("p.One"); System.out.println(one.ask("hello"));
        Plugin two = load("p.Two"); System.out.println(two.ask(one)); System.out.println(one.ask(two));
        System.out.println(shared);
        URLClassLoader l = new URLClassLoader(new URL[] {new URL("file:" + a[0])});
        Class<?> c = l.loadClass("j.InJar"); Object o = c.getDeclaredConstructor().newInstance();
        System.out.println(c.getMethod("sum", int.class, double.class).invoke(o, 2, 0.5) + " " + c.getMethod("name").invoke(null) + " " + o + " " + (o instanceof Comparable));
        try { c.getMethod("fail").invoke(o); } catch (java.lang.reflect.InvocationTargetException e) { System.out.println("target " + e.getCause()); }
        Object[] keep = new Object[100]; for (int i = 0; i < 300000; i++) { Object x = one.ask(i); keep[i % 100] = x; } System.out.println(keep[99] + " " + keep[0].getClass().getName());
        Thread t = new Thread((Runnable) two); t.start(); t.join(); System.out.println(shared.get("thread"));
        for (Object e : (Object[]) two.ask(3)) System.out.println(e + " " + e.getClass() + " " + e.hashCode() % 1); System.out.println(Arrays.toString((int[]) two.ask(4)));
    }
}
