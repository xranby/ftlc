package app;
import module java.base;
import module greet.api;
import java.lang.module.ModuleDescriptor;
public class Main {
    public static void main(String[] a) throws Exception {
        for (Greeter g : ServiceLoader.load(Greeter.class)) System.out.println(g.greet("gamp") + " " + g.rank() + " " + g.getClass().getModule());
        System.out.println(ServiceLoader.load(Greeter.class).stream().map(p -> p.type().getSimpleName()).toList() + " " + ServiceLoader.load(Runnable.class).findFirst());
        Module m = Main.class.getModule(), api = Greeter.class.getModule();
        System.out.println(m + " " + m.isNamed() + " " + String.class.getModule() + " " + int[].class.getModule().getName() + " " + m.canRead(api) + " " + api.canRead(m));
        System.out.println(new TreeSet<>(api.getPackages()) + " " + api.isExported("greet.api") + api.isExported("greet.hidden") + api.isExported("greet.hidden", ModuleLayer.boot().findModule("greet.impl").get()) + " " + api.isOpen("greet.api"));
        ModuleDescriptor d = ModuleLayer.boot().findModule("greet.impl").get().getDescriptor();
        System.out.println(d.name() + " " + d.isOpen() + " " + d.provides() + " " + new TreeSet<>(d.requires()).stream().map(r -> r.name()).toList());
        System.out.println(m.getDescriptor().uses() + " " + m.canUse(Greeter.class) + " " + m.canUse(Runnable.class));
    }
}
