package p; import h.Hub; import java.util.*;
public class One implements Hub.Plugin {
    public interface Greeter { String greet(String who); default String twice(String w) { return greet(w) + greet(w); } }
    public static final List<Greeter> greeters = new ArrayList<>(); static int asked;
    public record Box(int n, String s) {}
    public One() { greeters.add(w -> "hi " + w + "."); Hub.shared.put("one", 1); }
    public Object ask(Object o) { asked++; if (o instanceof Integer i) return new Box(i, "b" + i % 7); for (Hub.Listener l : Hub.listeners) l.heard("one " + o.getClass().getName()); StringBuilder b = new StringBuilder(); for (Greeter g : greeters) b.append(g.twice("x")); return b + " " + asked; }
}
