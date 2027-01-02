import greet.api.Greeter;
open module greet.impl { requires transitive greet.api; provides Greeter with greet.impl.Hi, greet.impl.Factory; }
