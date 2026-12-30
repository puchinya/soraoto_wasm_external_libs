// The part of the C++ standard library that the libraries use. There is no system below them. Each standard header includes this.
#pragma once
#include <stddef.h>
#include <stdint.h>
#define M_PI 3.14159265358979323846

extern "C" {
void *malloc(size_t n);
void free(void *p);
void *memcpy(void *to, const void *from, size_t n);
void *memmove(void *to, const void *from, size_t n);
void *memset(void *to, int c, size_t n);
// The page has these.
#define FROM_PAGE(name) __attribute__((import_module("math"), import_name(#name))) double name
FROM_PAGE(sin)(double); FROM_PAGE(cos)(double); FROM_PAGE(exp)(double); FROM_PAGE(log)(double); FROM_PAGE(pow)(double, double);
#undef FROM_PAGE
}
inline void *operator new(size_t, void *at) noexcept { return at; }
void *operator new(size_t n);
void operator delete(void *p) noexcept;
void operator delete(void *p, size_t) noexcept;

namespace std {
using ::size_t; using ::ptrdiff_t; using ::memcpy; using ::sin; using ::cos; using ::exp; using ::log; using ::pow;

template<class T> struct remove_reference { using type = T; };
template<class T> struct remove_reference<T &> { using type = T; };
template<class T> struct remove_reference<T &&> { using type = T; };
template<class T> typename remove_reference<T>::type &&move(T &&x) { return static_cast<typename remove_reference<T>::type &&>(x); }
template<class T> T &&forward(typename remove_reference<T>::type &x) { return static_cast<T &&>(x); }
template<class T> T &&declval();
template<class A, class B> struct is_same { static constexpr bool value = false; };
template<class A> struct is_same<A, A> { static constexpr bool value = true; };
template<class T> struct is_void { static constexpr bool value = is_same<T, void>::value; };
template<bool, class A, class B> struct conditional { using type = A; };
template<class A, class B> struct conditional<false, A, B> { using type = B; };
template<bool, class T = void> struct enable_if {};
template<class T> struct enable_if<true, T> { using type = T; };

template<class T> const T &min(const T &a, const T &b) { return b < a ? b : a; }
template<class T> const T &max(const T &a, const T &b) { return a < b ? b : a; }
template<class T> void swap(T &a, T &b) { T c = move(a); a = move(b); b = move(c); }
template<class I> void reverse(I a, I b) { while (a < b && a < --b) swap(*a++, *b); }

inline float sqrt(float x) { return __builtin_sqrtf(x); }
inline double sqrt(double x) { return __builtin_sqrt(x); }
inline float floor(float x) { return __builtin_floorf(x); }
inline double floor(double x) { return __builtin_floor(x); }
inline float ceil(float x) { return __builtin_ceilf(x); }
inline double ceil(double x) { return __builtin_ceil(x); }
inline double round(double x) { double n = __builtin_trunc(x); return __builtin_fabs(x - n) >= 0.5 ? n + __builtin_copysign(1, x) : n; }
inline int abs(int x) { return x < 0 ? -x : x; }
inline float abs(float x) { return __builtin_fabsf(x); }
inline double abs(double x) { return __builtin_fabs(x); }

template<class T> struct numeric_limits;
template<> struct numeric_limits<size_t> { static constexpr size_t max() { return ~size_t(0); } };

template<class V> class complex {
  V re, im;
public:
  using value_type = V;
  constexpr complex(V re = 0, V im = 0) : re(re), im(im) {}
  template<class W> constexpr complex(const complex<W> &o) : re(V(o.real())), im(V(o.imag())) {}
  constexpr V real() const { return re; }
  constexpr V imag() const { return im; }
  void real(V v) { re = v; }
  void imag(V v) { im = v; }
  complex &operator+=(const complex &o) { re += o.re; im += o.im; return *this; }
  complex &operator-=(const complex &o) { re -= o.re; im -= o.im; return *this; }
  complex &operator*=(const complex &o) { return *this = *this * o; }
  complex &operator*=(V x) { re *= x; im *= x; return *this; }
  complex &operator/=(V x) { re /= x; im /= x; return *this; }
  friend complex operator+(const complex &a, const complex &b) { return {a.re + b.re, a.im + b.im}; }
  friend complex operator-(const complex &a, const complex &b) { return {a.re - b.re, a.im - b.im}; }
  friend complex operator-(const complex &a) { return {-a.re, -a.im}; }
  friend complex operator*(const complex &a, const complex &b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
  friend complex operator*(const complex &a, V x) { return {a.re * x, a.im * x}; }
  friend complex operator*(V x, const complex &a) { return a * x; }
  friend complex operator/(const complex &a, V x) { return {a.re / x, a.im / x}; }
};
template<class V> complex<V> conj(const complex<V> &x) { return {x.real(), -x.imag()}; }
template<class V> complex<V> polar(V size, V angle) { return {V(size * cos(double(angle))), V(size * sin(double(angle)))}; }

template<class T, size_t n> struct array {
  T all[n];
  T &operator[](size_t i) { return all[i]; }
  const T &operator[](size_t i) const { return all[i]; }
};

template<class T> class vector {
  T *all = nullptr;
  size_t count = 0, room = 0;
  void grow(size_t n) {
    if (n <= room) return;
    T *next = static_cast<T *>(operator new(n * sizeof(T)));
    for (size_t i = 0; i < count; i++) { new (next + i) T(std::move(all[i])); all[i].~T(); }
    operator delete(all);
    all = next; room = n;
  }
public:
  vector() {}
  vector(size_t n) { resize(n); }
  vector(const vector &o) { *this = o; }
  vector(vector &&o) { swap(o); }
  ~vector() { resize(0); operator delete(all); }
  vector &operator=(const vector &o) { if (this != &o) { resize(0); grow(o.count); for (; count < o.count; count++) new (all + count) T(o.all[count]); } return *this; }
  vector &operator=(vector &&o) { swap(o); return *this; }
  void swap(vector &o) { std::swap(all, o.all); std::swap(count, o.count); std::swap(room, o.room); }
  void reserve(size_t n) { grow(n); }
  void resize(size_t n) { while (count > n) all[--count].~T(); if (n > room) grow(room && n < 2 * room ? 2 * room : n); for (; count < n; count++) new (all + count) T(); }
  void assign(size_t n, const T &x) { T y = x; resize(0); grow(n); for (; count < n; count++) new (all + count) T(y); }
  template<class I> typename enable_if<!is_same<I, int>::value && !is_same<I, size_t>::value>::type assign(I from, I to) { resize(0); grow(to - from); for (; from != to; ++from) new (all + count++) T(*from); }
  template<class... A> void emplace_back(A &&...a) { if (count == room) grow(room ? 2 * room : 8); new (all + count++) T(forward<A>(a)...); }
  void push_back(const T &x) { T y = x; emplace_back(std::move(y)); }
  size_t size() const { return count; }
  bool empty() const { return !count; }
  T *data() { return all; }
  const T *data() const { return all; }
  T *begin() { return all; }
  T *end() { return all + count; }
  const T *begin() const { return all; }
  const T *end() const { return all + count; }
  T &back() { return all[count - 1]; }
  T &operator[](size_t i) { return all[i]; }
  const T &operator[](size_t i) const { return all[i]; }
};

template<class> class function;
/** Holds only functions that capture nothing. */
template<class R, class... A> class function<R(A...)> {
  R (*call)(A...) = nullptr;
public:
  function(decltype(nullptr) = nullptr) {}
  function(R (*f)(A...)) : call(f) {}
  explicit operator bool() const { return call; }
  R operator()(A... a) const { return call(a...); }
};

// The same numbers on every machine: the minimal standard generator.
struct random_device { unsigned operator()() { return 1; } };
class default_random_engine {
  uint32_t x;
public:
  default_random_engine(uint32_t seed) : x(seed % 2147483647u ? seed % 2147483647u : 1) {}
  uint32_t operator()() { return x = uint32_t(uint64_t(x) * 48271u % 2147483647u); }
};
template<class V> class uniform_real_distribution {
  V a, b;
public:
  uniform_real_distribution(V a, V b) : a(a), b(b) {}
  template<class E> V operator()(E &e) { return a + (b - a) * V(double(e() - 1) / 2147483646.0); }
};
}
