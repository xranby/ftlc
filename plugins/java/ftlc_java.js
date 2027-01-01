/*
 * MIT License, see LICENSE
 *
 * The page's half of a Java program by ftlc's java plugin: Java's threads, by JavaScript Promise Integration (JSPI). Each is a
 * stack of WebAssembly that the engine puts aside where the thread blocks, with a stack of ftlc's own in the memory. One runs
 * at a time, and the page's own work comes between them.
 *   const java = javaThreads(); ... imports.java = java.imports; ... java.run(instance.exports)   // a promise: main has ended
 * The module is to be compiled with -Wl,--export=__stack_pointer.
 */
globalThis.javaThreads = (failed = e => { throw e; }) => {
  let wasm, running = null, since = 0, posted = false;
  const threads = new Map(), ready = [];
  const channel = new MessageChannel();
  channel.port1.onmessage = () => { posted = false; since = performance.now(); next(); };
  channel.port1.unref?.();
  const painted = new MessageChannel(), shown = [];
  painted.port1.onmessage = () => wake(shown.shift());
  painted.port1.unref?.();
  const of = at => { let t = threads.get(at); if (!t) threads.set(at, t = { at }); return t; };
  // The next one's turn: at once, or after the page had some time.
  const next = () => {
    if (running || posted || !ready.length) return;
    if (performance.now() - since > 8) { posted = true; channel.port1.ref?.(); channel.port2.postMessage(0); return; }
    const t = running = ready.shift();
    wasm.__stack_pointer.value = t.stack;
    const go = t.go;
    t.go = null;
    go();
  };
  const wake = t => { if (!t.waits) return; t.waits = false; clearTimeout(t.timer); if (t.frame) { cancelAnimationFrame(t.frame); t.frame = 0; } ready.push(t); next(); };
  const pause = (at, later) => {
    const t = of(at);
    t.stack = wasm.__stack_pointer.value;
    t.waits = true;
    const turn = new Promise(r => { t.go = r; });
    running = null;
    later(t);
    next();
    return turn;
  };
  const ended = t => { threads.delete(t.at); running = null; next(); };
  return {
    imports: {
      // As they are: then the engine puts its own instructions for them where they are called.
      sin: Math.sin, cos: Math.cos, tan: Math.tan, asin: Math.asin, acos: Math.acos, atan: Math.atan, exp: Math.exp, log: Math.log, pow: Math.pow, atan2: Math.atan2,
      block: new WebAssembly.Suspending((at, ms) => pause(at, t => { if (ms === 0) wake(t); else if (ms > 0) t.timer = setTimeout(wake, ms, t); })),
      // Until the page has shown what was drawn: requestAnimationFrame calls before that, so there is another step after it.
      // A page that nobody sees has no pictures.
      frame: new WebAssembly.Suspending(at => pause(at, t => {
        t.timer = setTimeout(wake, globalThis.requestAnimationFrame ? 200 : 16, t);
        if (globalThis.requestAnimationFrame) t.frame = requestAnimationFrame(() => { t.frame = 0; shown.push(t); painted.port2.postMessage(0); });
      })),
      wake: at => wake(of(at)),
      // With javaThreads.trace = true the console shows where exceptions were thrown: the functions have their names in a module that is not stripped.
      thrown: name => {
        if (!globalThis.javaThreads.trace) return;
        const bytes = new Uint8Array(wasm.memory.buffer), limit = Error.stackTraceLimit;
        Error.stackTraceLimit = 30;
        console.log(new TextDecoder().decode(bytes.subarray(name, bytes.indexOf(0, name))) + new Error().stack.split('\n').slice(2).map(l => '\n  ' + (/at (?:\w+\.)?([^ ]+) \(/.exec(l)?.[1] ?? l)).join(''));
        Error.stackTraceLimit = limit;
      },
      start: (at, stack) => {
        const t = of(at);
        t.stack = stack;
        t.go = () => WebAssembly.promising(wasm.java_thread)(at).then(() => ended(t), e => { ended(t); failed(e); });
        ready.push(t);
      },
    },
    run: async (exports, start = exports._start) => {
      wasm = exports;
      since = performance.now();
      running = { at: 0 };
      try { return await WebAssembly.promising(start)(); } finally { running = null; next(); }
    },
  };
};
