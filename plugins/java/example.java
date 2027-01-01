// ./ftlc-plugins -O3 plugins/java/example.java -o example && ./example some words to count
import java.util.*;
import java.util.stream.*;

sealed interface Shape permits Circle, Box {}
record Circle(double radius) implements Shape {}
record Box(double width, double height) implements Shape {}

double area(Shape s) {
    return switch (s) {
        case Circle(var r) -> Math.PI * r * r;
        case Box(var w, var h) when w == h -> w * w;
        case Box(var w, var h) -> w * h;
    };
}

void main(String[] args) {
    for (Shape s : List.of(new Circle(1), new Box(2, 3))) IO.println(s + " has area " + area(s));
    var words = args.length > 0 ? args : "the quick brown fox jumps over the lazy dog the end".split(" ");
    Map<String, Long> counts = Arrays.stream(words).collect(Collectors.groupingBy(w -> w, TreeMap::new, Collectors.counting()));
    counts.forEach((w, n) -> IO.println("%-6s %s".formatted(w, "*".repeat(n.intValue()))));
}
