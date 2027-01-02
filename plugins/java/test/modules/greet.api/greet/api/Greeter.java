package greet.api; public interface Greeter { String greet(String n); default int rank() { return 0; } }
