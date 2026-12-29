// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

//@section string string_view vector
// Bridges to C++ shared libraries, whose std::string, std::string_view and std::vector are laid out as in libstdc++.
// The compiler makes one for a function with such a parameter or result: see Parser::bridge_host_layouts.
#if defined(__linux__)
[[ftl::hooks(lib_host_out = __ftl_host_out, lib_host_in = __ftl_host_in)]];
void* __ftl_host_malloc(unsigned long n);
void __ftl_host_free(void* p);
template <class T> struct __ftl_host_of;

struct __ftl_hstr {
  char* p;
  unsigned long n;
  char b[16];
  explicit __ftl_hstr(const string& s) { set(s.data(), s.size()); }
  __ftl_hstr(const __ftl_hstr&) = delete;
  ~__ftl_hstr() { if (p != b) __ftl_host_free(p); }
  void set(const char* s, unsigned long k) {
    n = k;
    p = b;
    if (k > 15) p = (char*)__ftl_host_malloc(k + 1), __builtin_memcpy(b, &k, 8);
    __builtin_memcpy(p, s, k);
    p[k] = 0;
  }
  void assign(const string& s) {
    char* old = p;
    bool own = p != b;
    set(s.data(), s.size());
    if (own) __ftl_host_free(old);
  }
  string get() const { return string(p, n); }
};
struct __ftl_hsv {
  unsigned long n;
  const char* p;
};
template <class T> struct __ftl_hvec {
  using H = typename __ftl_host_of<T>::type;
  H *b, *e, *c;
  explicit __ftl_hvec(const vector<T>& v) { set(v); }
  __ftl_hvec(const __ftl_hvec&) = delete;
  ~__ftl_hvec() { drop(); }
  void set(const vector<T>& v) {
    b = e = c = nullptr;
    if (v.empty()) return;
    b = e = (H*)__ftl_host_malloc(v.size() * sizeof(H));
    for (const T& x : v) __ftl_host_of<T>::make(e++, x);
    c = e;
  }
  void drop() {
    for (H* i = b; i != e; ++i) i->~H();
    if (b) __ftl_host_free(b);
  }
  void assign(const vector<T>& v) { drop(), set(v); }
  vector<T> get() const {
    vector<T> r;
    r.reserve((unsigned long)(e - b));
    for (H* i = b; i != e; ++i) r.push_back(__ftl_host_of<T>::get(*i));
    return r;
  }
};

// How a type is held in the system's layout. `same` for one that is laid out alike.
template <class T> struct __ftl_host_of {
  using type = T;
  static constexpr bool same = true;
  static void make(T* at, const T& x) { ::new ((void*)at) T(x); }
  static const T& get(const T& h) { return h; }
};
template <> struct __ftl_host_of<string> {
  using type = __ftl_hstr;
  static constexpr bool same = false;
  static void make(__ftl_hstr* at, const string& x) { ::new ((void*)at) __ftl_hstr(x); }
  static string get(const __ftl_hstr& h) { return h.get(); }
};
template <class T> struct __ftl_host_of<vector<T>> {
  using type = __ftl_hvec<T>;
  static constexpr bool same = false;
  static void make(type* at, const vector<T>& x) { ::new ((void*)at) type(x); }
  static vector<T> get(const type& h) { return h.get(); }
};
template <> struct __ftl_host_of<string_view> {
  using type = __ftl_hsv;
  static constexpr bool same = false;
  static void make(__ftl_hsv* at, const string_view& x) { at->n = x.size(), at->p = x.data(); }
  static string_view get(const __ftl_hsv& h) { return string_view(h.p, h.n); }
};

// A parameter: `type` as the system passes it, where a string or vector goes by address even by value; made from ftlc's
// for a call out, and back for a call in.
template <class P> struct __ftl_host_param {
  using T = remove_cvref_t<P>;
  using H = typename __ftl_host_of<T>::type;
  static constexpr bool same = __ftl_host_of<T>::same, view = is_same_v<H, __ftl_hsv> && !is_reference_v<P>;
  static constexpr bool back = is_reference_v<P> && !is_const_v<remove_reference_t<P>>;
  using type = conditional_t<same, P, conditional_t<view, H, H*>>;
};
template <class P, bool Same = __ftl_host_param<P>::same> struct __ftl_host_send {
  remove_reference_t<P>& x;
  P get() { return static_cast<P>(x); }
};
template <class P> struct __ftl_host_send<P, false> {
  using D = __ftl_host_param<P>;
  typename D::T& x;
  union { typename D::H h; };
  explicit __ftl_host_send(remove_reference_t<P>& a) : x(const_cast<typename D::T&>(a)) { __ftl_host_of<typename D::T>::make(&h, x); }
  ~__ftl_host_send() {
    if constexpr (D::back) x = __ftl_host_of<typename D::T>::get(h);
    h.~H();
  }
  using H = typename D::H;
  typename D::type get() {
    if constexpr (D::view) return h;
    else return &h;
  }
};
template <class P, bool Same = __ftl_host_param<P>::same> struct __ftl_host_receive {
  remove_reference_t<P>& x;
  P get() { return static_cast<P>(x); }
};
template <class P> struct __ftl_host_receive<P, false> {
  using D = __ftl_host_param<P>;
  typename D::H* h;
  typename D::T x;
  static typename D::H* at(typename D::type& a) {
    if constexpr (D::view) return &a;
    else return a;
  }
  explicit __ftl_host_receive(typename D::type& a) : h(at(a)), x(__ftl_host_of<typename D::T>::get(*h)) {}
  ~__ftl_host_receive() {
    if constexpr (D::back) {
      if constexpr (is_same_v<typename D::H, __ftl_hsv>) __ftl_host_of<typename D::T>::make(h, x);
      else h->assign(x);
    }
  }
  P get() { return static_cast<P>(x); }
};

// `call` is the library's function and `go` takes its place; or `call` is the program's and the library calls `go`.
template <int N, class R, class... A> struct __ftl_host_out {
  using D = __ftl_host_of<R>;
  static typename D::type call(typename __ftl_host_param<A>::type...);
  static R go(A... a) {
    if constexpr (is_void_v<R>) call(__ftl_host_send<A>(a).get()...);
    else if constexpr (D::same) return call(__ftl_host_send<A>(a).get()...);
    else {
      typename D::type r = call(__ftl_host_send<A>(a).get()...);
      return D::get(r);
    }
  }
};
template <int N, class R, class... A> struct __ftl_host_in {
  using D = __ftl_host_of<R>;
  static R call(A...);
  static typename D::type go(typename __ftl_host_param<A>::type... a) {
    if constexpr (is_void_v<R>) call(__ftl_host_receive<A>(a).get()...);
    else if constexpr (D::same) return call(__ftl_host_receive<A>(a).get()...);
    else if constexpr (is_same_v<typename D::type, __ftl_hsv>) {
      R r = call(__ftl_host_receive<A>(a).get()...);
      return __ftl_hsv{r.size(), r.data()};
    } else return typename D::type(call(__ftl_host_receive<A>(a).get()...));
  }
};
template <> struct __ftl_host_of<void> {
  using type = void;
  static constexpr bool same = true;
};
#endif
