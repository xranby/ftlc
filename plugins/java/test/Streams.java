import java.util.*;
import java.util.function.*;
import java.util.stream.*;
public class Streams {
    record Person(String name, int age, String city) {}
    public static void main(String[] args) {
        List<Person> ps = List.of(new Person("Ada", 36, "London"), new Person("Bo", 20, "Oslo"), new Person("Cy", 51, "Oslo"), new Person("Di", 20, "Lund"));
        System.out.println(ps.stream().filter(p -> p.age() > 20).map(Person::name).collect(Collectors.toList()));
        System.out.println(ps.stream().sorted(Comparator.comparingInt(Person::age).thenComparing(Person::name, Comparator.reverseOrder())).map(Person::name).collect(Collectors.joining(", ", "[", "]")));
        System.out.println(new TreeMap<>(ps.stream().collect(Collectors.groupingBy(Person::city, Collectors.counting()))));
        { var z = ps.stream().collect(Collectors.groupingBy(p -> p.city().charAt(0), TreeMap::new, Collectors.mapping(p -> p.name().toUpperCase(), Collectors.toList()))); System.out.println(z); }
        System.out.println(ps.stream().mapToInt(Person::age).sum() + " " + ps.stream().mapToInt(Person::age).average().getAsDouble() + " " + ps.stream().mapToInt(Person::age).summaryStatistics());
        System.out.println(IntStream.rangeClosed(1, 10).mapToObj(i -> i * i).map(String::valueOf).collect(Collectors.joining("-")));
        System.out.println(Stream.iterate(1, x -> x * 2).limit(12).reduce(0, Integer::sum) + " " + Stream.of("a", "b", "a").distinct().count());
        System.out.println(Arrays.stream(new int[] {3, 1, 2}).boxed().sorted(Collections.reverseOrder()).toList());
        System.out.println(ps.stream().collect(Collectors.partitioningBy(p -> p.age() < 30, Collectors.averagingInt(Person::age))));
        Map<String, Integer> m = ps.stream().collect(Collectors.toMap(Person::name, Person::age, (a, b) -> a, LinkedHashMap::new)); System.out.println(m);
        m.entrySet().stream().sorted(Map.Entry.<String, Integer>comparingByValue().reversed().thenComparing(Map.Entry.comparingByKey())).forEach(e -> System.out.print(e.getKey() + "=" + e.getValue() + ";")); System.out.println();
        System.out.println(Stream.of(List.of(1, 2), List.of(3), List.<Integer>of()).flatMap(List::stream).map(x -> x + 0.5).toList());
        Optional<Person> old = ps.stream().max(Comparator.comparing(Person::age)); System.out.println(old.map(Person::name).orElse("none") + " " + ps.stream().anyMatch(p -> p.city().equals("Lund")) + " " + ps.stream().filter(p -> p.age() > 99).findFirst().isPresent());
        { var z = IntStream.iterate(0, i -> i + 3).takeWhile(i -> i < 20).filter(i -> i % 2 == 0).boxed().collect(Collectors.toCollection(ArrayDeque::new)); System.out.println(z); }
        { var z = "hello world".chars().filter(Character::isLetter).mapToObj(c -> (char) c).collect(Collectors.groupingBy(Function.identity(), TreeMap::new, Collectors.counting())); System.out.println(z); }
        String[] arr = Stream.of("x", "yy", "zzz").toArray(String[]::new); System.out.println(arr.length + arr[2]); double[] d = DoubleStream.of(1, 2, 3).map(Math::sqrt).toArray(); System.out.println(Arrays.toString(d));
        Supplier<Stream<Integer>> s = () -> IntStream.range(0, 100).boxed(); System.out.println(s.get().skip(10).limit(5).map(i -> i % 2 == 0 ? "e" + i : "o" + i).collect(Collectors.toList()));
        BinaryOperator<Integer> mx = BinaryOperator.maxBy(Comparator.naturalOrder()); System.out.println(mx.apply(3, 9)); UnaryOperator<String> up = String::toUpperCase; System.out.println(up.andThen(x -> x + "!").apply("hey"));
        System.out.println(ps.stream().map(p -> switch (p.city()) { case "Oslo" -> 1; default -> 2; }).mapToInt(Integer::intValue).sum());
        List<int[]> pairs = IntStream.rangeClosed(1, 20).boxed().flatMap(a -> IntStream.rangeClosed(a, 20).filter(b -> Math.sqrt(a * a + b * b) % 1 == 0).mapToObj(b -> new int[] {a, b, (int) Math.sqrt(a * a + b * b)})).toList(); pairs.forEach(p -> System.out.print(Arrays.toString(p))); System.out.println();
    }
}
