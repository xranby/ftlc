package greet.impl; public class Hi implements greet.api.Greeter { public String greet(String n) { return "Hi " + n + ", " + greet.hidden.Secret.word(); } }
