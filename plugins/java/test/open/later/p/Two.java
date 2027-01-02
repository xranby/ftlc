package p; import h.Hub; import java.util.*;
public class Two implements Hub.Plugin, Runnable {
    enum Kind { A, B { String say() { return "bee"; } }; String say() { return "a"; } }
    static class Polite implements One.Greeter { public String greet(String w) { return "good day " + w + ";"; } }
    public Object ask(Object o) {
        if (o instanceof Integer i) return i == 3 ? Kind.values() : new int[] {i, i * i};
        One.greeters.add(new Polite()); One.greeters.add(w -> Kind.valueOf("B").say() + w); Hub.listeners.add(s -> System.out.println("two heard " + s));
        StringBuilder b = new StringBuilder(); for (One.Greeter g : One.greeters) b.append(g.twice("2")); One.Box x = (One.Box) ((One) o).ask(5);
        return b + " " + One.asked + " " + x + switch (Kind.B) { case A -> 1; case B -> 2; };
    }
    public void run() { synchronized (Hub.shared) { Hub.shared.put("thread", Thread.currentThread() != null); } }
}
