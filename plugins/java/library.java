//// java/lang/Object
package java.lang;
public class Object {
    public Object() {}
    public final native Class<?> getClass();
    public native int hashCode();
    public boolean equals(Object o) { return this == o; }
    protected native Object clone() throws CloneNotSupportedException;
    public String toString() { return getClass().getName() + "@" + Integer.toHexString(hashCode()); }
    public final native void notify();
    public final native void notifyAll();
    private native boolean wait0(long ns);
    public final void wait() throws InterruptedException { if (!wait0(-1)) throw new InterruptedException(); }
    public final void wait(long ms) throws InterruptedException { if (!wait0(ms == 0 ? -1 : ms * 1000000)) throw new InterruptedException(); }
    public final void wait(long ms, int ns) throws InterruptedException { wait(ns > 0 ? ms + 1 : ms); }
}
//// java/lang/String
package java.lang;
import java.util.*;
import java.util.function.*;
import java.util.stream.*;
public final class String implements java.io.Serializable, Comparable<String>, CharSequence {
    private final char[] value;
    private int hash;
    public static final Comparator<String> CASE_INSENSITIVE_ORDER = (a, b) -> a.compareToIgnoreCase(b);
    private static HashMap<String, String> interned;
    public String() { value = new char[0]; }
    public String(String s) { value = s.value; }
    public String(char[] c) { value = c.clone(); }
    public String(char[] c, int off, int n) {
        if (off < 0 || n < 0 || off > c.length - n) throw new StringIndexOutOfBoundsException("offset " + off + ", count " + n + ", length " + c.length);
        value = new char[n];
        copy(c, off, value, 0, n);
    }
    public String(int[] cps, int off, int n) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < n; i++) b.appendCodePoint(cps[off + i]);
        value = b.toString().value;
    }
    public String(byte[] b) { value = decode(b, 0, b.length); }
    public String(byte[] b, int off, int n) { value = decode(b, off, n); }
    public String(byte[] b, java.nio.charset.Charset cs) { this(b, 0, b.length, cs); }
    public String(byte[] b, int hi, int off, int n) { this(b, off, n, java.nio.charset.StandardCharsets.ISO_8859_1); }
    public String(byte[] b, String cs) { this(b, java.nio.charset.Charset.forName(cs)); }
    public String(byte[] b, int off, int n, String cs) { this(b, off, n, java.nio.charset.Charset.forName(cs)); }
    public String(byte[] b, int off, int n, java.nio.charset.Charset cs) { value = cs.isUtf8() ? decode(b, off, n) : cs.decode(b, off, n); }
    public String(StringBuilder b) { value = b.toString().value; }
    public String(StringBuffer b) { value = b.toString().value; }
    String(char[] v, boolean shared) { value = v; }
    private static native char[] decode(byte[] b, int off, int n);
    private native byte[] utf8();
    private static native boolean same(String a, String b);
    static native void copy(char[] a, int i, char[] b, int j, int n);
    public int length() { return value.length; }
    public boolean isEmpty() { return value.length == 0; }
    public char charAt(int i) {
        if (i < 0 || i >= value.length) throw new StringIndexOutOfBoundsException("Index " + i + " out of bounds for length " + value.length);
        return value[i];
    }
    public int codePointAt(int i) {
        char c = charAt(i);
        if (Character.isHighSurrogate(c) && i + 1 < value.length && Character.isLowSurrogate(value[i + 1])) return Character.toCodePoint(c, value[i + 1]);
        return c;
    }
    public int codePointCount(int a, int b) { int n = 0; for (int i = a; i < b; n++) i += Character.charCount(codePointAt(i)); return n; }
    public int hashCode() {
        int h = hash;
        if (h == 0) { char[] v = value; for (int i = 0; i < v.length; i++) h = 31 * h + v[i]; hash = h; }
        return h;
    }
    public boolean equals(Object o) { return this == o || o instanceof String s && same(this, s); }
    public boolean equalsIgnoreCase(String s) { return s != null && s.length() == length() && compareToIgnoreCase(s) == 0; }
    public boolean contentEquals(CharSequence s) { return equals(s.toString()); }
    public int compareTo(String s) {
        char[] a = value, b = s.value;
        int n = Math.min(a.length, b.length);
        for (int i = 0; i < n; i++) if (a[i] != b[i]) return a[i] - b[i];
        return a.length - b.length;
    }
    public int compareToIgnoreCase(String s) {
        int n = Math.min(length(), s.length());
        for (int i = 0; i < n; i++) {
            char a = value[i], b = s.value[i];
            if (a != b) { a = Character.toLowerCase(Character.toUpperCase(a)); b = Character.toLowerCase(Character.toUpperCase(b)); if (a != b) return a - b; }
        }
        return length() - s.length();
    }
    public String substring(int b) { return substring(b, value.length); }
    public String substring(int b, int e) {
        if (b < 0 || b > e || e > value.length) throw new StringIndexOutOfBoundsException("begin " + b + ", end " + e + ", length " + value.length);
        if (b == 0 && e == value.length) return this;
        char[] v = new char[e - b];
        copy(value, b, v, 0, e - b);
        return new String(v, true);
    }
    public CharSequence subSequence(int b, int e) { return substring(b, e); }
    public int indexOf(int c) { return indexOf(c, 0); }
    public int indexOf(int c, int from) { for (int i = Math.max(from, 0); i < value.length; i++) if (value[i] == c || c > 0xffff && codePointAt(i) == c) return i; return -1; }
    public int lastIndexOf(int c) { return lastIndexOf(c, value.length - 1); }
    public int lastIndexOf(int c, int from) { for (int i = Math.min(from, value.length - 1); i >= 0; i--) if (value[i] == c) return i; return -1; }
    public int indexOf(String s) { return indexOf(s, 0); }
    public int indexOf(String s, int from) {
        for (int i = Math.max(from, 0); i <= value.length - s.value.length; i++) if (startsWith(s, i)) return i;
        return -1;
    }
    public int lastIndexOf(String s) { return lastIndexOf(s, value.length); }
    public int lastIndexOf(String s, int from) { for (int i = Math.min(from, value.length - s.value.length); i >= 0; i--) if (startsWith(s, i)) return i; return -1; }
    public boolean contains(CharSequence s) { return indexOf(s.toString()) >= 0; }
    public boolean startsWith(String s) { return startsWith(s, 0); }
    public boolean startsWith(String s, int at) {
        char[] b = s.value;
        if (at < 0 || at > value.length - b.length) return false;
        for (int i = 0; i < b.length; i++) if (value[at + i] != b[i]) return false;
        return true;
    }
    public boolean endsWith(String s) { return startsWith(s, value.length - s.value.length); }
    public boolean regionMatches(int a, String s, int b, int n) { return regionMatches(false, a, s, b, n); }
    public boolean regionMatches(boolean ic, int a, String s, int b, int n) {
        if (a < 0 || b < 0 || a > length() - n || b > s.length() - n) return false;
        return n <= 0 || (ic ? substring(a, a + n).equalsIgnoreCase(s.substring(b, b + n)) : startsWith(s.substring(b, b + n), a));
    }
    public String concat(String s) { return this + Objects.requireNonNull(s); }
    public String replace(char a, char b) { char[] v = value.clone(); for (int i = 0; i < v.length; i++) if (v[i] == a) v[i] = b; return new String(v, true); }
    public String replace(CharSequence a, CharSequence b) {
        String x = a.toString(), y = b.toString();
        int at = indexOf(x), from = 0;
        if (at < 0) return this;
        StringBuilder s = new StringBuilder();
        while (at >= 0) {
            s.append(this, from, at).append(y);
            from = at + x.length();
            if (x.isEmpty()) { if (at >= length()) break; s.append(value[at]); from = at + 1; at = from; } else at = indexOf(x, from);
        }
        if (from < length()) s.append(this, from, length());
        return s.toString();
    }
    public String replaceAll(String re, String by) { return java.util.regex.Pattern.compile(re).matcher(this).replaceAll(by); }
    public String replaceFirst(String re, String by) { return java.util.regex.Pattern.compile(re).matcher(this).replaceFirst(by); }
    public boolean matches(String re) { return java.util.regex.Pattern.matches(re, this); }
    public String[] split(String re) { return split(re, 0); }
    public String[] split(String re, int limit) {
        char c = 0;
        if (re.length() == 1 && ".$|()[{^?*+\\".indexOf(re.charAt(0)) < 0) c = re.charAt(0);
        else if (re.length() == 2 && re.charAt(0) == '\\' && !Character.isLetterOrDigit(re.charAt(1))) c = re.charAt(1);
        else return java.util.regex.Pattern.compile(re).split(this, limit);
        ArrayList<String> l = new ArrayList<>();
        int from = 0, at;
        while ((at = indexOf(c, from)) >= 0 && (limit <= 0 || l.size() < limit - 1)) { l.add(substring(from, at)); from = at + 1; }
        if (from == 0) return new String[] {this};
        l.add(substring(from));
        int n = l.size();
        if (limit == 0) while (n > 0 && l.get(n - 1).isEmpty()) n--;
        String[] r = new String[n];
        for (int i = 0; i < n; i++) r[i] = l.get(i);
        return r;
    }
    public static String join(CharSequence d, CharSequence... p) { StringBuilder b = new StringBuilder(); for (int i = 0; i < p.length; i++) { if (i > 0) b.append(d); b.append(p[i]); } return b.toString(); }
    public static String join(CharSequence d, Iterable<? extends CharSequence> p) { StringBuilder b = new StringBuilder(); boolean f = true; for (CharSequence s : p) { if (!f) b.append(d); f = false; b.append(s); } return b.toString(); }
    public String toLowerCase() { char[] v = new char[value.length]; for (int i = 0; i < v.length; i++) v[i] = Character.toLowerCase(value[i]); return new String(v, true); }
    public String toUpperCase() {
        char[] v = new char[value.length];
        for (int i = 0; i < v.length; i++) { if (value[i] == 0xdf) return replace("\u00df", "SS").toUpperCase(); v[i] = Character.toUpperCase(value[i]); }
        return new String(v, true);
    }
    public String toLowerCase(Locale l) { return toLowerCase(); }
    public String toUpperCase(Locale l) { return toUpperCase(); }
    public String trim() { int a = 0, b = value.length; while (a < b && value[a] <= ' ') a++; while (a < b && value[b - 1] <= ' ') b--; return substring(a, b); }
    public String strip() { return stripLeading().stripTrailing(); }
    public String stripLeading() { int a = 0; while (a < value.length && Character.isWhitespace(value[a])) a++; return substring(a); }
    public String stripTrailing() { int b = value.length; while (b > 0 && Character.isWhitespace(value[b - 1])) b--; return substring(0, b); }
    public boolean isBlank() { for (char c : value) if (!Character.isWhitespace(c)) return false; return true; }
    public Stream<String> lines() {
        ArrayList<String> l = new ArrayList<>();
        int from = 0;
        for (int i = 0; i < value.length; i++)
            if (value[i] == '\n' || value[i] == '\r') { l.add(substring(from, i)); if (value[i] == '\r' && i + 1 < value.length && value[i + 1] == '\n') i++; from = i + 1; }
        if (from < value.length) l.add(substring(from));
        return l.stream();
    }
    public String indent(int n) { return lines().map(s -> n > 0 ? " ".repeat(n) + s : s).collect(Collectors.joining("\n", "", "\n")); }
    public String repeat(int n) {
        if (n < 0) throw new IllegalArgumentException("count is negative: " + n);
        char[] v = new char[Math.multiplyExact(n, value.length)];
        for (int i = 0; i < n; i++) copy(value, 0, v, i * value.length, value.length);
        return new String(v, true);
    }
    public IntStream chars() { return IntStream.range(0, value.length).map(i -> value[i]); }
    public IntStream codePoints() {
        int[] r = new int[codePointCount(0, value.length)];
        for (int i = 0, k = 0; i < value.length; k++) { r[k] = codePointAt(i); i += Character.charCount(r[k]); }
        return Arrays.stream(r);
    }
    public char[] toCharArray() { return value.clone(); }
    public void getChars(int b, int e, char[] d, int at) { System.arraycopy(value, b, d, at, e - b); }
    public byte[] getBytes() { return utf8(); }
    public byte[] getBytes(String c) { return getBytes(java.nio.charset.Charset.forName(c)); }
    public byte[] getBytes(java.nio.charset.Charset c) { return c.isUtf8() ? utf8() : c.encode(value); }
    public String toString() { return this; }
    public String intern() { if (interned == null) interned = new HashMap<>(); String s = interned.putIfAbsent(this, this); return s == null ? this : s; }
    public <R> R transform(Function<? super String, ? extends R> f) { return f.apply(this); }
    public static String format(String f, Object... a) { return Format.format(f, a); }
    public static String format(Locale l, String f, Object... a) { return Format.format(f, a); }
    public String formatted(Object... a) { return Format.format(this, a); }
    public static String valueOf(Object o) { return o == null ? "null" : o.toString(); }
    public static String valueOf(char[] c) { return new String(c); }
    public static String valueOf(char[] c, int off, int n) { return new String(c, off, n); }
    public static String copyValueOf(char[] c) { return new String(c); }
    public static String valueOf(boolean b) { return b ? "true" : "false"; }
    public static String valueOf(char c) { char[] v = {c}; return new String(v, true); }
    public static String valueOf(int i) { return Integer.toString(i); }
    public static String valueOf(long i) { return Long.toString(i); }
    public static String valueOf(float i) { return Float.toString(i); }
    public static String valueOf(double i) { return Double.toString(i); }
}
//// java/lang/Format
package java.lang;
final class Format {
    static String format(String f, Object[] a) {
        StringBuilder o = new StringBuilder();
        int next = 0, last = -1;
        for (int i = 0; i < f.length(); ) {
            char c = f.charAt(i++);
            if (c != '%') { o.append(c); continue; }
            int b = i, n = 0;
            while (i < f.length() && Character.isDigit(f.charAt(i))) n = n * 10 + f.charAt(i++) - '0';
            int index = -1;
            if (i > b && i < f.length() && f.charAt(i) == '$') { index = n - 1; i++; } else i = b;
            boolean left = false, plus = false, space = false, zero = false, group = false, paren = false, alt = false;
            for (; i < f.length(); i++) {
                char g = f.charAt(i);
                if (g == '-') left = true; else if (g == '+') plus = true; else if (g == ' ') space = true; else if (g == '0') zero = true;
                else if (g == ',') group = true; else if (g == '(') paren = true; else if (g == '#') alt = true;
                else if (g == '<') index = last;
                else break;
            }
            int width = 0, prec = -1;
            while (i < f.length() && Character.isDigit(f.charAt(i))) width = width * 10 + f.charAt(i++) - '0';
            if (i < f.length() && f.charAt(i) == '.') { i++; prec = 0; while (i < f.length() && Character.isDigit(f.charAt(i))) prec = prec * 10 + f.charAt(i++) - '0'; }
            if (i >= f.length()) throw new java.util.UnknownFormatConversionException("%");
            char k = f.charAt(i++);
            if (k == 'n') { o.append('\n'); continue; }
            String s;
            if (k == '%') s = "%";
            else {
                if ("bBhHsScCdoxXeEfgGaA".indexOf(k) < 0) throw new java.util.UnknownFormatConversionException(String.valueOf(k));
                if (index < 0) index = next++;
                if (index >= a.length) throw new java.util.MissingFormatArgumentException("%" + f.substring(b, i));
                last = index;
                Object v = a[index];
                boolean number = false;
                switch (k) {
                    case 'b', 'B' -> s = v == null ? "false" : v instanceof Boolean q ? q.toString() : "true";
                    case 'h', 'H' -> s = v == null ? "null" : Integer.toHexString(v.hashCode());
                    case 's', 'S' -> s = String.valueOf(v);
                    case 'c', 'C' -> s = v == null ? "null" : v instanceof Integer q ? Character.toString(q) : v instanceof Character ? v.toString() : bad(k, v);
                    case 'd' -> { s = v == null ? "null" : v instanceof Integer || v instanceof Long || v instanceof Short || v instanceof Byte || v.getClass().getName().equals("java.math.BigInteger") ? v.toString() : bad(k, v); number = v != null; }
                    case 'x', 'X', 'o' -> {
                        int r = k == 'o' ? 8 : 16;
                        if (v instanceof Integer q) s = Integer.toUnsignedString(q, r);
                        else if (v instanceof Long q) s = Long.toUnsignedString(q, r);
                        else if (v instanceof Short q) s = Integer.toUnsignedString(q & 0xffff, r);
                        else if (v instanceof Byte q) s = Integer.toUnsignedString(q & 0xff, r);
                        else s = v == null ? "null" : bad(k, v);
                        if (alt) s = (r == 8 ? "0" : "0x") + s;
                        if (zero) s = "0".repeat(Math.max(0, width - s.length())) + s;
                    }
                    default -> {
                        if (v == null) { s = "null"; break; }
                        if (!(v instanceof Number)) bad(k, v);
                        double d = v instanceof Float q ? Double.parseDouble(q.toString()) : ((Number) v).doubleValue();
                        if (Double.isNaN(d) || Double.isInfinite(d)) { s = Double.isNaN(d) ? "NaN" : d < 0 ? "-Infinity" : plus ? "+Infinity" : "Infinity"; zero = false; break; }
                        int p = prec < 0 ? 6 : prec;
                        if (k == 'g' || k == 'G') {
                            p = p == 0 ? 1 : p;
                            double q = Math.abs(d);
                            s = q != 0 && (q < 1e-4 || q >= Math.pow(10, p)) ? Double.fixed(d, p - 1, true) : Double.fixed(d, q == 0 ? p - 1 : Math.max(0, p - 1 - (int) Math.floor(Math.log10(q))), false);
                        } else s = Double.fixed(d, p, k == 'e' || k == 'E');
                        if (d < 0 || 1 / d < 0) s = "-" + s;
                        prec = -1;
                        number = true;
                    }
                }
                if (number) {
                    boolean neg = s.startsWith("-");
                    if (neg) s = s.substring(1);
                    if (group) {
                        int dot = s.indexOf('.'), e = dot < 0 ? s.length() : dot;
                        StringBuilder g = new StringBuilder();
                        for (int j = 0; j < e; j++) { if (j > 0 && (e - j) % 3 == 0) g.append(','); g.append(s.charAt(j)); }
                        s = g.append(s, e, s.length()).toString();
                    }
                    String sign = neg ? paren ? "(" : "-" : plus ? "+" : space ? " " : "";
                    if (zero) s = "0".repeat(Math.max(0, width - s.length() - sign.length() - (neg && paren ? 1 : 0))) + s;
                    s = sign + s + (neg && paren ? ")" : "");
                } else if (prec >= 0 && s.length() > prec) s = s.substring(0, prec);
                if (Character.isUpperCase(k)) s = s.toUpperCase();
            }
            String pad = " ".repeat(Math.max(0, width - s.length()));
            if (left) o.append(s).append(pad); else o.append(pad).append(s);
        }
        return o.toString();
    }
    static String bad(char k, Object v) { throw new IllegalArgumentException(k + " != " + v.getClass().getName()); }
}
//// java/lang/StringBuilder
package java.lang;
public final class StringBuilder implements java.io.Serializable, Comparable<StringBuilder>, CharSequence, Appendable {
    private char[] value;
    private int count;
    public StringBuilder() { value = new char[16]; }
    public StringBuilder(int n) { value = new char[n]; }
    public StringBuilder(String s) { value = new char[s.length() + 16]; append(s); }
    public StringBuilder(CharSequence s) { this(s.toString()); }
    public int length() { return count; }
    public int capacity() { return value.length; }
    public void ensureCapacity(int n) { room(n - count); }
    public void trimToSize() {}
    public boolean isEmpty() { return count == 0; }
    private void room(int n) {
        if (count + n < 0) throw new OutOfMemoryError("Required length exceeds implementation limit");
        if (count + n > value.length) { char[] v = new char[Math.max(count + n, value.length * 2 + 2)]; String.copy(value, 0, v, 0, count); value = v; }
    }
    private void check(int i) { if (i < 0 || i >= count) throw new StringIndexOutOfBoundsException("index " + i + ",length " + count); }
    private void range(int a, int b) { if (a < 0 || a > b || b > count) throw new StringIndexOutOfBoundsException("start " + a + ", end " + b + ", length " + count); }
    public char charAt(int i) { check(i); return value[i]; }
    public int codePointAt(int i) { return toString().codePointAt(i); }
    public StringBuilder append(String s) {
        if (s == null) s = "null";
        int n = s.length();
        room(n);
        s.getChars(0, n, value, count);
        count += n;
        return this;
    }
    public StringBuilder append(Object o) { return append(String.valueOf(o)); }
    public StringBuilder append(CharSequence s) { return append(String.valueOf(s)); }
    public StringBuilder append(CharSequence s, int a, int b) { return append(s == null ? "null".substring(a, b) : s.subSequence(a, b).toString()); }
    public StringBuilder append(char[] c) { return append(c, 0, c.length); }
    public StringBuilder append(char[] c, int off, int n) { room(n); System.arraycopy(c, off, value, count, n); count += n; return this; }
    public StringBuilder append(char c) { if (count == value.length) room(1); value[count++] = c; return this; }
    public StringBuilder append(boolean b) { return append(b ? "true" : "false"); }
    public StringBuilder append(int i) { return append(Integer.toString(i)); }
    public StringBuilder append(long i) { return append(Long.toString(i)); }
    public StringBuilder append(float i) { return append(Float.toString(i)); }
    public StringBuilder append(double i) { return append(Double.toString(i)); }
    public StringBuilder appendCodePoint(int c) { if (c < 0x10000) return append((char) c); return append(Character.highSurrogate(c)).append(Character.lowSurrogate(c)); }
    public StringBuilder repeat(CharSequence s, int n) { for (int i = 0; i < n; i++) append(s); return this; }
    public StringBuilder repeat(int c, int n) { for (int i = 0; i < n; i++) appendCodePoint(c); return this; }
    public StringBuilder insert(int at, String s) {
        if (at < 0 || at > count) throw new StringIndexOutOfBoundsException("offset " + at + ", length " + count);
        if (s == null) s = "null";
        int n = s.length();
        room(n);
        String.copy(value, at, value, at + n, count - at);
        s.getChars(0, n, value, at);
        count += n;
        return this;
    }
    public StringBuilder insert(int at, Object s) { return insert(at, String.valueOf(s)); }
    public StringBuilder insert(int at, CharSequence s) { return insert(at, String.valueOf(s)); }
    public StringBuilder insert(int at, char s) { return insert(at, String.valueOf(s)); }
    public StringBuilder insert(int at, int s) { return insert(at, String.valueOf(s)); }
    public StringBuilder insert(int at, long s) { return insert(at, String.valueOf(s)); }
    public StringBuilder insert(int at, boolean s) { return insert(at, String.valueOf(s)); }
    public StringBuilder insert(int at, double s) { return insert(at, String.valueOf(s)); }
    public StringBuilder insert(int at, char[] s) { return insert(at, String.valueOf(s)); }
    public StringBuilder delete(int a, int b) { if (b > count) b = count; range(a, b); String.copy(value, b, value, a, count - b); count -= b - a; return this; }
    public StringBuilder deleteCharAt(int i) { check(i); return delete(i, i + 1); }
    public StringBuilder replace(int a, int b, String s) { if (b > count) b = count; delete(a, b); return insert(a, s); }
    public StringBuilder reverse() {
        boolean pairs = false;
        for (int i = 0, j = count - 1; i < j; i++, j--) { char c = value[i]; value[i] = value[j]; value[j] = c; }
        for (int i = 0; i + 1 < count; i++) if (Character.isLowSurrogate(value[i]) && Character.isHighSurrogate(value[i + 1])) { char c = value[i]; value[i] = value[i + 1]; value[i + 1] = c; i++; }
        return this;
    }
    public void setCharAt(int i, char c) { check(i); value[i] = c; }
    public void setLength(int n) {
        if (n < 0) throw new StringIndexOutOfBoundsException(n);
        if (n > count) { room(n - count); for (int i = count; i < n; i++) value[i] = 0; }
        count = n;
    }
    public int indexOf(String s) { return toString().indexOf(s); }
    public int indexOf(String s, int from) { return toString().indexOf(s, from); }
    public int lastIndexOf(String s) { return toString().lastIndexOf(s); }
    public int lastIndexOf(String s, int from) { return toString().lastIndexOf(s, from); }
    public String substring(int a) { return substring(a, count); }
    public String substring(int a, int b) { range(a, b); return new String(value, a, b - a); }
    public CharSequence subSequence(int a, int b) { return substring(a, b); }
    public void getChars(int b, int e, char[] d, int at) { range(b, e); System.arraycopy(value, b, d, at, e - b); }
    public java.util.stream.IntStream chars() { return toString().chars(); }
    public int compareTo(StringBuilder o) { return toString().compareTo(o.toString()); }
    public String toString() { return new String(value, 0, count); }
}
//// java/lang/StringBuffer
package java.lang;
public final class StringBuffer implements java.io.Serializable, Comparable<StringBuffer>, CharSequence, Appendable {
    private char[] value;
    private int count;
    public StringBuffer() { value = new char[16]; }
    public StringBuffer(int n) { value = new char[n]; }
    public StringBuffer(String s) { value = new char[s.length() + 16]; append(s); }
    public StringBuffer(CharSequence s) { this(s.toString()); }
    public int length() { return count; }
    public int capacity() { return value.length; }
    public void ensureCapacity(int n) { room(n - count); }
    public void trimToSize() {}
    public boolean isEmpty() { return count == 0; }
    private void room(int n) {
        if (count + n < 0) throw new OutOfMemoryError("Required length exceeds implementation limit");
        if (count + n > value.length) { char[] v = new char[Math.max(count + n, value.length * 2 + 2)]; String.copy(value, 0, v, 0, count); value = v; }
    }
    private void check(int i) { if (i < 0 || i >= count) throw new StringIndexOutOfBoundsException("index " + i + ",length " + count); }
    private void range(int a, int b) { if (a < 0 || a > b || b > count) throw new StringIndexOutOfBoundsException("start " + a + ", end " + b + ", length " + count); }
    public char charAt(int i) { check(i); return value[i]; }
    public int codePointAt(int i) { return toString().codePointAt(i); }
    public StringBuffer append(String s) {
        if (s == null) s = "null";
        int n = s.length();
        room(n);
        s.getChars(0, n, value, count);
        count += n;
        return this;
    }
    public StringBuffer append(Object o) { return append(String.valueOf(o)); }
    public StringBuffer append(CharSequence s) { return append(String.valueOf(s)); }
    public StringBuffer append(CharSequence s, int a, int b) { return append(s == null ? "null".substring(a, b) : s.subSequence(a, b).toString()); }
    public StringBuffer append(char[] c) { return append(c, 0, c.length); }
    public StringBuffer append(char[] c, int off, int n) { room(n); System.arraycopy(c, off, value, count, n); count += n; return this; }
    public StringBuffer append(char c) { if (count == value.length) room(1); value[count++] = c; return this; }
    public StringBuffer append(boolean b) { return append(b ? "true" : "false"); }
    public StringBuffer append(int i) { return append(Integer.toString(i)); }
    public StringBuffer append(long i) { return append(Long.toString(i)); }
    public StringBuffer append(float i) { return append(Float.toString(i)); }
    public StringBuffer append(double i) { return append(Double.toString(i)); }
    public StringBuffer appendCodePoint(int c) { if (c < 0x10000) return append((char) c); return append(Character.highSurrogate(c)).append(Character.lowSurrogate(c)); }
    public StringBuffer repeat(CharSequence s, int n) { for (int i = 0; i < n; i++) append(s); return this; }
    public StringBuffer repeat(int c, int n) { for (int i = 0; i < n; i++) appendCodePoint(c); return this; }
    public StringBuffer insert(int at, String s) {
        if (at < 0 || at > count) throw new StringIndexOutOfBoundsException("offset " + at + ", length " + count);
        if (s == null) s = "null";
        int n = s.length();
        room(n);
        String.copy(value, at, value, at + n, count - at);
        s.getChars(0, n, value, at);
        count += n;
        return this;
    }
    public StringBuffer insert(int at, Object s) { return insert(at, String.valueOf(s)); }
    public StringBuffer insert(int at, CharSequence s) { return insert(at, String.valueOf(s)); }
    public StringBuffer insert(int at, char s) { return insert(at, String.valueOf(s)); }
    public StringBuffer insert(int at, int s) { return insert(at, String.valueOf(s)); }
    public StringBuffer insert(int at, long s) { return insert(at, String.valueOf(s)); }
    public StringBuffer insert(int at, boolean s) { return insert(at, String.valueOf(s)); }
    public StringBuffer insert(int at, double s) { return insert(at, String.valueOf(s)); }
    public StringBuffer insert(int at, char[] s) { return insert(at, String.valueOf(s)); }
    public StringBuffer delete(int a, int b) { if (b > count) b = count; range(a, b); String.copy(value, b, value, a, count - b); count -= b - a; return this; }
    public StringBuffer deleteCharAt(int i) { check(i); return delete(i, i + 1); }
    public StringBuffer replace(int a, int b, String s) { if (b > count) b = count; delete(a, b); return insert(a, s); }
    public StringBuffer reverse() {
        boolean pairs = false;
        for (int i = 0, j = count - 1; i < j; i++, j--) { char c = value[i]; value[i] = value[j]; value[j] = c; }
        for (int i = 0; i + 1 < count; i++) if (Character.isLowSurrogate(value[i]) && Character.isHighSurrogate(value[i + 1])) { char c = value[i]; value[i] = value[i + 1]; value[i + 1] = c; i++; }
        return this;
    }
    public void setCharAt(int i, char c) { check(i); value[i] = c; }
    public void setLength(int n) {
        if (n < 0) throw new StringIndexOutOfBoundsException(n);
        if (n > count) { room(n - count); for (int i = count; i < n; i++) value[i] = 0; }
        count = n;
    }
    public int indexOf(String s) { return toString().indexOf(s); }
    public int indexOf(String s, int from) { return toString().indexOf(s, from); }
    public int lastIndexOf(String s) { return toString().lastIndexOf(s); }
    public int lastIndexOf(String s, int from) { return toString().lastIndexOf(s, from); }
    public String substring(int a) { return substring(a, count); }
    public String substring(int a, int b) { range(a, b); return new String(value, a, b - a); }
    public CharSequence subSequence(int a, int b) { return substring(a, b); }
    public void getChars(int b, int e, char[] d, int at) { range(b, e); System.arraycopy(value, b, d, at, e - b); }
    public java.util.stream.IntStream chars() { return toString().chars(); }
    public int compareTo(StringBuffer o) { return toString().compareTo(o.toString()); }
    public String toString() { return new String(value, 0, count); }
}
//// java/lang/Integer
package java.lang;
public final class Integer extends Number implements Comparable<Integer> {
    public static final int MIN_VALUE = 0x80000000, MAX_VALUE = 0x7fffffff;
    public static final int SIZE = 32, BYTES = 4;
    public static final Class<Integer> TYPE = (Class<Integer>) (Class) int.class;
    private final int value;
    private static final Integer[] small = new Integer[256];
    static { for (int i = 0; i < 256; i++) small[i] = new Integer(i - 128); }
    public Integer(int v) { value = v; }
    public static Integer valueOf(int v) { return v >= -128 && v < 128 ? small[(int) v + 128] : new Integer(v); }
    public static Integer valueOf(String s) { return valueOf(parseInt(s, 10)); }
    public static Integer valueOf(String s, int r) { return valueOf(parseInt(s, r)); }
    public static int parseInt(String s) { return parseInt(s, 10); }
    public static int parseInt(CharSequence s, int a, int b, int r) { return parseInt(s.subSequence(a, b).toString(), r); }
    public static int parseInt(String s, int r) {
        if (s == null) throw new NumberFormatException("Cannot parse null string: null");
        int i = 0, n = s.length();
        boolean neg = false;
        if (n > 0 && (s.charAt(0) == '-' || s.charAt(0) == '+')) { neg = s.charAt(0) == '-'; i = 1; }
        if (i == n) throw NumberFormatException.forInputString(s, r);
        int v = 0, limit = neg ? MIN_VALUE : -MAX_VALUE;
        for (; i < n; i++) {
            int d = Character.digit(s.charAt(i), r);
            if (d < 0 || v < limit / r) throw NumberFormatException.forInputString(s, r);
            v *= r;
            if (v < limit + d) throw NumberFormatException.forInputString(s, r);
            v -= d;
        }
        return neg ? v : -v;
    }
    public static int parseUnsignedInt(String s, int r) { int v = 0; for (int i = 0; i < s.length(); i++) { int d = Character.digit(s.charAt(i), r); if (d < 0) throw NumberFormatException.forInputString(s, r); v = v * r + d; } return v; }
    public static int parseUnsignedInt(String s) { return parseUnsignedInt(s, 10); }
    public static Integer decode(String s) {
        int i = 0, r = 10;
        boolean neg = s.startsWith("-");
        if (neg || s.startsWith("+")) i = 1;
        if (s.startsWith("0x", i) || s.startsWith("0X", i)) { i += 2; r = 16; } else if (s.startsWith("#", i)) { i++; r = 16; } else if (s.startsWith("0", i) && s.length() > i + 1) { i++; r = 8; }
        return valueOf((neg ? "-" : "") + s.substring(i), r);
    }
    public static native String toString(int v);
    public static String toString(int v, int r) {
        if (r == 10 || r < 2 || r > 36) return toString(v);
        char[] b = new char[65];
        int at = 65;
        boolean neg = v < 0;
        if (!neg) v = -v;
        while (v <= -r) { b[--at] = Character.forDigit((int) -(v % r), r); v /= r; }
        b[--at] = Character.forDigit((int) -v, r);
        if (neg) b[--at] = '-';
        return new String(b, at, 65 - at);
    }
    public static String toUnsignedString(int v, int r) {
        if (v == 0) return "0";
        char[] b = new char[64];
        int at = 64;
        for (; v != 0; v = divideUnsigned(v, r)) b[--at] = Character.forDigit((int) remainderUnsigned(v, r), r);
        return new String(b, at, 64 - at);
    }
    public static String toUnsignedString(int v) { return toUnsignedString(v, 10); }
    public static String toHexString(int v) { return toUnsignedString(v, 16); }
    public static String toOctalString(int v) { return toUnsignedString(v, 8); }
    public static String toBinaryString(int v) { return toUnsignedString(v, 2); }
    public static int divideUnsigned(int a, int b) {
        return (int) ((a & 0xffffffffL) / (b & 0xffffffffL));
    }
    public static int remainderUnsigned(int a, int b) { return a - divideUnsigned(a, b) * b; }
    public static int compare(int a, int b) { return a < b ? -1 : a == b ? 0 : 1; }
    public static int compareUnsigned(int a, int b) { return compare(a + MIN_VALUE, b + MIN_VALUE); }
    public static int signum(int v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
    public static int sum(int a, int b) { return a + b; }
    public static int max(int a, int b) { return a > b ? a : b; }
    public static int min(int a, int b) { return a < b ? a : b; }
    public static int bitCount(int i) { i = i - ((i >>> 1) & 0x55555555); i = (i & 0x33333333) + ((i >>> 2) & 0x33333333); i = (i + (i >>> 4)) & 0x0f0f0f0f; return i * 0x01010101 >>> 24; }
    public static int numberOfLeadingZeros(int i) {
        if (i <= 0) return i == 0 ? 32 : 0; int n = 31; if (i >= 1 << 16) { n -= 16; i >>>= 16; } if (i >= 1 << 8) { n -= 8; i >>>= 8; } if (i >= 1 << 4) { n -= 4; i >>>= 4; } if (i >= 1 << 2) { n -= 2; i >>>= 2; } return n - (i >>> 1);
    }
    public static int numberOfTrailingZeros(int i) { return i == 0 ? 32 : 31 - numberOfLeadingZeros(i & -i); }
    public static int highestOneBit(int i) { return i & (MIN_VALUE >>> numberOfLeadingZeros(i)); }
    public static int lowestOneBit(int i) { return i & -i; }
    public static int rotateLeft(int i, int n) { return (i << n) | (i >>> -n); }
    public static int rotateRight(int i, int n) { return (i >>> n) | (i << -n); }
    public static int reverse(int i) { int r = 0; for (int k = 0; k < 32; k++) { r = (r << 1) | (i & 1); i >>>= 1; } return r; }
    public static int reverseBytes(int i) { int r = 0; for (int k = 0; k < 4; k++) { r = (r << 8) | (i & 0xff); i >>>= 8; } return r; }
    public static int hashCode(int v) { return v; }
    public static long toUnsignedLong(int v) { return v & 0xffffffffL; }
    public static Integer getInteger(String s) { return getInteger(s, null); }
    public static Integer getInteger(String s, int d) { Integer i = getInteger(s, null); return i == null ? valueOf(d) : i; }
    public static Integer getInteger(String s, Integer d) { String v = System.getProperty(s); try { return v == null ? d : decode(v); } catch (NumberFormatException e) { return d; } }
    public int hashCode() { return hashCode(value); }
    public boolean equals(Object o) { return o instanceof Integer i && i.value == value; }
    public int compareTo(Integer o) { return compare(value, o.value); }
    public String toString() { return toString(value); }
    public byte byteValue() { return (byte) value; }
    public short shortValue() { return (short) value; }
    public int intValue() { return (int) value; }
    public long longValue() { return value; }
    public float floatValue() { return value; }
    public double doubleValue() { return value; }
}
//// java/lang/Long
package java.lang;
public final class Long extends Number implements Comparable<Long> {
    public static final long MIN_VALUE = 0x8000000000000000L, MAX_VALUE = 0x7fffffffffffffffL;
    public static final int SIZE = 64, BYTES = 8;
    public static final Class<Long> TYPE = (Class<Long>) (Class) long.class;
    private final long value;
    private static final Long[] small = new Long[256];
    static { for (int i = 0; i < 256; i++) small[i] = new Long(i - 128); }
    public Long(long v) { value = v; }
    public static Long valueOf(long v) { return v >= -128 && v < 128 ? small[(int) v + 128] : new Long(v); }
    public static Long valueOf(String s) { return valueOf(parseLong(s, 10)); }
    public static Long valueOf(String s, int r) { return valueOf(parseLong(s, r)); }
    public static long parseLong(String s) { return parseLong(s, 10); }
    public static long parseLong(String s, int r) {
        if (s == null) throw new NumberFormatException("Cannot parse null string: null");
        int i = 0, n = s.length();
        boolean neg = false;
        if (n > 0 && (s.charAt(0) == '-' || s.charAt(0) == '+')) { neg = s.charAt(0) == '-'; i = 1; }
        if (i == n) throw NumberFormatException.forInputString(s, r);
        long v = 0, limit = neg ? MIN_VALUE : -MAX_VALUE;
        for (; i < n; i++) {
            int d = Character.digit(s.charAt(i), r);
            if (d < 0 || v < limit / r) throw NumberFormatException.forInputString(s, r);
            v *= r;
            if (v < limit + d) throw NumberFormatException.forInputString(s, r);
            v -= d;
        }
        return neg ? v : -v;
    }
    public static long parseUnsignedLong(String s, int r) { long v = 0; for (int i = 0; i < s.length(); i++) { int d = Character.digit(s.charAt(i), r); if (d < 0) throw NumberFormatException.forInputString(s, r); v = v * r + d; } return v; }
    public static long parseUnsignedLong(String s) { return parseUnsignedLong(s, 10); }
    public static Long decode(String s) {
        int i = 0, r = 10;
        boolean neg = s.startsWith("-");
        if (neg || s.startsWith("+")) i = 1;
        if (s.startsWith("0x", i) || s.startsWith("0X", i)) { i += 2; r = 16; } else if (s.startsWith("#", i)) { i++; r = 16; } else if (s.startsWith("0", i) && s.length() > i + 1) { i++; r = 8; }
        return valueOf((neg ? "-" : "") + s.substring(i), r);
    }
    public static native String toString(long v);
    public static String toString(long v, int r) {
        if (r == 10 || r < 2 || r > 36) return toString(v);
        char[] b = new char[65];
        int at = 65;
        boolean neg = v < 0;
        if (!neg) v = -v;
        while (v <= -r) { b[--at] = Character.forDigit((int) -(v % r), r); v /= r; }
        b[--at] = Character.forDigit((int) -v, r);
        if (neg) b[--at] = '-';
        return new String(b, at, 65 - at);
    }
    public static String toUnsignedString(long v, int r) {
        if (v == 0) return "0";
        char[] b = new char[64];
        int at = 64;
        for (; v != 0; v = divideUnsigned(v, r)) b[--at] = Character.forDigit((int) remainderUnsigned(v, r), r);
        return new String(b, at, 64 - at);
    }
    public static String toUnsignedString(long v) { return toUnsignedString(v, 10); }
    public static String toHexString(long v) { return toUnsignedString(v, 16); }
    public static String toOctalString(long v) { return toUnsignedString(v, 8); }
    public static String toBinaryString(long v) { return toUnsignedString(v, 2); }
    public static long divideUnsigned(long a, long b) {
        if (b < 0) return compareUnsigned(a, b) < 0 ? 0 : 1; if (a >= 0) return a / b; long q = ((a >>> 1) / b) << 1, r = a - q * b; return q + (compareUnsigned(r, b) >= 0 ? 1 : 0);
    }
    public static long remainderUnsigned(long a, long b) { return a - divideUnsigned(a, b) * b; }
    public static int compare(long a, long b) { return a < b ? -1 : a == b ? 0 : 1; }
    public static int compareUnsigned(long a, long b) { return compare(a + MIN_VALUE, b + MIN_VALUE); }
    public static int signum(long v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }
    public static long sum(long a, long b) { return a + b; }
    public static long max(long a, long b) { return a > b ? a : b; }
    public static long min(long a, long b) { return a < b ? a : b; }
    public static int bitCount(long i) { return Integer.bitCount((int) i) + Integer.bitCount((int) (i >>> 32)); }
    public static int numberOfLeadingZeros(long i) {
        int h = (int) (i >>> 32); return h == 0 ? 32 + Integer.numberOfLeadingZeros((int) i) : Integer.numberOfLeadingZeros(h);
    }
    public static int numberOfTrailingZeros(long i) { return i == 0 ? 64 : 63 - numberOfLeadingZeros(i & -i); }
    public static long highestOneBit(long i) { return i & (MIN_VALUE >>> numberOfLeadingZeros(i)); }
    public static long lowestOneBit(long i) { return i & -i; }
    public static long rotateLeft(long i, int n) { return (i << n) | (i >>> -n); }
    public static long rotateRight(long i, int n) { return (i >>> n) | (i << -n); }
    public static long reverse(long i) { long r = 0; for (int k = 0; k < 64; k++) { r = (r << 1) | (i & 1); i >>>= 1; } return r; }
    public static long reverseBytes(long i) { long r = 0; for (int k = 0; k < 8; k++) { r = (r << 8) | (i & 0xff); i >>>= 8; } return r; }
    public static int hashCode(long v) { return (int) (v ^ (v >>> 32)); }
    
    public static Long getLong(String s) { return getLong(s, null); }
    public static Long getLong(String s, long d) { Long i = getLong(s, null); return i == null ? valueOf(d) : i; }
    public static Long getLong(String s, Long d) { String v = System.getProperty(s); try { return v == null ? d : decode(v); } catch (NumberFormatException e) { return d; } }
    public int hashCode() { return hashCode(value); }
    public boolean equals(Object o) { return o instanceof Long i && i.value == value; }
    public int compareTo(Long o) { return compare(value, o.value); }
    public String toString() { return toString(value); }
    public byte byteValue() { return (byte) value; }
    public short shortValue() { return (short) value; }
    public int intValue() { return (int) value; }
    public long longValue() { return value; }
    public float floatValue() { return value; }
    public double doubleValue() { return value; }
}
//// java/lang/Short
package java.lang;
public final class Short extends Number implements Comparable<Short> {
    public static final Class<Short> TYPE = (Class<Short>) (Class) short.class;
    public static final short MIN_VALUE = -32768, MAX_VALUE = 32767;
    public static final int SIZE = 16, BYTES = 2;
    private final short value;
    public Short(short v) { value = v; }
    private static final Short[] small = new Short[256];
    static { for (int i = 0; i < 256; i++) small[i] = new Short((short) (i - 128)); }
    public static Short valueOf(short v) { return v >= -128 && v < 128 ? small[v + 128] : new Short(v); }
    public static Short valueOf(String s) { return valueOf(parseShort(s)); }
    public static short parseShort(String s) { return parseShort(s, 10); }
    public static short parseShort(String s, int r) { int i = Integer.parseInt(s, r); if (i < MIN_VALUE || i > MAX_VALUE) throw new NumberFormatException("Value out of range. Value:\"" + s + "\" Radix:" + r); return (short) i; }
    public static String toString(short v) { return Integer.toString(v); }
    public static short reverseBytes(short i) { return (short) (((i & 0xff00) >> 8) | (i << 8)); }
    public static int compare(short a, short b) { return a - b; }
    public static int hashCode(short v) { return v; }
    public static int toUnsignedInt(short v) { return v & 0xffff; }
    public static long toUnsignedLong(short v) { return v & 0xffffL; }
    public int hashCode() { return value; }
    public boolean equals(Object o) { return o instanceof Short i && i.value == value; }
    public int compareTo(Short o) { return value - o.value; }
    public String toString() { return Integer.toString(value); }
    public byte byteValue() { return (byte) value; }
    public short shortValue() { return value; }
    public int intValue() { return value; }
    public long longValue() { return value; }
    public float floatValue() { return value; }
    public double doubleValue() { return value; }
}
//// java/lang/Byte
package java.lang;
public final class Byte extends Number implements Comparable<Byte> {
    public static final Class<Byte> TYPE = (Class<Byte>) (Class) byte.class;
    public static final byte MIN_VALUE = -128, MAX_VALUE = 127;
    public static final int SIZE = 8, BYTES = 1;
    private final byte value;
    public Byte(byte v) { value = v; }
    private static final Byte[] small = new Byte[256];
    static { for (int i = 0; i < 256; i++) small[i] = new Byte((byte) (i - 128)); }
    public static Byte valueOf(byte v) { return v >= -128 && v < 128 ? small[v + 128] : new Byte(v); }
    public static Byte valueOf(String s) { return valueOf(parseByte(s)); }
    public static byte parseByte(String s) { return parseByte(s, 10); }
    public static byte parseByte(String s, int r) { int i = Integer.parseInt(s, r); if (i < MIN_VALUE || i > MAX_VALUE) throw new NumberFormatException("Value out of range. Value:\"" + s + "\" Radix:" + r); return (byte) i; }
    public static String toString(byte v) { return Integer.toString(v); }
    public static int compare(byte a, byte b) { return a - b; }
    public static int hashCode(byte v) { return v; }
    public static int toUnsignedInt(byte v) { return v & 0xff; }
    public static long toUnsignedLong(byte v) { return v & 0xffL; }
    public int hashCode() { return value; }
    public boolean equals(Object o) { return o instanceof Byte i && i.value == value; }
    public int compareTo(Byte o) { return value - o.value; }
    public String toString() { return Integer.toString(value); }
    public byte byteValue() { return (byte) value; }
    public short shortValue() { return value; }
    public int intValue() { return value; }
    public long longValue() { return value; }
    public float floatValue() { return value; }
    public double doubleValue() { return value; }
}
//// java/lang/Double
package java.lang;
public final class Double extends Number implements Comparable<Double> {
    public static final Class<Double> TYPE = (Class<Double>) (Class) double.class;
    public static final double POSITIVE_INFINITY = 1.0d / 0.0d, NEGATIVE_INFINITY = -1.0d / 0.0d, NaN = 0.0d / 0.0d;
    public static final double MAX_VALUE = 0x1.fffffffffffffP+1023, MIN_VALUE = 4.9e-324, MIN_NORMAL = 0x1.0p-1022;
    public static final int SIZE = 64, BYTES = 8, MAX_EXPONENT = 1023, MIN_EXPONENT = -1022, PRECISION = 53;
    private final double value;
    public Double(double v) { value = v; }
    public static Double valueOf(double v) { return new Double(v); }
    public static Double valueOf(String s) { return new Double(parseDouble(s)); }
    public static native double parseDouble(String s);
    public static native String toString(double v);
    static native String fixed(double d, int digits, boolean sci);
    public static native long doubleToRawLongBits(double v);
    public static long doubleToLongBits(double v) { return v != v ? 0x7ff8000000000000L : doubleToRawLongBits(v); }
    public static native double longBitsToDouble(long v);
    public static boolean isNaN(double v) { return v != v; }
    public static boolean isInfinite(double v) { return v == POSITIVE_INFINITY || v == NEGATIVE_INFINITY; }
    public static boolean isFinite(double v) { return Math.abs(v) <= MAX_VALUE; }
    public boolean isNaN() { return value != value; }
    public boolean isInfinite() { return isInfinite(value); }
    public static int compare(double a, double b) {
        if (a < b) return -1;
        if (a > b) return 1;
        long x = doubleToLongBits(a), y = doubleToLongBits(b);
        return x == y ? 0 : x < y ? -1 : 1;
    }
    public static double sum(double a, double b) { return a + b; }
    public static double max(double a, double b) { return Math.max(a, b); }
    public static double min(double a, double b) { return Math.min(a, b); }
    public static int hashCode(double v) { return Long.hashCode(doubleToLongBits(v)); }
    public int hashCode() { return hashCode(value); }
    public boolean equals(Object o) { return o instanceof Double i && doubleToLongBits(i.value) == doubleToLongBits(value); }
    public int compareTo(Double o) { return compare(value, o.value); }
    public String toString() { return toString(value); }
    public byte byteValue() { return (byte) value; }
    public short shortValue() { return (short) value; }
    public int intValue() { return (int) value; }
    public long longValue() { return (long) value; }
    public float floatValue() { return (float) value; }
    public double doubleValue() { return value; }
}
//// java/lang/Float
package java.lang;
public final class Float extends Number implements Comparable<Float> {
    public static final Class<Float> TYPE = (Class<Float>) (Class) float.class;
    public static final float POSITIVE_INFINITY = 1.0f / 0.0f, NEGATIVE_INFINITY = -1.0f / 0.0f, NaN = 0.0f / 0.0f;
    public static final float MAX_VALUE = 0x1.fffffeP+127f, MIN_VALUE = 1.4e-45f, MIN_NORMAL = 0x1.0p-126f;
    public static final int SIZE = 32, BYTES = 4, MAX_EXPONENT = 127, MIN_EXPONENT = -126, PRECISION = 24;
    private final float value;
    public Float(float v) { value = v; }
    public static Float valueOf(float v) { return new Float(v); }
    public static Float valueOf(String s) { return new Float(parseFloat(s)); }
    public static native float parseFloat(String s);
    public static native String toString(float v);
    
    public static native int floatToRawIntBits(float v);
    public static int floatToIntBits(float v) { return v != v ? 0x7fc00000 : floatToRawIntBits(v); }
    public static native float intBitsToFloat(int v);
    public static boolean isNaN(float v) { return v != v; }
    public static boolean isInfinite(float v) { return v == POSITIVE_INFINITY || v == NEGATIVE_INFINITY; }
    public static boolean isFinite(float v) { return Math.abs(v) <= MAX_VALUE; }
    public boolean isNaN() { return value != value; }
    public boolean isInfinite() { return isInfinite(value); }
    public static int compare(float a, float b) {
        if (a < b) return -1;
        if (a > b) return 1;
        int x = floatToIntBits(a), y = floatToIntBits(b);
        return x == y ? 0 : x < y ? -1 : 1;
    }
    public static float sum(float a, float b) { return a + b; }
    public static float max(float a, float b) { return Math.max(a, b); }
    public static float min(float a, float b) { return Math.min(a, b); }
    public static int hashCode(float v) { return Integer.hashCode(floatToIntBits(v)); }
    public int hashCode() { return hashCode(value); }
    public boolean equals(Object o) { return o instanceof Float i && floatToIntBits(i.value) == floatToIntBits(value); }
    public int compareTo(Float o) { return compare(value, o.value); }
    public String toString() { return toString(value); }
    public byte byteValue() { return (byte) value; }
    public short shortValue() { return (short) value; }
    public int intValue() { return (int) value; }
    public long longValue() { return (long) value; }
    public float floatValue() { return (float) value; }
    public double doubleValue() { return value; }
}
//// java/lang/Boolean
package java.lang;
public final class Boolean implements java.io.Serializable, Comparable<Boolean> {
    public static final Class<Boolean> TYPE = (Class<Boolean>) (Class) boolean.class;
    public static final Boolean TRUE = new Boolean(true), FALSE = new Boolean(false);
    private final boolean value;
    public Boolean(boolean v) { value = v; }
    public static Boolean valueOf(boolean v) { return v ? TRUE : FALSE; }
    public static Boolean valueOf(String s) { return valueOf(parseBoolean(s)); }
    public static boolean parseBoolean(String s) { return "true".equalsIgnoreCase(s); }
    public static String toString(boolean v) { return v ? "true" : "false"; }
    public static int compare(boolean a, boolean b) { return a == b ? 0 : a ? 1 : -1; }
    public static int hashCode(boolean v) { return v ? 1231 : 1237; }
    public static boolean logicalAnd(boolean a, boolean b) { return a & b; }
    public static boolean logicalOr(boolean a, boolean b) { return a | b; }
    public static boolean logicalXor(boolean a, boolean b) { return a ^ b; }
    public static boolean getBoolean(String n) { return "true".equalsIgnoreCase(System.getProperty(n)); }
    public boolean booleanValue() { return value; }
    public int hashCode() { return hashCode(value); }
    public boolean equals(Object o) { return o instanceof Boolean b && b.value == value; }
    public int compareTo(Boolean b) { return compare(value, b.value); }
    public String toString() { return value ? "true" : "false"; }
}
//// java/lang/Character
package java.lang;
public final class Character implements java.io.Serializable, Comparable<Character> {
    public static final Class<Character> TYPE = (Class<Character>) (Class) char.class;
    public static final char MIN_VALUE = 0, MAX_VALUE = 0xffff;
    public static final int MIN_RADIX = 2, MAX_RADIX = 36, SIZE = 16, BYTES = 2, MIN_CODE_POINT = 0, MAX_CODE_POINT = 0x10ffff, MIN_SUPPLEMENTARY_CODE_POINT = 0x10000;
    public static final char MIN_HIGH_SURROGATE = 0xd800, MAX_HIGH_SURROGATE = 0xdbff, MIN_LOW_SURROGATE = 0xdc00, MAX_LOW_SURROGATE = 0xdfff, MIN_SURROGATE = 0xd800, MAX_SURROGATE = 0xdfff;
    private final char value;
    private static final Character[] small = new Character[128];
    static { for (int i = 0; i < 128; i++) small[i] = new Character((char) i); }
    public Character(char v) { value = v; }
    public static Character valueOf(char v) { return v < 128 ? small[v] : new Character(v); }
    // Of Latin, Greek, Cyrillic, Armenian and Georgian; the other scripts have no cases.
    private static int upper(int c) {
        if (c < 0x100) return c >= 0xe0 && c != 0xf7 && c != 0xff ? c - 32 : c == 0xff ? 0x178 : c == 0xb5 ? 0x39c : c;
        if (c < 0x180) return c == 0x131 ? 'I' : c == 0x17f ? 'S' : c == 0x138 || c == 0x149 ? c : c >= 0x139 && c <= 0x148 || c >= 0x179 ? (c & 1) == 0 ? c - 1 : c : (c & 1) == 1 ? c - 1 : c;
        if (c < 0x370) return c >= 0x200 && c < 0x234 && (c & 1) == 1 ? c - 1 : c;
        if (c < 0x400) return c >= 0x3b1 && c <= 0x3cb ? c == 0x3c2 ? 0x3a3 : c - 32 : c == 0x3ac ? 0x386 : c >= 0x3ad && c <= 0x3af ? c - 37 : c == 0x3cc ? 0x38c : c == 0x3cd || c == 0x3ce ? c - 63 : c;
        if (c < 0x530) return c >= 0x430 && c < 0x450 ? c - 32 : c >= 0x450 && c < 0x460 ? c - 80 : c >= 0x460 && c != 0x482 && !(c > 0x482 && c < 0x48a) && !(c >= 0x4c0 && c < 0x4d0) && (c & 1) == 1 ? c - 1 : c;
        if (c >= 0x561 && c <= 0x586) return c - 48;
        return c >= 0x1e00 && c < 0x1f00 && (c < 0x1e96 || c >= 0x1ea0) && (c & 1) == 1 ? c - 1 : c;
    }
    private static int lower(int c) {
        if (c < 0x100) return c >= 0xc0 && c <= 0xde && c != 0xd7 ? c + 32 : c;
        if (c < 0x180) return c == 0x130 ? 'i' : c == 0x178 ? 0xff : c == 0x138 || c == 0x149 || c == 0x17f ? c : c >= 0x139 && c <= 0x148 || c >= 0x179 ? (c & 1) == 1 ? c + 1 : c : (c & 1) == 0 ? c + 1 : c;
        if (c < 0x370) return c >= 0x200 && c < 0x234 && (c & 1) == 0 ? c + 1 : c;
        if (c < 0x400) return c >= 0x391 && c <= 0x3ab && c != 0x3a2 ? c + 32 : c == 0x386 ? 0x3ac : c >= 0x388 && c <= 0x38a ? c + 37 : c == 0x38c ? 0x3cc : c == 0x38e || c == 0x38f ? c + 63 : c;
        if (c < 0x530) return c >= 0x410 && c < 0x430 ? c + 32 : c < 0x410 ? c + 80 : c >= 0x460 && c != 0x482 && !(c > 0x482 && c < 0x48a) && !(c >= 0x4c0 && c < 0x4d0) && (c & 1) == 0 ? c + 1 : c;
        if (c >= 0x531 && c <= 0x556) return c + 48;
        return c >= 0x1e00 && c < 0x1f00 && (c < 0x1e96 || c >= 0x1ea0) && (c & 1) == 0 ? c + 1 : c;
    }
    private static boolean letter(int c) {
        return c == 0xaa || c == 0xb5 || c == 0xba || c >= 0xc0 && c < 0x2b0 && c != 0xd7 && c != 0xf7 || c >= 0x370 && c < 0x530 && c != 0x37e && c != 0x387 && !(c >= 0x482 && c < 0x48a)
            || c >= 0x531 && c < 0x588 || c >= 0x5d0 && c < 0x5eb || c >= 0x620 && c < 0x64b || c >= 0x671 && c < 0x6d4 || c >= 0x904 && c < 0x93a || c >= 0xe01 && c < 0xe31 || c >= 0x10a0 && c < 0x1100
            || c >= 0x1100 && c < 0x1200 || c >= 0x1e00 && c < 0x1fbd || c >= 0x3041 && c < 0x3097 || c >= 0x30a1 && c < 0x30fb || c >= 0x3400 && c < 0x4dc0 || c >= 0x4e00 && c < 0xa000 || c >= 0xac00 && c < 0xd7a4 || c >= 0xf900 && c < 0xfb00 || c >= 0x20000 && c < 0x32000;
    }
    public static String toString(char c) { return String.valueOf(c); }
    public static String toString(int c) { return new StringBuilder().appendCodePoint(c).toString(); }
    public static boolean isDigit(char c) { return c >= '0' && c <= '9'; }
    public static boolean isDigit(int c) { return c >= '0' && c <= '9'; }
    public static boolean isLetter(char c) { return isLetter((int) c); }
    public static boolean isLetter(int c) { return c < 128 ? (c | 32) >= 'a' && (c | 32) <= 'z' : letter(c); }
    public static boolean isAlphabetic(int c) { return isLetter(c); }
    public static boolean isIdeographic(int c) { return c >= 0x4e00 && c <= 0x9fff; }
    public static boolean isLetterOrDigit(char c) { return isLetter(c) || isDigit(c); }
    public static boolean isLetterOrDigit(int c) { return isLetter(c) || isDigit(c); }
    public static boolean isJavaIdentifierStart(char c) { return isLetter(c) || c == '_' || c == '$'; }
    public static boolean isJavaIdentifierPart(char c) { return isLetterOrDigit(c) || c == '_' || c == '$'; }
    public static boolean isJavaIdentifierStart(int c) { return isLetter(c) || c == '_' || c == '$'; }
    public static boolean isJavaIdentifierPart(int c) { return isLetterOrDigit(c) || c == '_' || c == '$'; }
    public static boolean isUpperCase(char c) { return isUpperCase((int) c); }
    public static boolean isLowerCase(char c) { return isLowerCase((int) c); }
    public static boolean isUpperCase(int c) { return c < 128 ? c >= 'A' && c <= 'Z' : lower(c) != c; }
    public static boolean isLowerCase(int c) { return c < 128 ? c >= 'a' && c <= 'z' : upper(c) != c || c == 0xdf; }
    public static boolean isTitleCase(int c) { return false; }
    public static boolean isMirrored(int c) { return "()<>[]{}".indexOf(c) >= 0; }
    public static boolean isDefined(int c) { return true; }
    public static boolean isWhitespace(char c) { return isWhitespace((int) c); }
    public static boolean isWhitespace(int c) { return c == ' ' || c >= 9 && c <= 13 || c >= 28 && c <= 31 || c == 0x1680 || c >= 0x2000 && c <= 0x200a && c != 0x2007 || c == 0x2028 || c == 0x2029 || c == 0x205f || c == 0x3000; }
    public static boolean isSpaceChar(char c) { return c == ' ' || c == 0xa0 || c > 127 && isWhitespace(c); }
    public static boolean isISOControl(char c) { return c < 32 || c >= 127 && c < 160; }
    public static boolean isISOControl(int c) { return c < 32 || c >= 127 && c < 160; }
    public static char toUpperCase(char c) { return (char) toUpperCase((int) c); }
    public static char toLowerCase(char c) { return (char) toLowerCase((int) c); }
    public static int toUpperCase(int c) { return c < 128 ? c >= 'a' && c <= 'z' ? c - 32 : c : upper(c); }
    public static int toLowerCase(int c) { return c < 128 ? c >= 'A' && c <= 'Z' ? c + 32 : c : lower(c); }
    public static int digit(char c, int r) { return digit((int) c, r); }
    public static int digit(int c, int r) { int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1; return d < r ? d : -1; }
    public static int getNumericValue(char c) { return digit((int) c, 36); }
    public static char forDigit(int d, int r) { return d < 0 || d >= r ? 0 : (char) (d < 10 ? '0' + d : 'a' + d - 10); }
    public static boolean isSurrogate(char c) { return c >= 0xd800 && c < 0xe000; }
    public static boolean isHighSurrogate(char c) { return c >= 0xd800 && c < 0xdc00; }
    public static boolean isLowSurrogate(char c) { return c >= 0xdc00 && c < 0xe000; }
    public static boolean isSurrogatePair(char a, char b) { return isHighSurrogate(a) && isLowSurrogate(b); }
    public static boolean isSupplementaryCodePoint(int c) { return c >= 0x10000 && c <= 0x10ffff; }
    public static boolean isBmpCodePoint(int c) { return c >>> 16 == 0; }
    public static boolean isValidCodePoint(int c) { return c >= 0 && c <= 0x10ffff; }
    public static int charCount(int c) { return c >= 0x10000 ? 2 : 1; }
    public static int toCodePoint(char a, char b) { return ((a - 0xd800) << 10) + (b - 0xdc00) + 0x10000; }
    public static char highSurrogate(int c) { return (char) (0xd800 + ((c - 0x10000) >> 10)); }
    public static char lowSurrogate(int c) { return (char) (0xdc00 + ((c - 0x10000) & 0x3ff)); }
    public static char[] toChars(int c) { return toString(c).toCharArray(); }
    public static int toChars(int c, char[] d, int at) { if (c < 0x10000) { d[at] = (char) c; return 1; } d[at] = highSurrogate(c); d[at + 1] = lowSurrogate(c); return 2; }
    public static int codePointAt(CharSequence s, int i) { char a = s.charAt(i); if (isHighSurrogate(a) && i + 1 < s.length() && isLowSurrogate(s.charAt(i + 1))) return toCodePoint(a, s.charAt(i + 1)); return a; }
    public static int codePointBefore(CharSequence s, int i) { char b = s.charAt(i - 1); if (isLowSurrogate(b) && i > 1 && isHighSurrogate(s.charAt(i - 2))) return toCodePoint(s.charAt(i - 2), b); return b; }
    public static int codePointCount(CharSequence s, int a, int b) { return s.toString().codePointCount(a, b); }
    public static final byte UNASSIGNED = 0, UPPERCASE_LETTER = 1, LOWERCASE_LETTER = 2, NON_SPACING_MARK = 6, DECIMAL_DIGIT_NUMBER = 9, OTHER_SYMBOL = 28;
    public static int getType(int c) { return isDigit(c) ? DECIMAL_DIGIT_NUMBER : isUpperCase(c) ? UPPERCASE_LETTER : isLowerCase(c) ? LOWERCASE_LETTER : c >= 0x300 && c < 0x370 ? NON_SPACING_MARK : OTHER_SYMBOL; }
    public static int getType(char c) { return getType((int) c); }
    public static int offsetByCodePoints(CharSequence s, int i, int n) { for (; n > 0; n--) i += charCount(codePointAt(s, i)); for (; n < 0; n++) i -= charCount(codePointBefore(s, i)); return i; }
    public static final byte SPACE_SEPARATOR = 12, LINE_SEPARATOR = 13, PARAGRAPH_SEPARATOR = 14, CONTROL = 15, FORMAT = 16, OTHER_LETTER = 5, MODIFIER_LETTER = 4, TITLECASE_LETTER = 3, COMBINING_SPACING_MARK = 8, ENCLOSING_MARK = 7;
    public static int codePointOf(String n) { throw new IllegalArgumentException("names of characters are not here: " + n); }
    public static int compare(char a, char b) { return a - b; }
    public static int hashCode(char v) { return v; }
    public static char reverseBytes(char c) { return (char) (c << 8 | c >> 8); }
    public char charValue() { return value; }
    public int hashCode() { return value; }
    public boolean equals(Object o) { return o instanceof Character c && c.value == value; }
    public int compareTo(Character c) { return value - c.value; }
    public String toString() { return String.valueOf(value); }
}
//// java/lang/Math
package java.lang;
public final class Math {
    public static final double E = 2.718281828459045, PI = 3.141592653589793, TAU = 2.0 * PI;
    public static native double sin(double a);
    public static native double cos(double a);
    public static native double tan(double a);
    public static native double asin(double a);
    public static native double acos(double a);
    public static native double atan(double a);
    public static native double exp(double a);
    public static native double log(double a);
    public static native double log10(double a);
    public static native double cbrt(double a);
    public static native double sinh(double a);
    public static native double cosh(double a);
    public static native double tanh(double a);
    public static native double expm1(double a);
    public static native double log1p(double a);
    public static native double sqrt(double a);
    public static native double floor(double a);
    public static native double ceil(double a);
    public static native double rint(double a);
    public static native double pow(double a, double b);
    public static native double atan2(double a, double b);
    public static native double hypot(double a, double b);
    public static native double IEEEremainder(double a, double b);
    public static native double copySign(double a, double b);

    public static native double fma(double a, double b, double c);
    public static native long multiplyHigh(long a, long b);
    public static int max(int a, int b) { return a >= b ? a : b; }
    public static int min(int a, int b) { return a <= b ? a : b; }
    public static int abs(int a) { return a < 0 ? -a : a; }
    public static long max(long a, long b) { return a >= b ? a : b; }
    public static long min(long a, long b) { return a <= b ? a : b; }
    public static long abs(long a) { return a < 0 ? -a : a; }
    public static float max(float a, float b) { return a != a ? a : a == 0 && b == 0 ? Float.floatToRawIntBits(a) == 0 ? a : b : a >= b ? a : b; }
    public static float min(float a, float b) { return a != a ? a : a == 0 && b == 0 ? Float.floatToRawIntBits(a) != 0 ? a : b : a <= b ? a : b; }
    public static float abs(float a) { return a <= 0 ? 0 - a : a; }
    public static double max(double a, double b) { return a != a ? a : a == 0 && b == 0 ? Double.doubleToRawLongBits(a) == 0 ? a : b : a >= b ? a : b; }
    public static double min(double a, double b) { return a != a ? a : a == 0 && b == 0 ? Double.doubleToRawLongBits(a) != 0 ? a : b : a <= b ? a : b; }
    public static double abs(double a) { return a <= 0 ? 0 - a : a; }
    public static int addExact(int a, int b) { int r = a + b; if (((a ^ r) & (b ^ r)) < 0) throw new ArithmeticException("integer overflow"); return r; }
    public static int subtractExact(int a, int b) { int r = a - b; if (((a ^ b) & (a ^ r)) < 0) throw new ArithmeticException("integer overflow"); return r; }
    public static int negateExact(int a) { if (a == Integer.MIN_VALUE) throw new ArithmeticException("integer overflow"); return -a; }
    public static int incrementExact(int a) { if (a == Integer.MAX_VALUE) throw new ArithmeticException("integer overflow"); return a + 1; }
    public static int decrementExact(int a) { if (a == Integer.MIN_VALUE) throw new ArithmeticException("integer overflow"); return a - 1; }
    public static int absExact(int a) { if (a == Integer.MIN_VALUE) throw new ArithmeticException("Overflow to represent absolute value of Integer.MIN_VALUE"); return abs(a); }
    public static int floorDiv(int a, int b) { int q = a / b; return (a ^ b) < 0 && q * b != a ? q - 1 : q; }
    public static int floorMod(int a, int b) { int m = a % b; return (m ^ b) < 0 && m != 0 ? m + b : m; }
    public static int ceilDiv(int a, int b) { int q = a / b; return (a ^ b) >= 0 && q * b != a ? q + 1 : q; }
    public static long addExact(long a, long b) { long r = a + b; if (((a ^ r) & (b ^ r)) < 0) throw new ArithmeticException("long overflow"); return r; }
    public static long subtractExact(long a, long b) { long r = a - b; if (((a ^ b) & (a ^ r)) < 0) throw new ArithmeticException("long overflow"); return r; }
    public static long negateExact(long a) { if (a == Long.MIN_VALUE) throw new ArithmeticException("long overflow"); return -a; }
    public static long incrementExact(long a) { if (a == Long.MAX_VALUE) throw new ArithmeticException("long overflow"); return a + 1; }
    public static long decrementExact(long a) { if (a == Long.MIN_VALUE) throw new ArithmeticException("long overflow"); return a - 1; }
    public static long absExact(long a) { if (a == Long.MIN_VALUE) throw new ArithmeticException("Overflow to represent absolute value of Long.MIN_VALUE"); return abs(a); }
    public static long floorDiv(long a, long b) { long q = a / b; return (a ^ b) < 0 && q * b != a ? q - 1 : q; }
    public static long floorMod(long a, long b) { long m = a % b; return (m ^ b) < 0 && m != 0 ? m + b : m; }
    public static long ceilDiv(long a, long b) { long q = a / b; return (a ^ b) >= 0 && q * b != a ? q + 1 : q; }

    public static int multiplyExact(int a, int b) { long r = (long) a * b; if ((int) r != r) throw new ArithmeticException("integer overflow"); return (int) r; }
    public static long multiplyExact(long a, long b) { long r = a * b; if (multiplyHigh(a, b) != r >> 63) throw new ArithmeticException("long overflow"); return r; }
    public static long multiplyExact(long a, int b) { return multiplyExact(a, (long) b); }
    public static long multiplyFull(int a, int b) { return (long) a * b; }
    public static int floorMod(long a, int b) { return (int) floorMod(a, (long) b); }
    public static long floorDiv(long a, int b) { return floorDiv(a, (long) b); }
    public static int toIntExact(long a) { if ((int) a != a) throw new ArithmeticException("integer overflow"); return (int) a; }
    public static int clamp(long v, int lo, int hi) { return (int) min(hi, max(v, lo)); }
    public static long clamp(long v, long lo, long hi) { return min(hi, max(v, lo)); }
    public static double clamp(double v, double lo, double hi) { return min(hi, max(v, lo)); }
    public static float clamp(float v, float lo, float hi) { return min(hi, max(v, lo)); }
    public static long round(double a) { double f = floor(a); return a != a ? 0 : (long) (a - f >= 0.5 ? f + 1 : f); }
    public static int round(float a) { double f = floor(a); return a != a ? 0 : (int) (a - f >= 0.5 ? f + 1 : f); }
    public static double signum(double d) { return d > 0 ? 1 : d < 0 ? -1 : d; }
    public static float signum(float d) { return d > 0 ? 1 : d < 0 ? -1 : d; }
    public static double toRadians(double d) { return d * 0.017453292519943295; }
    public static double toDegrees(double d) { return d * 57.29577951308232; }
    public static double random() { return Shared.random.nextDouble(); }
    private static class Shared { static final java.util.Random random = new java.util.Random(); }
    public static double ulp(double d) { d = abs(d); return d > Double.MAX_VALUE || d != d ? d : d == Double.MAX_VALUE ? 0x1.0p971 : Double.longBitsToDouble(Double.doubleToRawLongBits(d) + 1) - d; }
    public static int getExponent(double d) { return (int) ((Double.doubleToRawLongBits(d) >>> 52) & 0x7ff) - 1023; }
    public static int getExponent(float d) { return ((Float.floatToRawIntBits(d) >>> 23) & 0xff) - 127; }
    public static float scalb(float d, int n) { return (float) scalb((double) d, n); }
    public static double nextAfter(double a, double b) { return b > a ? nextUp(a) : b < a ? nextDown(a) : b; }
    public static float nextUp(float d) { return d == 0 ? Float.MIN_VALUE : d < Float.POSITIVE_INFINITY ? Float.intBitsToFloat(Float.floatToRawIntBits(d) + (d > 0 ? 1 : -1)) : d; }
    public static float nextDown(float d) { return -nextUp(-d); }
    public static float nextAfter(float a, double b) { return b > a ? nextUp(a) : b < a ? nextDown(a) : (float) b; }
    public static float ulp(float d) { d = abs(d); return d >= Float.MAX_VALUE || d != d ? d : nextUp(d) - d; }
    public static double scalb(double d, int n) { while (n > 1000) { d *= 0x1.0p1000; n -= 1000; } while (n < -1000) { d *= 0x1.0p-1000; n += 1000; } return d * Double.longBitsToDouble((long) (n + 1023) << 52); }
    public static double nextDown(double d) { return -nextUp(-d); }
    public static double nextUp(double d) { return d == 0 ? Double.MIN_VALUE : d < Double.POSITIVE_INFINITY ? Double.longBitsToDouble(Double.doubleToRawLongBits(d) + (d > 0 ? 1 : -1)) : d; }
}
//// java/lang/StrictMath
package java.lang;
public final class StrictMath {
    public static double sin(double a) { return Math.sin(a); }
    public static double cos(double a) { return Math.cos(a); }
    public static double tan(double a) { return Math.tan(a); }
    public static double asin(double a) { return Math.asin(a); }
    public static double acos(double a) { return Math.acos(a); }
    public static double atan(double a) { return Math.atan(a); }
    public static double exp(double a) { return Math.exp(a); }
    public static double log(double a) { return Math.log(a); }
    public static double log10(double a) { return Math.log10(a); }
    public static double cbrt(double a) { return Math.cbrt(a); }
    public static double sinh(double a) { return Math.sinh(a); }
    public static double cosh(double a) { return Math.cosh(a); }
    public static double tanh(double a) { return Math.tanh(a); }
    public static double expm1(double a) { return Math.expm1(a); }
    public static double log1p(double a) { return Math.log1p(a); }
    public static double sqrt(double a) { return Math.sqrt(a); }
    public static double floor(double a) { return Math.floor(a); }
    public static double ceil(double a) { return Math.ceil(a); }
    public static double rint(double a) { return Math.rint(a); }
    public static double abs(double a) { return Math.abs(a); }
    public static double pow(double a, double b) { return Math.pow(a, b); }
    public static double atan2(double a, double b) { return Math.atan2(a, b); }
    public static double hypot(double a, double b) { return Math.hypot(a, b); }
    public static double max(double a, double b) { return Math.max(a, b); }
    public static double min(double a, double b) { return Math.min(a, b); }
}
//// java/lang/Number
package java.lang;
public abstract class Number implements java.io.Serializable {
    public abstract int intValue();
    public abstract long longValue();
    public abstract float floatValue();
    public abstract double doubleValue();
    public byte byteValue() { return (byte) intValue(); }
    public short shortValue() { return (short) intValue(); }
}
//// java/lang/Enum
package java.lang;
public abstract class Enum<E extends Enum<E>> implements Comparable<E>, java.io.Serializable {
    private String name;
    private int ordinal;
    protected Enum() {}
    public final String name() { return name; }
    public final int ordinal() { return ordinal; }
    public String toString() { return name; }
    public final boolean equals(Object o) { return this == o; }
    public final int hashCode() { return super.hashCode(); }
    public final int compareTo(E o) { return ordinal - ((Enum<?>) o).ordinal; }
    public final Class<E> getDeclaringClass() { Class<?> c = getClass(); while (c.getSuperclass() != Enum.class) c = c.getSuperclass(); return (Class<E>) c; }
    public static <T extends Enum<T>> T valueOf(Class<T> c, String n) { for (T e : c.getEnumConstants()) if (e.name().equals(n)) return e; throw new IllegalArgumentException("No enum constant " + c.getCanonicalName() + "." + n); }
}
//// java/lang/Class
package java.lang;
public final class Class<T> implements java.io.Serializable {
    private int num;
    private Class() {}
    private static native String name0(int n);
    private static native String shown0(int n);
    private static native int elem0(int n);
    private static native int super0(int n);
    private static native int flags0(int n);
    private static native Class<?> of0(int n);
    private static native boolean is0(int n, Object o);
    private static native Object[] values0(int n);
    private static native Object array0(int n, int len);
    public String getName() { return name0(num); }
    public String getTypeName() { return shown0(num); }
    public String getCanonicalName() { return shown0(num).replace('$', '.'); }
    public String getSimpleName() {
        String s = shown0(num);
        s = s.substring(Math.max(s.lastIndexOf('.'), s.lastIndexOf('$')) + 1);
        int i = 0;
        while (i < s.length() && Character.isDigit(s.charAt(i))) i++;
        return s.substring(i);
    }
    public String getPackageName() { String s = name0(num); int i = s.lastIndexOf('.'); return i < 0 ? "" : s.substring(0, i); }
    public String toString() { return (isInterface() ? "interface " : isPrimitive() ? "" : "class ") + getName(); }
    public boolean isInstance(Object o) { return o != null && is0(num, o); }
    public T cast(Object o) { if (o != null && !is0(num, o)) throw new ClassCastException("Cannot cast " + o.getClass().getName() + " to " + getName()); return (T) o; }
    public boolean isArray() { return (flags0(num) & 2) != 0; }
    public boolean isInterface() { return (flags0(num) & 4) != 0; }
    public boolean isPrimitive() { return num < 10; }
    public boolean isEnum() { return getSuperclass() == (Class) Enum.class; }
    public Class<?> getComponentType() { int e = elem0(num); return e == 0 ? null : of0(e); }
    public Class<?> componentType() { return getComponentType(); }
    public Class<? super T> getSuperclass() { int e = super0(num); return e == 0 || isInterface() ? null : (Class<? super T>) of0(e); }
    public T[] getEnumConstants() { return (T[]) values0(num); }
    private static native int named0(String n);
    private static native int method0(int c, String n, String params);
    static native String methodParams0(int k);
    static native int methodKind0(int k);
    static native String methodName0(int k);
    static native int methodClass0(int k);
    private static native Object make0(int c);
    static native Object call0(int k, Object o, long[] prims, Object[] refs);
    private static native long field0(int c, String n);
    private static native byte[] resource0(String n);
    long fieldOffset(String n) { long f = field0(num, n); if (f < 0) throw new InternalError(getName() + " has no field " + n); return f & 0xffffffffL; }
    private static native int load0(String n, String path);
    // A class that is not in the program: it may be made now, if the program was compiled so that others can come later
    static synchronized Class<?> load(String n, String path) throws ClassNotFoundException { int i = named0(n); if (i == 0) i = load0(n, path); if (i == 0) throw new ClassNotFoundException(n); return of0(i); }
    public static Class<?> forName(String n) throws ClassNotFoundException { return load(n, null); }
    public static Class<?> forName(String n, boolean init, ClassLoader l) throws ClassNotFoundException { return forName(n); }
    public String descriptorString() { String n = getName(); return isArray() ? n.replace('.', '/') : !isPrimitive() ? "L" + n.replace('.', '/') + ";" : switch (n) { case "boolean" -> "Z"; case "long" -> "J"; default -> String.valueOf(Character.toUpperCase(n.charAt(0))); }; }
    private int find(String n, Class<?>[] ps) throws NoSuchMethodException {
        StringBuilder b = new StringBuilder();
        if (ps != null) for (Class<?> p : ps) b.append(p.descriptorString());
        int k = method0(num, n, b.toString());
        if (k < 0 && !isArray() && !isPrimitive() && load0(getName(), null) != 0) k = method0(num, n, b.toString());
        if (k < 0) learn0(getName() + " " + n);
        if (k < 0) throw new NoSuchMethodException(getName() + "." + n + "(" + b + ")");
        return k;
    }
    static Class<?> numbered(int i) { return of0(i); }
    public java.lang.reflect.Method getMethod(String n, Class<?>... ps) throws NoSuchMethodException { return AotReflect.method(find(n, ps)); }
    public java.lang.reflect.Method getDeclaredMethod(String n, Class<?>... ps) throws NoSuchMethodException { return AotReflect.method(find(n, ps)); }
    public java.lang.reflect.Constructor<T> getConstructor(Class<?>... ps) throws NoSuchMethodException { int k = find("<init>", ps); if (methodClass0(k) != num) throw new NoSuchMethodException(getName()); return (java.lang.reflect.Constructor<T>) AotReflect.constructor(k, this); }
    public java.lang.reflect.Constructor<T> getDeclaredConstructor(Class<?>... ps) throws NoSuchMethodException { return getConstructor(ps); }
    Object make() { return make0(num); }
    public T newInstance() throws InstantiationException, IllegalAccessException { try { return getConstructor().newInstance(); } catch (NoSuchMethodException | java.lang.reflect.InvocationTargetException e) { throw new InstantiationException(getName()); } }
    public <U> Class<? extends U> asSubclass(Class<U> c) { return (Class<? extends U>) this; }
    public boolean isAssignableFrom(Class<?> c) { if (c == this) return true; if (isPrimitive() || c.isPrimitive()) return false; return sub0(c.num, num); }
    private static native boolean sub0(int a, int b);
    private static native void learn0(String s);
    public java.lang.reflect.Constructor<?>[] getConstructors() { java.util.ArrayList<java.lang.reflect.Constructor<?>> l = new java.util.ArrayList<>(); for (int k = 0, n = methods0(); k < n; k++) if (methodClass0(k) == num && methodName0(k).equals("<init>")) l.add(AotReflect.constructor(k, this)); return l.toArray(new java.lang.reflect.Constructor<?>[0]); }
    private static native int methods0();
    public Class<?>[] getInterfaces() { return new Class<?>[0]; }
    static Class<?>[] classes(String d) {
        java.util.ArrayList<Class<?>> l = new java.util.ArrayList<>();
        for (int i = 0; i < d.length(); i++) { int b = i; while (d.charAt(i) == '[') i++; if (d.charAt(i) == 'L') i = d.indexOf(';', i); String t = d.substring(b, i + 1); try { l.add(switch (t.charAt(0)) { case 'Z' -> boolean.class; case 'B' -> byte.class; case 'C' -> char.class; case 'S' -> short.class; case 'I' -> int.class; case 'J' -> long.class; case 'F' -> float.class; case 'D' -> double.class; case '[' -> forName(t.replace('/', '.')); default -> forName(t.substring(1, t.length() - 1).replace('/', '.')); }); } catch (ClassNotFoundException e) { l.add(Object.class); } }
        return l.toArray(new Class<?>[0]);
    }
    public boolean isRecord() { return getSuperclass() == (Class) Record.class; }
    public boolean isAnonymousClass() { return getSimpleName().isEmpty(); }
    public int getModifiers() { return 1 | ((flags0(num) & 1) != 0 ? 1024 : 0); }
    public ClassLoader getClassLoader() { return ClassLoader.getSystemClassLoader(); }
    public Class<?> getEnclosingClass() { String n = getName(); int i = n.lastIndexOf('$'); try { return i < 0 ? null : forName(n.substring(0, i)); } catch (ClassNotFoundException e) { return null; } }
    public java.security.ProtectionDomain getProtectionDomain() { return null; }
    public Module getModule() { return Module.of(this); }
    public Package getPackage() { return new Package(getPackageName()); }
    private String path(String n) { return n.startsWith("/") ? n.substring(1) : isArray() || getPackageName().isEmpty() ? n : getPackageName().replace('.', '/') + "/" + n; }
    static byte[] bytes(String n) { return resource0(n); }
    public java.io.InputStream getResourceAsStream(String n) { byte[] b = resource0(path(n)); return b == null ? null : new java.io.ByteArrayInputStream(b); }
    public java.net.URL getResource(String n) { String p = path(n); return resource0(p) == null ? null : new java.net.URL("resource", p); }
    public boolean desiredAssertionStatus() { return false; }
    public int hashCode() { return num; }
    static Object newArray(Class<?> c, int n) { return array0(c.num, n); }
}
//// java/lang/reflect/Array
package java.lang.reflect;
public final class Array {
    public static Object newInstance(Class<?> c, int n) { if (n < 0) throw new NegativeArraySizeException(String.valueOf(n)); return jdk.internal.access.SharedSecrets.getJavaLangAccess().newArray(c, n); }
    public static int getLength(Object a) { return a instanceof Object[] o ? o.length : a instanceof int[] o ? o.length : a instanceof byte[] o ? o.length : a instanceof char[] o ? o.length : a instanceof long[] o ? o.length : a instanceof double[] o ? o.length : a instanceof float[] o ? o.length : a instanceof short[] o ? o.length : ((boolean[]) a).length; }
}
//// java/lang/LangAccess
package java.lang;
public final class LangAccess extends jdk.internal.access.JavaLangAccess {
    public <E extends Enum<E>> E[] getEnumConstantsShared(Class<E> c) { return c.getEnumConstants(); }
    public Object newArray(Class<?> c, int n) { return Class.newArray(c, n); }
    public long handle(Thread t) { return t.handle(); }
    public long offset(Class<?> c, String n) { return c.fieldOffset(n); }
    public String uncheckedNewStringNoRepl(byte[] b, java.nio.charset.Charset c) { return new String(b, c); }
    public String join(String prefix, String suffix, String delimiter, String[] e, int n) {
        StringBuilder b = new StringBuilder(prefix);
        for (int i = 0; i < n; i++) { if (i > 0) b.append(delimiter); b.append(e[i]); }
        return b.append(suffix).toString();
    }
}
//// jdk/internal/access/SharedSecrets
package jdk.internal.access;
public class SharedSecrets {
    private static final JavaLangAccess lang = new LangAccess();
    public static JavaLangAccess getJavaLangAccess() { return lang; }
    private static JavaUtilCollectionAccess lists;
    public static void setJavaUtilCollectionAccess(JavaUtilCollectionAccess a) { lists = a; }
    public static JavaUtilCollectionAccess getJavaUtilCollectionAccess() { if (lists == null) java.util.CollectionHook.start(); return lists; }
}
//// java/lang/System
package java.lang;
import java.io.*;
public final class System {
    public static final PrintStream out = new PrintStream(1), err = new PrintStream(2);
    public static final InputStream in = new FdInput(0);
    private static class FdInput extends InputStream {
        private final int fd;
        private final byte[] buf = new byte[8192];
        private int at, end;
        FdInput(int fd) { this.fd = fd; }
        private boolean fill() { if (at < end) return true; at = 0; end = System.read(fd, buf, 0, buf.length); return end > 0; }
        public int read() { return fill() ? buf[at++] & 0xff : -1; }
        public int read(byte[] b, int off, int n) { if (n == 0) return 0; if (!fill()) return -1; int k = Math.min(n, end - at); System.arraycopy(buf, at, b, off, k); at += k; return k; }
        public int available() { return end - at; }
    }
    static native int read(int fd, byte[] b, int off, int n);
    static native int open0(String path, int how);
    static native int write0(int fd, byte[] b, int off, int n);
    static native void close0(int fd);
    public static int openFile(String path, int how) { return open0(path, how); }
    public static int readFile(int fd, byte[] b, int off, int n) { return read(fd, b, off, n); }
    public static int writeFile(int fd, byte[] b, int off, int n) { return write0(fd, b, off, n); }
    public static void closeFile(int fd) { close0(fd); }
    public static native long nanoTime();
    public static native long currentTimeMillis();
    public static native int identityHashCode(Object o);
    public static native void arraycopy(Object a, int i, Object b, int j, int n);
    public static native String getenv(String n);
    public static native void gc();
    static native long heap(int k);
    static native int cpus();
    static native String cpu();
    private static native String directory();
    static native void sleep0(long ns);
    private static native void exit0(int c);
    static void flush() { out.flush(); err.flush(); }
    public static native String programDirectory();
    public interface Logger {
        enum Level {
            ALL(Integer.MIN_VALUE), TRACE(400), DEBUG(500), INFO(800), WARNING(900), ERROR(1000), OFF(Integer.MAX_VALUE);
            private final int severity;
            Level(int s) { severity = s; }
            public final String getName() { return name(); }
            public final int getSeverity() { return severity; }
        }
        String getName();
        default boolean isLoggable(Level l) { return l.getSeverity() >= 900; }
        default void log(Level l, String m) { if (isLoggable(l)) err.println(getName() + " " + l + ": " + m); }
        default void log(Level l, java.util.function.Supplier<String> m) { if (isLoggable(l)) log(l, m.get()); }
        default void log(Level l, String m, Throwable t) { if (isLoggable(l)) { log(l, m); if (t != null) t.printStackTrace(); } }
        default void log(Level l, java.util.function.Supplier<String> m, Throwable t) { if (isLoggable(l)) log(l, m.get(), t); }
        default void log(Level l, String m, Object... a) { if (isLoggable(l)) log(l, m + " " + java.util.Arrays.toString(a)); }
        default void log(Level l, java.util.ResourceBundle b, String m, Throwable t) { log(l, m, t); }
        default void log(Level l, java.util.ResourceBundle b, String m, Object... a) { log(l, m, a); }
    }
    public static Logger getLogger(String n) { return () -> n; }
    public static void exit(int c) { Runtime.hooks(); flush(); exit0(c); }
    private static native String open1(String path);
    public static void load(String path) { String e = open1(path); if (e != null) throw new UnsatisfiedLinkError(e); }
    public static void loadLibrary(String n) { load(mapLibraryName(n)); }
    public static String mapLibraryName(String n) { return "lib" + n + ".so"; }
    private static java.util.Properties props;
    public static java.util.Properties getProperties() {
        if (props == null) {
            props = new java.util.Properties();
            String all = getenv("JAVA_OPTIONS");  // such as -Da=b -Dc, or one on each line
            if (all != null) for (String s : all.indexOf('\n') >= 0 ? all.split("\n") : all.trim().split(" ")) if (s.startsWith("-D")) define(s);
        }
        return props;
    }
    private static void define(String s) { int i = s.indexOf('='); if (i < 0) props.setProperty(s.substring(2), ""); else props.setProperty(s.substring(2, i), s.substring(i + 1)); }
    public static String setProperty(String k, String v) { return (String) getProperties().setProperty(k, v); }
    public static String clearProperty(String k) { return (String) getProperties().remove(k); }
    public static java.util.Map<String, String> getenv() { return java.util.Map.of(); }
    public static String lineSeparator() { return "\n"; }
    public static String getProperty(String k) {
        String given = getProperties().getProperty(k);
        if (given != null) return given;
        return switch (k) {
            case "line.separator" -> "\n";
            case "file.separator" -> "/";
            case "path.separator" -> ":";
            case "os.name" -> "Linux";
            case "os.arch" -> cpu();
            case "os.version" -> "6";
            case "java.version", "java.specification.version" -> "25";
            case "java.vendor" -> "FTLC";
            case "java.vm.name" -> "FTLC ahead of time";
            case "user.dir" -> directory();
            case "java.home" -> "/";
            case "user.home" -> getenv("HOME");
            case "user.name" -> getenv("USER");
            case "java.io.tmpdir" -> "/tmp";
            default -> null;
        };
    }
    public static String getProperty(String k, String d) { String s = getProperty(k); return s == null ? d : s; }
}
//// java/lang/Runtime
package java.lang;
public class Runtime {
    private static final Runtime one = new Runtime();
    public static Runtime getRuntime() { return one; }
    public int availableProcessors() { return System.cpus(); }
    public long maxMemory() { return System.heap(0); }
    public long totalMemory() { return System.heap(1); }
    public long freeMemory() { return Math.max(0, System.heap(1) - System.heap(2)); }
    public void gc() { System.gc(); }
    public void exit(int c) { System.exit(c); }
    private static final java.util.ArrayList<Thread> hooks = new java.util.ArrayList<>();
    public void addShutdownHook(Thread t) { hooks.add(t); }
    public boolean removeShutdownHook(Thread t) { return hooks.remove(t); }
    static void hooks() { for (Thread t : hooks) try { t.run(); } catch (Throwable e) {} hooks.clear(); }
    public Process exec(String[] c) throws java.io.IOException { return new ProcessBuilder(c).start(); }
    public void loadLibrary(String n) { System.loadLibrary(n); }
    public void load(String n) { System.load(n); }
}
//// java/lang/IO
package java.lang;
public final class IO {
    private static java.io.BufferedReader in;
    public static void println(Object o) { System.out.println(o); }
    public static void println() { System.out.println(); }
    public static void print(Object o) { System.out.print(o); }
    public static String readln() {
        try { if (in == null) in = new java.io.BufferedReader(new java.io.InputStreamReader(System.in)); return in.readLine(); }
        catch (java.io.IOException e) { throw new RuntimeException(e); }
    }
    public static String readln(String prompt) { print(prompt); System.out.flush(); return readln(); }
}
//// java/io/PrintStream
package java.io;
public class PrintStream extends OutputStream {
    private final int fd;
    private final OutputStream to;
    public PrintStream(int fd) { this.fd = fd; to = null; }
    public PrintStream(OutputStream o) { fd = -1; to = o; }
    public PrintStream(OutputStream o, boolean flush) { this(o); }
    public PrintStream(OutputStream o, boolean flush, java.nio.charset.Charset c) { this(o); }
    private static native void put(int fd, String s);
    private static native void bytes(int fd, byte[] b, int off, int n);
    private static native void flush0(int fd);
    private void text(String s) {
        if (to == null) put(fd, s);
        else try { to.write(s.getBytes()); } catch (IOException e) {}
    }
    public void write(int b) { write(new byte[] {(byte) b}, 0, 1); }
    public void write(byte[] b) { write(b, 0, b.length); }
    public void write(byte[] b, int off, int n) {
        java.util.Objects.checkFromIndexSize(off, n, b.length);
        if (to == null) bytes(fd, b, off, n);
        else try { to.write(b, off, n); } catch (IOException e) {}
    }
    public void flush() { if (to == null) flush0(fd); }
    public void close() { flush(); }
    public boolean checkError() { return false; }
    public void print(String s) { text(String.valueOf(s)); }
    public void print(Object o) { text(String.valueOf(o)); }
    public void print(char[] c) { text(String.valueOf(c)); }
    public void print(boolean b) { text(String.valueOf(b)); }
    public void print(char b) { text(String.valueOf(b)); }
    public void print(int b) { text(String.valueOf(b)); }
    public void print(long b) { text(String.valueOf(b)); }
    public void print(float b) { text(String.valueOf(b)); }
    public void print(double b) { text(String.valueOf(b)); }
    public void println() { text("\n"); }
    public void println(String s) { text(s + "\n"); }
    public void println(Object o) { text(String.valueOf(o) + "\n"); }
    public void println(char[] c) { text(String.valueOf(c) + "\n"); }
    public void println(boolean b) { text(b + "\n"); }
    public void println(char b) { text(b + "\n"); }
    public void println(int b) { text(b + "\n"); }
    public void println(long b) { text(b + "\n"); }
    public void println(float b) { text(b + "\n"); }
    public void println(double b) { text(b + "\n"); }
    public PrintStream printf(String f, Object... a) { text(String.format(f, a)); return this; }
    public PrintStream printf(java.util.Locale l, String f, Object... a) { text(String.format(f, a)); return this; }
    public PrintStream format(String f, Object... a) { text(String.format(f, a)); return this; }
    public PrintStream append(CharSequence s) { print(String.valueOf(s)); return this; }
    public PrintStream append(char c) { print(c); return this; }
}
//// java/io/InputStreamReader
package java.io;
public class InputStreamReader extends Reader {
    private final InputStream in;
    private char low;
    public InputStreamReader(InputStream in) { this.in = in; }
    public InputStreamReader(InputStream in, String c) { this(in, java.nio.charset.Charset.forName(c)); }
    public InputStreamReader(InputStream in, java.nio.charset.Charset c) { this.in = in; }
    public int read() throws IOException {
        if (low != 0) { char c = low; low = 0; return c; }
        int c = in.read();
        if (c < 0x80) return c;
        int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (n == 0) return 0xfffd;
        int v = c & (0x3f >> n);
        while (n-- > 0) { int b = in.read(); if (b < 0) return 0xfffd; v = v << 6 | b & 0x3f; }
        if (v < 0x10000) return v;
        low = Character.lowSurrogate(v);
        return Character.highSurrogate(v);
    }
    public int read(char[] b, int off, int n) throws IOException { int k = 0; for (; k < n; k++) { int c = read(); if (c < 0) return k == 0 ? -1 : k; b[off + k] = (char) c; if (c == 10) { k++; break; } } return k; }
    public boolean ready() throws IOException { return in.available() > 0; }
    public void close() throws IOException { in.close(); }
}
//// java/io/BufferedReader
package java.io;
public class BufferedReader extends Reader {
    private final Reader in;
    private boolean cr;
    public BufferedReader(Reader in) { this.in = in; }
    public BufferedReader(Reader in, int n) { this.in = in; }
    public int read() throws IOException { int c = in.read(); if (cr && c == 10) c = in.read(); cr = false; return c; }
    public int read(char[] b, int off, int n) throws IOException { int k = 0; for (; k < n; k++) { int c = read(); if (c < 0) return k == 0 ? -1 : k; b[off + k] = (char) c; } return k; }
    public String readLine() throws IOException {
        int c = read();
        if (c < 0) return null;
        StringBuilder b = new StringBuilder();
        for (; c >= 0 && c != 10 && c != 13; c = in.read()) b.append((char) c);
        cr = c == 13;
        return b.toString();
    }
    public java.util.stream.Stream<String> lines() {
        java.util.ArrayList<String> l = new java.util.ArrayList<>();
        try { for (String s; (s = readLine()) != null; ) l.add(s); } catch (IOException e) { throw new UncheckedIOException(e); }
        return l.stream();
    }
    public boolean ready() throws IOException { return in.ready(); }
    public void close() throws IOException { in.close(); }
}
//// java/io/FileInputStream
package java.io;
public class FileInputStream extends InputStream {
    private int fd;
    public FileInputStream(File f) throws FileNotFoundException { this(f.getPath()); }
    public FileInputStream(String path) throws FileNotFoundException { fd = System.openFile(path, 0); if (fd < 0) throw new FileNotFoundException(path + " (No such file or directory)"); }
    public int read() throws IOException { byte[] b = new byte[1]; return read(b, 0, 1) < 1 ? -1 : b[0] & 0xff; }
    public int read(byte[] b, int off, int n) throws IOException { if (n == 0) return 0; int k = System.readFile(fd, b, off, n); return k <= 0 ? -1 : k; }
    public void close() { if (fd >= 0) System.closeFile(fd); fd = -1; }
}
//// java/io/FileOutputStream
package java.io;
public class FileOutputStream extends OutputStream {
    private int fd;
    public FileOutputStream(File f) throws FileNotFoundException { this(f.getPath(), false); }
    public FileOutputStream(File f, boolean append) throws FileNotFoundException { this(f.getPath(), append); }
    public FileOutputStream(String path) throws FileNotFoundException { this(path, false); }
    public FileOutputStream(String path, boolean append) throws FileNotFoundException { fd = System.openFile(path, append ? 2 : 1); if (fd < 0) throw new FileNotFoundException(path); }
    public void write(int b) throws IOException { write(new byte[] {(byte) b}, 0, 1); }
    public void write(byte[] b, int off, int n) throws IOException { while (n > 0) { int k = System.writeFile(fd, b, off, n); if (k <= 0) throw new IOException("write failed"); off += k; n -= k; } }
    public void close() { if (fd >= 0) System.closeFile(fd); fd = -1; }
}
//// java/lang/Throwable
package java.lang;
public class Throwable implements java.io.Serializable {
    private String message;
    private Throwable cause = this;
    private java.util.ArrayList<Throwable> suppressed;
    public Throwable() {}
    public Throwable(String m) { message = m; }
    public Throwable(String m, Throwable c) { message = m; cause = c; }
    public Throwable(Throwable c) { message = c == null ? null : c.toString(); cause = c; }
    protected Throwable(String m, Throwable c, boolean s, boolean w) { message = m; cause = c; }
    public String getMessage() { return message; }
    public String getLocalizedMessage() { return getMessage(); }
    public Throwable getCause() { return cause == this ? null : cause; }
    public Throwable initCause(Throwable c) { cause = c; return this; }
    public Throwable fillInStackTrace() { return this; }
    public StackTraceElement[] getStackTrace() { return new StackTraceElement[0]; }
    public void setStackTrace(StackTraceElement[] s) {}
    public final void addSuppressed(Throwable t) { if (suppressed == null) suppressed = new java.util.ArrayList<>(); suppressed.add(t); }
    public final Throwable[] getSuppressed() { Throwable[] r = new Throwable[suppressed == null ? 0 : suppressed.size()]; for (int i = 0; i < r.length; i++) r[i] = suppressed.get(i); return r; }
    public String toString() { String m = getLocalizedMessage(); return m == null ? getClass().getName() : getClass().getName() + ": " + m; }
    public void printStackTrace() { printStackTrace(System.err); }
    public void printStackTrace(java.io.PrintStream s) { s.println(this); for (Throwable t : getSuppressed()) s.println("\tSuppressed: " + t); for (Throwable c = getCause(); c != null; c = c.getCause()) s.println("Caused by: " + c); }
    static void uncaught(Throwable t) { System.out.flush(); System.err.print("Exception in thread \"main\" "); t.printStackTrace(); }
}
//// java/lang/StackTraceElement
package java.lang;
public final class StackTraceElement implements java.io.Serializable {
    public String getMethodName() { return ""; }
    public String getClassName() { return ""; }
    public int getLineNumber() { return -1; }
}
//// java/lang/NullPointerException
package java.lang;
public class NullPointerException extends RuntimeException {
    public NullPointerException() {}
    public NullPointerException(String s) { super(s); }
}
//// java/lang/NumberFormatException
package java.lang;
public class NumberFormatException extends IllegalArgumentException {
    public NumberFormatException() {}
    public NumberFormatException(String s) { super(s); }
    static NumberFormatException forInputString(String s, int r) { return new NumberFormatException("For input string: \"" + s + "\"" + (r == 10 ? "" : " under radix " + r)); }
}
//// java/lang/Record
package java.lang;
public abstract class Record {
    protected Record() {}
}
//// java/util/DualPivotQuicksort
package java.util;
final class DualPivotQuicksort {
    private static native void sortI(int[] a, int lo, int hi);
    static void sort(int[] a, int parallelism, int lo, int hi) { sortI(a, lo, hi); }
    static void sort(int[] a, int lo, int hi) { sortI(a, lo, hi); }
    private static native void sortL(long[] a, int lo, int hi);
    static void sort(long[] a, int parallelism, int lo, int hi) { sortL(a, lo, hi); }
    static void sort(long[] a, int lo, int hi) { sortL(a, lo, hi); }
    private static native void sortS(short[] a, int lo, int hi);
    static void sort(short[] a, int parallelism, int lo, int hi) { sortS(a, lo, hi); }
    static void sort(short[] a, int lo, int hi) { sortS(a, lo, hi); }
    private static native void sortC(char[] a, int lo, int hi);
    static void sort(char[] a, int parallelism, int lo, int hi) { sortC(a, lo, hi); }
    static void sort(char[] a, int lo, int hi) { sortC(a, lo, hi); }
    private static native void sortB(byte[] a, int lo, int hi);
    static void sort(byte[] a, int parallelism, int lo, int hi) { sortB(a, lo, hi); }
    static void sort(byte[] a, int lo, int hi) { sortB(a, lo, hi); }
    private static native void sortF(float[] a, int lo, int hi);
    static void sort(float[] a, int parallelism, int lo, int hi) { sortF(a, lo, hi); }
    static void sort(float[] a, int lo, int hi) { sortF(a, lo, hi); }
    private static native void sortD(double[] a, int lo, int hi);
    static void sort(double[] a, int parallelism, int lo, int hi) { sortD(a, lo, hi); }
    static void sort(double[] a, int lo, int hi) { sortD(a, lo, hi); }
}
//// jdk/internal/util/ArraysSupport
package jdk.internal.util;
public class ArraysSupport {
    public static final int SOFT_MAX_ARRAY_LENGTH = Integer.MAX_VALUE - 8;
    public static int newLength(int old, int min, int pref) { int n = old + Math.max(min, pref); return n > 0 && n <= SOFT_MAX_ARRAY_LENGTH ? n : hugeLength(old, min); }
    private static int hugeLength(int old, int min) { int n = old + min; if (n < 0) throw new OutOfMemoryError("Required length exceeds implementation limit"); return Math.max(n, SOFT_MAX_ARRAY_LENGTH); }
    public static int mismatch(int[] a, int[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(int[] a, int i, int[] b, int j, int n) { for (int k = 0; k < n; k++) if (a[i + k] != b[j + k]) return k; return -1; }
    public static int mismatch(long[] a, long[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(long[] a, int i, long[] b, int j, int n) { for (int k = 0; k < n; k++) if (a[i + k] != b[j + k]) return k; return -1; }
    public static int mismatch(short[] a, short[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(short[] a, int i, short[] b, int j, int n) { for (int k = 0; k < n; k++) if (a[i + k] != b[j + k]) return k; return -1; }
    public static int mismatch(char[] a, char[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(char[] a, int i, char[] b, int j, int n) { for (int k = 0; k < n; k++) if (a[i + k] != b[j + k]) return k; return -1; }
    public static int mismatch(byte[] a, byte[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(byte[] a, int i, byte[] b, int j, int n) { for (int k = 0; k < n; k++) if (a[i + k] != b[j + k]) return k; return -1; }
    public static int mismatch(float[] a, float[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(float[] a, int i, float[] b, int j, int n) { for (int k = 0; k < n; k++) if (Float.floatToIntBits(a[i + k]) != Float.floatToIntBits(b[j + k])) return k; return -1; }
    public static int mismatch(double[] a, double[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(double[] a, int i, double[] b, int j, int n) { for (int k = 0; k < n; k++) if (Double.doubleToLongBits(a[i + k]) != Double.doubleToLongBits(b[j + k])) return k; return -1; }
    public static int mismatch(boolean[] a, boolean[] b, int n) { return mismatch(a, 0, b, 0, n); }
    public static int mismatch(boolean[] a, int i, boolean[] b, int j, int n) { for (int k = 0; k < n; k++) if (a[i + k] != b[j + k]) return k; return -1; }
    public static int hashCode(int[] a, int from, int n, int h) { for (int i = from; i < from + n; i++) h = 31 * h + a[i]; return h; }
    public static int hashCode(int[] a) { return a == null ? 0 : hashCode(a, 0, a.length, 1); }
    public static int hashCode(short[] a, int from, int n, int h) { for (int i = from; i < from + n; i++) h = 31 * h + a[i]; return h; }
    public static int hashCode(short[] a) { return a == null ? 0 : hashCode(a, 0, a.length, 1); }
    public static int hashCode(char[] a, int from, int n, int h) { for (int i = from; i < from + n; i++) h = 31 * h + a[i]; return h; }
    public static int hashCode(char[] a) { return a == null ? 0 : hashCode(a, 0, a.length, 1); }
    public static int hashCode(byte[] a, int from, int n, int h) { for (int i = from; i < from + n; i++) h = 31 * h + a[i]; return h; }
    public static int hashCode(byte[] a) { return a == null ? 0 : hashCode(a, 0, a.length, 1); }
    public static int hashCode(Object[] a, int from, int n, int h) { for (int i = from; i < from + n; i++) h = 31 * h + java.util.Objects.hashCode(a[i]); return h; }
    public static int hashCodeOfUnsigned(byte[] a, int from, int n, int h) { for (int i = from; i < from + n; i++) h = 31 * h + (a[i] & 0xff); return h; }
    public static <T> T[] reverse(T[] a) { for (int i = 0, j = a.length - 1; i < j; i++, j--) { T t = a[i]; a[i] = a[j]; a[j] = t; } return a; }
    public static <T> T[] toArrayReversed(java.util.Collection<?> c, T[] a) { return reverse(c.toArray(a)); }
}
//// jdk/internal/util/Preconditions
package jdk.internal.util;
import java.util.function.BiFunction;
public class Preconditions {
    public static final BiFunction<String, java.util.List<Number>, IndexOutOfBoundsException> IOOBE_FORMATTER = null, SIOOBE_FORMATTER = null, AIOOBE_FORMATTER = null;
    private static IndexOutOfBoundsException bad(String s) { return new IndexOutOfBoundsException(s); }
    public static <X extends RuntimeException> int checkIndex(int i, int n, BiFunction<String, java.util.List<Number>, X> f) { if (i < 0 || i >= n) throw bad("Index " + i + " out of bounds for length " + n); return i; }
    public static <X extends RuntimeException> long checkIndex(long i, long n, BiFunction<String, java.util.List<Number>, X> f) { if (i < 0 || i >= n) throw bad("Index " + i + " out of bounds for length " + n); return i; }
    public static <X extends RuntimeException> int checkFromToIndex(int a, int b, int n, BiFunction<String, java.util.List<Number>, X> f) { if (a < 0 || a > b || b > n) throw bad("Range [" + a + ", " + b + ") out of bounds for length " + n); return a; }
    public static <X extends RuntimeException> int checkFromIndexSize(int a, int k, int n, BiFunction<String, java.util.List<Number>, X> f) { if ((n | a | k) < 0 || k > n - a) throw bad("Range [" + a + ", " + a + " + " + k + ") out of bounds for length " + n); return a; }
    public static <X extends RuntimeException> long checkFromToIndex(long a, long b, long n, BiFunction<String, java.util.List<Number>, X> f) { if (a < 0 || a > b || b > n) throw bad("Range [" + a + ", " + b + ") out of bounds for length " + n); return a; }
    public static <X extends RuntimeException> long checkFromIndexSize(long a, long k, long n, BiFunction<String, java.util.List<Number>, X> f) { if ((n | a | k) < 0 || k > n - a) throw bad("Range [" + a + ", " + a + " + " + k + ") out of bounds for length " + n); return a; }
}
//// java/util/Random
package java.util;
import java.util.stream.*;
public class Random implements java.util.random.RandomGenerator, java.io.Serializable {
    private long seed;
    private double next;
    private boolean have;
    private static long unique = 8682522807148012L;
    public Random() { this((unique *= 1181783497276652981L) ^ System.nanoTime()); }
    public Random(long s) { setSeed(s); }
    public void setSeed(long s) { seed = (s ^ 0x5DEECE66DL) & ((1L << 48) - 1); have = false; }
    protected int next(int bits) { seed = (seed * 0x5DEECE66DL + 0xBL) & ((1L << 48) - 1); return (int) (seed >>> (48 - bits)); }
    public void nextBytes(byte[] b) { for (int i = 0; i < b.length; ) for (int r = nextInt(), n = Math.min(b.length - i, 4); n-- > 0; r >>= 8) b[i++] = (byte) r; }
    public int nextInt() { return next(32); }
    public int nextInt(int n) {
        if (n <= 0) throw new IllegalArgumentException("bound must be positive");
        int r = next(31), m = n - 1;
        if ((n & m) == 0) return (int) ((n * (long) r) >> 31);
        for (int u = r; u - (r = u % n) + m < 0; u = next(31)) ;
        return r;
    }
    public int nextInt(int a, int b) {
        if (a >= b) throw new IllegalArgumentException("bound must be greater than origin");
        int r = nextInt(), n = b - a, m = n - 1;
        if ((n & m) == 0) return (r & m) + a;
        if (n > 0) { for (int u = r >>> 1; u + m - (r = u % n) < 0; u = nextInt() >>> 1) ; return r + a; }
        while (r < a || r >= b) r = nextInt();
        return r;
    }
    public long nextLong() { return ((long) next(32) << 32) + next(32); }
    public boolean nextBoolean() { return next(1) != 0; }
    public float nextFloat() { return next(24) * 0x1.0p-24f; }
    public double nextDouble() { return (((long) next(26) << 27) + next(27)) * 0x1.0p-53; }
    public double nextGaussian() {
        if (have) { have = false; return next; }
        double a, b, s;
        do { a = 2 * nextDouble() - 1; b = 2 * nextDouble() - 1; s = a * a + b * b; } while (s >= 1 || s == 0);
        double m = Math.sqrt(-2 * Math.log(s) / s);
        next = b * m; have = true;
        return a * m;
    }
    public IntStream ints(long n) { return IntStream.generate(this::nextInt).limit(n); }
    public IntStream ints(long n, int a, int b) { return IntStream.generate(() -> nextInt(a, b)).limit(n); }
    public DoubleStream doubles(long n) { return DoubleStream.generate(this::nextDouble).limit(n); }
}
//// java/util/concurrent/atomic/AtomicInteger
package java.util.concurrent.atomic;
import java.util.function.*;
public class AtomicInteger extends Number {
    private int value;
    public AtomicInteger() {}
    public AtomicInteger(int v) { value = v; }
    public final int get() { return value; }
    public final void set(int v) { value = v; }
    public final void lazySet(int v) { value = v; }
    public final int getAndSet(int v) { int o = value; value = v; return o; }
    public final boolean compareAndSet(int a, int b) { if (value != a) return false; value = b; return true; }
    public final int getAndIncrement() { return value++; }
    public final int getAndDecrement() { return value--; }
    public final int getAndAdd(int d) { int o = value; value += d; return o; }
    public final int incrementAndGet() { return ++value; }
    public final int decrementAndGet() { return --value; }
    public final int addAndGet(int d) { return value += d; }
    public final int updateAndGet(IntUnaryOperator f) { for (;;) { int o = value, n = f.applyAsInt(o); if (compareAndSet(o, n)) return n; } }
    public final int getAndUpdate(IntUnaryOperator f) { for (;;) { int o = value; if (compareAndSet(o, f.applyAsInt(o))) return o; } }
    public final int accumulateAndGet(int x, IntBinaryOperator f) { for (;;) { int o = value, n = f.applyAsInt(o, x); if (compareAndSet(o, n)) return n; } }
    public String toString() { return String.valueOf(value); }
    public int intValue() { return (int) value; }
    public long longValue() { return value; }
    public float floatValue() { return value; }
    public double doubleValue() { return value; }
}
//// java/util/concurrent/atomic/AtomicLong
package java.util.concurrent.atomic;
import java.util.function.*;
public class AtomicLong extends Number {
    private long value;
    public AtomicLong() {}
    public AtomicLong(long v) { value = v; }
    public final long get() { return value; }
    public final void set(long v) { value = v; }
    public final void lazySet(long v) { value = v; }
    public final long getAndSet(long v) { long o = value; value = v; return o; }
    public final boolean compareAndSet(long a, long b) { if (value != a) return false; value = b; return true; }
    public final long getAndIncrement() { return value++; }
    public final long getAndDecrement() { return value--; }
    public final long getAndAdd(long d) { long o = value; value += d; return o; }
    public final long incrementAndGet() { return ++value; }
    public final long decrementAndGet() { return --value; }
    public final long addAndGet(long d) { return value += d; }
    public final long updateAndGet(LongUnaryOperator f) { for (;;) { long o = value, n = f.applyAsLong(o); if (compareAndSet(o, n)) return n; } }
    public final long getAndUpdate(LongUnaryOperator f) { for (;;) { long o = value; if (compareAndSet(o, f.applyAsLong(o))) return o; } }
    public final long accumulateAndGet(long x, LongBinaryOperator f) { for (;;) { long o = value, n = f.applyAsLong(o, x); if (compareAndSet(o, n)) return n; } }
    public String toString() { return String.valueOf(value); }
    public int intValue() { return (int) value; }
    public long longValue() { return value; }
    public float floatValue() { return value; }
    public double doubleValue() { return value; }
}
//// java/util/concurrent/atomic/AtomicBoolean
package java.util.concurrent.atomic;
public class AtomicBoolean {
    private boolean value;
    public AtomicBoolean() {}
    public AtomicBoolean(boolean v) { value = v; }
    public final boolean get() { return value; }
    public final void set(boolean v) { value = v; }
    public final boolean getAndSet(boolean v) { boolean o = value; value = v; return o; }
    public final boolean compareAndSet(boolean a, boolean b) { if (value != a) return false; value = b; return true; }
    public String toString() { return String.valueOf(value); }
}
//// java/util/concurrent/atomic/AtomicReference
package java.util.concurrent.atomic;
import java.util.function.*;
public class AtomicReference<V> {
    private V value;
    public AtomicReference() {}
    public AtomicReference(V v) { value = v; }
    public final V get() { return value; }
    public final void set(V v) { value = v; }
    public final V getAndSet(V v) { V o = value; value = v; return o; }
    public final boolean compareAndSet(V a, V b) { if (value != a) return false; value = b; return true; }
    public final V updateAndGet(UnaryOperator<V> f) { for (;;) { V o = value, n = f.apply(o); if (compareAndSet(o, n)) return n; } }
    public final V getAndUpdate(UnaryOperator<V> f) { for (;;) { V o = value; if (compareAndSet(o, f.apply(o))) return o; } }
    public String toString() { return String.valueOf(value); }
}
//// patch java/util/HashMap
static Class<?> comparableClassFor(Object x) { return x instanceof Comparable ? x.getClass() : null; }
static int compareComparables(Class<?> k, Object a, Object b) { return b == null || b.getClass() != k ? 0 : ((Comparable) a).compareTo(b); }
//// java/lang/Error
package java.lang;
public class Error extends Throwable {
    public Error() {}
    public Error(String s) { super(s); }
    public Error(String s, Throwable c) { super(s, c); }
    public Error(Throwable c) { super(c); }
    protected Error(String s, Throwable c, boolean a, boolean b) { super(s, c, a, b); }
}
//// patch java/util/stream/AbstractPipeline
public final boolean isParallel() { return false; }
//// patch java/util/stream/Tripwire
static final boolean ENABLED = false;
//// java/io/ObjectInputStream
package java.io;
public class ObjectInputStream extends InputStream {
    private static RuntimeException no() { return new UnsupportedOperationException("serialization is not in programs compiled ahead of time by FTLC"); }
    public int read() { throw no(); }
    public Object readObject() throws IOException, ClassNotFoundException { throw no(); }
    public void defaultReadObject() throws IOException, ClassNotFoundException { throw no(); }
    public int readInt() throws IOException { throw no(); }
    public boolean readBoolean() throws IOException { throw no(); }
}
//// java/io/ObjectOutputStream
package java.io;
public class ObjectOutputStream extends OutputStream {
    private static RuntimeException no() { return new UnsupportedOperationException("serialization is not in programs compiled ahead of time by FTLC"); }
    public void write(int b) { throw no(); }
    public void writeObject(Object o) throws IOException { throw no(); }
    public void defaultWriteObject() throws IOException { throw no(); }
    public void writeInt(int i) throws IOException { throw no(); }
    public void writeBoolean(boolean i) throws IOException { throw no(); }
}
//// jdk/internal/util/regex/Grapheme
package jdk.internal.util.regex;
public final class Grapheme {
    public static int nextBoundary(CharSequence s, int i, int end) { return i + Character.charCount(Character.codePointAt(s, i)); }
    public static boolean isBoundary(int a, int b) { return true; }
    public static boolean isExcludedSpacingMark(int c) { return false; }
}
//// jdk/internal/util/regex/CaseFolding
package jdk.internal.util.regex;
public final class CaseFolding {
    public static int[] getClassRangeClosingCharacters(int a, int b) { return new int[0]; }
}
//// java/text/Normalizer
package java.text;
public final class Normalizer {
    public enum Form { NFD, NFC, NFKD, NFKC }
    public static String normalize(CharSequence s, Form f) { return s.toString(); }
}
//// java/util/regex/CharPredicates
package java.util.regex;
import java.util.regex.Pattern.CharPredicate;
import java.util.regex.Pattern.BmpCharPredicate;
class CharPredicates {
    static CharPredicate DIGIT() { return Character::isDigit; }
    static CharPredicate WHITE_SPACE() { return Character::isWhitespace; }
    static CharPredicate WORD() { return c -> Character.isLetterOrDigit(c) || c == '_'; }
    static BmpCharPredicate ASCII_DIGIT() { return c -> c >= '0' && c <= '9'; }
    static BmpCharPredicate ASCII_WORD() { return c -> c < 128 && (Character.isLetterOrDigit(c) || c == '_'); }
    static BmpCharPredicate ASCII_SPACE() { return c -> c == ' ' || c >= 9 && c <= 13; }
    static CharPredicate forUnicodeScript(String n) { return null; }
    static CharPredicate forUnicodeBlock(String n) { return null; }
    static CharPredicate forUnicodeProperty(String n, boolean ic) { return forProperty(n, ic); }
    static CharPredicate forPOSIXName(String n, boolean ic) { return forProperty(n, ic); }
    static CharPredicate forProperty(String n, boolean ic) {
        return switch (n) {
            case "Lower" -> c -> c >= 'a' && c <= 'z' || ic && c >= 'A' && c <= 'Z';
            case "Upper" -> c -> c >= 'A' && c <= 'Z' || ic && c >= 'a' && c <= 'z';
            case "ASCII" -> c -> c < 128;
            case "Alpha" -> c -> c < 128 && Character.isLetter(c);
            case "Digit" -> c -> c >= '0' && c <= '9';
            case "Alnum" -> c -> c < 128 && Character.isLetterOrDigit(c);
            case "Punct" -> c -> c > 32 && c < 127 && !Character.isLetterOrDigit(c);
            case "Graph" -> c -> c > 32 && c < 127;
            case "Print" -> c -> c >= 32 && c < 127;
            case "Blank" -> c -> c == ' ' || c == 9;
            case "Cntrl" -> c -> c < 32 || c == 127;
            case "XDigit" -> c -> Character.digit(c, 16) >= 0;
            case "Space" -> c -> c == ' ' || c >= 9 && c <= 13;
            case "L", "Alphabetic", "ALPHABETIC" -> Character::isLetter;
            case "Lu", "Uppercase", "UPPERCASE" -> Character::isUpperCase;
            case "Ll", "Lowercase", "LOWERCASE" -> Character::isLowerCase;
            case "N", "Nd" -> Character::isDigit;
            case "javaLowerCase" -> Character::isLowerCase;
            case "javaUpperCase" -> Character::isUpperCase;
            case "javaWhitespace" -> Character::isWhitespace;
            default -> null;
        };
    }
}
//// sun/text/Normalizer
package sun.text;
public final class Normalizer { public static int getCombiningClass(int c) { return 0; } }
//// jdk/internal/misc/CDS
package jdk.internal.misc;
public class CDS {
    public static void initializeFromArchive(Class<?> c) {}
    public static long getRandomSeedForDumping() { return 0; }
    public static boolean isDumpingArchive() { return false; }
}
//// patch java/util/stream/Nodes
public static <T> Node<T> flatten(Node<T> node, IntFunction<T[]> generator) {
    if (node.getChildCount() == 0) return node;
    T[] a = generator.apply((int) node.count());
    node.copyInto(a, 0);
    return node(a);
}
public static Node.OfInt flattenInt(Node.OfInt node) { if (node.getChildCount() == 0) return node; int[] a = new int[(int) node.count()]; node.copyInto(a, 0); return node(a); }
public static Node.OfLong flattenLong(Node.OfLong node) { if (node.getChildCount() == 0) return node; long[] a = new long[(int) node.count()]; node.copyInto(a, 0); return node(a); }
public static Node.OfDouble flattenDouble(Node.OfDouble node) { if (node.getChildCount() == 0) return node; double[] a = new double[(int) node.count()]; node.copyInto(a, 0); return node(a); }
//// patch java/util/Tripwire
static final boolean ENABLED = false;
//// java/io/Reader
package java.io;
public abstract class Reader implements Closeable {
    protected Object lock = this;
    public int read() throws IOException { char[] c = new char[1]; return read(c, 0, 1) < 0 ? -1 : c[0]; }
    public int read(char[] b) throws IOException { return read(b, 0, b.length); }
    public abstract int read(char[] b, int off, int n) throws IOException;
    public long skip(long n) throws IOException { long k = 0; while (k < n && read() >= 0) k++; return k; }
    public boolean ready() throws IOException { return false; }
    public boolean markSupported() { return false; }
    public void mark(int n) throws IOException { throw new IOException("mark() not supported"); }
    public void reset() throws IOException { throw new IOException("reset() not supported"); }
    public long transferTo(Writer w) throws IOException { long k = 0; for (int c; (c = read()) >= 0; k++) w.write(c); return k; }
    public String readAllAsString() throws IOException { StringBuilder b = new StringBuilder(); for (int c; (c = read()) >= 0; ) b.append((char) c); return b.toString(); }
    public abstract void close() throws IOException;
    public static Reader of(CharSequence text) {
        java.util.Objects.requireNonNull(text);
        return new Reader() {
            private int next, mark;
            private boolean closed;
            private void open() throws IOException { if (closed) throw new IOException("Stream closed"); }
            public int read() throws IOException { open(); return next < text.length() ? text.charAt(next++) : -1; }
            public int read(char[] b, int off, int n) throws IOException {
                open();
                java.util.Objects.checkFromIndexSize(off, n, b.length);
                if (n == 0) return 0;
                if (next >= text.length()) return -1;
                int k = Math.min(n, text.length() - next);
                for (int i = 0; i < k; i++) b[off + i] = text.charAt(next + i);
                next += k;
                return k;
            }
            public long skip(long n) throws IOException { open(); if (next >= text.length()) return 0; long k = Math.max(-next, Math.min(text.length() - next, n)); next += (int) k; return k; }
            public boolean ready() throws IOException { open(); return true; }
            public boolean markSupported() { return true; }
            public void mark(int limit) throws IOException { if (limit < 0) throw new IllegalArgumentException("Read-ahead limit < 0"); open(); mark = next; }
            public void reset() throws IOException { open(); next = mark; }
            public void close() { closed = true; }
        };
    }
}
//// jdk/internal/access/JavaLangAccess
package jdk.internal.access;
public abstract class JavaLangAccess {
    public abstract <E extends Enum<E>> E[] getEnumConstantsShared(Class<E> c);
    public abstract Object newArray(Class<?> c, int n);
    public abstract long handle(Thread t);
    public int countPositives(byte[] b, int off, int n) { for (int i = 0; i < n; i++) if (b[off + i] < 0) return i; return n; }
    public int uncheckedCountPositives(byte[] b, int off, int n) { return countPositives(b, off, n); }
    public int decodeASCII(byte[] b, int off, char[] d, int at, int n) { int k = countPositives(b, off, n); for (int i = 0; i < k; i++) d[at + i] = (char) b[off + i]; return k; }
    public void uncheckedInflateBytesToChars(byte[] b, int off, char[] d, int at, int n) { for (int i = 0; i < n; i++) d[at + i] = (char) (b[off + i] & 0xff); }
    public abstract long offset(Class<?> c, String field);
    public abstract String uncheckedNewStringNoRepl(byte[] b, java.nio.charset.Charset c);
    public abstract String join(String prefix, String suffix, String delimiter, String[] e, int n);
}
//// java/util/CollectionHook
package java.util;
public class CollectionHook { public static Object start() { return new ImmutableCollections.Access(); } }
//// patch java/math/BigDecimal
public static BigDecimal valueOf(double val) { return new BigDecimal(Double.toString(val)); }
//// java/util/concurrent/atomic/AtomicReferenceArray
package java.util.concurrent.atomic;
public class AtomicReferenceArray<E> {
    private final Object[] a;
    public AtomicReferenceArray(int n) { a = new Object[n]; }
    public final int length() { return a.length; }
    public final E get(int i) { return (E) a[i]; }
    public final E getOpaque(int i) { return (E) a[i]; }
    public final void set(int i, E v) { a[i] = v; }
    public final boolean compareAndSet(int i, E x, E v) { if (a[i] != x) return false; a[i] = v; return true; }
    public final E compareAndExchange(int i, E x, E v) { Object o = a[i]; if (o == x) a[i] = v; return (E) o; }
    public final E getAndSet(int i, E v) { Object o = a[i]; a[i] = v; return (E) o; }
}
//// java/nio/charset/CharacterCodingException
package java.nio.charset;
public class CharacterCodingException extends java.io.IOException { public CharacterCodingException() {} }
//// jdk/internal/misc/Unsafe
package jdk.internal.misc;
public final class Unsafe {
    private static final Unsafe one = new Unsafe();
    public static Unsafe getUnsafe() { return one; }
    public static final long ARRAY_BYTE_BASE_OFFSET = 16;
    public static final int ARRAY_BYTE_INDEX_SCALE = 1;
    public static final long ARRAY_SHORT_BASE_OFFSET = 16;
    public static final int ARRAY_SHORT_INDEX_SCALE = 2;
    public static final long ARRAY_CHAR_BASE_OFFSET = 16;
    public static final int ARRAY_CHAR_INDEX_SCALE = 2;
    public static final long ARRAY_INT_BASE_OFFSET = 16;
    public static final int ARRAY_INT_INDEX_SCALE = 4;
    public static final long ARRAY_LONG_BASE_OFFSET = 16;
    public static final int ARRAY_LONG_INDEX_SCALE = 8;
    public static final long ARRAY_BOOLEAN_BASE_OFFSET = 16;
    public static final int ARRAY_BOOLEAN_INDEX_SCALE = 1;
    public static final long ARRAY_FLOAT_BASE_OFFSET = 16;
    public static final int ARRAY_FLOAT_INDEX_SCALE = 4;
    public static final long ARRAY_DOUBLE_BASE_OFFSET = 16;
    public static final int ARRAY_DOUBLE_INDEX_SCALE = 8;
    public static final long ARRAY_OBJECT_BASE_OFFSET = 16;
    private static native int refSize();
    public static final int ARRAY_OBJECT_INDEX_SCALE = refSize();
    public native byte getByte(Object o, long at);
    public native void putByte(Object o, long at, byte v);
    public native short getShort(Object o, long at);
    public native void putShort(Object o, long at, short v);
    public native char getChar(Object o, long at);
    public native void putChar(Object o, long at, char v);
    public native int getInt(Object o, long at);
    public native void putInt(Object o, long at, int v);
    public native long getLong(Object o, long at);
    public native void putLong(Object o, long at, long v);
    public native boolean getBoolean(Object o, long at);
    public native void putBoolean(Object o, long at, boolean v);
    public native float getFloat(Object o, long at);
    public native void putFloat(Object o, long at, float v);
    public native double getDouble(Object o, long at);
    public native void putDouble(Object o, long at, double v);
    public short getShortUnaligned(Object o, long at) { return getShort(o, at); }
    public void putShortUnaligned(Object o, long at, short v) { putShort(o, at, v); }
    public char getCharUnaligned(Object o, long at) { return getChar(o, at); }
    public void putCharUnaligned(Object o, long at, char v) { putChar(o, at, v); }
    public int getIntUnaligned(Object o, long at) { return getInt(o, at); }
    public void putIntUnaligned(Object o, long at, int v) { putInt(o, at, v); }
    public long getLongUnaligned(Object o, long at) { return getLong(o, at); }
    public void putLongUnaligned(Object o, long at, long v) { putLong(o, at, v); }
    public native boolean casInt(Object o, long at, int a, int b);
    public native boolean casLong(Object o, long at, long a, long b);
    public native boolean casRef(Object o, long at, Object a, Object b);
    public native Object getRef(Object o, long at);
    public native void putRef(Object o, long at, Object v);
    public native long allocateMemory(long n);
    public native void freeMemory(long p);
    native void copy0(Object a, long i, Object b, long j, long n);
    public void copyMemory(Object a, long i, Object b, long j, long n) { copy0(a, i, b, j, n); }
    public void copyMemory(long a, long b, long n) { copy0(null, a, null, b, n); }
    public long objectFieldOffset(Class<?> c, String n) { return jdk.internal.access.SharedSecrets.getJavaLangAccess().offset(c, n); }
    public int arrayBaseOffset(Class<?> c) { return 16; }
    public int arrayIndexScale(Class<?> c) { return c == boolean[].class || c == byte[].class ? 1 : c == short[].class || c == char[].class ? 2 : c == int[].class || c == float[].class ? 4 : c == long[].class || c == double[].class ? 8 : ARRAY_OBJECT_INDEX_SCALE; }
    public void park(boolean abs, long ns) {}
    public boolean compareAndSetInt(Object o, long at, int a, int b) { return casInt(o, at, a, b); }
    public boolean weakCompareAndSetIntPlain(Object o, long at, int a, int b) { return casInt(o, at, a, b); }
    public boolean weakCompareAndSetIntAcquire(Object o, long at, int a, int b) { return casInt(o, at, a, b); }
    public boolean weakCompareAndSetIntRelease(Object o, long at, int a, int b) { return casInt(o, at, a, b); }
    public boolean weakCompareAndSetInt(Object o, long at, int a, int b) { return casInt(o, at, a, b); }
    public int compareAndExchangeInt(Object o, long at, int a, int b) { int v = getInt(o, at); if (v == a) putInt(o, at, b); return v; }
    public int getIntVolatile(Object o, long at) { return getInt(o, at); }
    public int getIntAcquire(Object o, long at) { return getInt(o, at); }
    public int getIntOpaque(Object o, long at) { return getInt(o, at); }
    public void putIntVolatile(Object o, long at, int v) { putInt(o, at, v); }
    public void putIntRelease(Object o, long at, int v) { putInt(o, at, v); }
    public void putIntOpaque(Object o, long at, int v) { putInt(o, at, v); }
    public int getAndSetInt(Object o, long at, int v) { int w = getInt(o, at); putInt(o, at, v); return w; }
    public int getAndAddInt(Object o, long at, int v) { int w = getInt(o, at); putInt(o, at, w + v); return w; }
    public int getAndAddIntRelease(Object o, long at, int v) { int w = getInt(o, at); putInt(o, at, w + v); return w; }
    public int getAndBitwiseAndInt(Object o, long at, int v) { int w = getInt(o, at); putInt(o, at, w & v); return w; }
    public int getAndBitwiseOrInt(Object o, long at, int v) { int w = getInt(o, at); putInt(o, at, w | v); return w; }
    public int getAndBitwiseAndIntRelease(Object o, long at, int v) { int w = getInt(o, at); putInt(o, at, w & v); return w; }
    public int getAndBitwiseOrIntRelease(Object o, long at, int v) { int w = getInt(o, at); putInt(o, at, w | v); return w; }
    public boolean compareAndSetLong(Object o, long at, long a, long b) { return casLong(o, at, a, b); }
    public boolean weakCompareAndSetLongPlain(Object o, long at, long a, long b) { return casLong(o, at, a, b); }
    public boolean weakCompareAndSetLongAcquire(Object o, long at, long a, long b) { return casLong(o, at, a, b); }
    public boolean weakCompareAndSetLongRelease(Object o, long at, long a, long b) { return casLong(o, at, a, b); }
    public boolean weakCompareAndSetLong(Object o, long at, long a, long b) { return casLong(o, at, a, b); }
    public long compareAndExchangeLong(Object o, long at, long a, long b) { long v = getLong(o, at); if (v == a) putLong(o, at, b); return v; }
    public long getLongVolatile(Object o, long at) { return getLong(o, at); }
    public long getLongAcquire(Object o, long at) { return getLong(o, at); }
    public long getLongOpaque(Object o, long at) { return getLong(o, at); }
    public void putLongVolatile(Object o, long at, long v) { putLong(o, at, v); }
    public void putLongRelease(Object o, long at, long v) { putLong(o, at, v); }
    public void putLongOpaque(Object o, long at, long v) { putLong(o, at, v); }
    public long getAndSetLong(Object o, long at, long v) { long w = getLong(o, at); putLong(o, at, v); return w; }
    public long getAndAddLong(Object o, long at, long v) { long w = getLong(o, at); putLong(o, at, w + v); return w; }
    public long getAndAddLongRelease(Object o, long at, long v) { long w = getLong(o, at); putLong(o, at, w + v); return w; }
    public long getAndBitwiseAndLong(Object o, long at, long v) { long w = getLong(o, at); putLong(o, at, w & v); return w; }
    public long getAndBitwiseOrLong(Object o, long at, long v) { long w = getLong(o, at); putLong(o, at, w | v); return w; }
    public long getAndBitwiseAndLongRelease(Object o, long at, long v) { long w = getLong(o, at); putLong(o, at, w & v); return w; }
    public long getAndBitwiseOrLongRelease(Object o, long at, long v) { long w = getLong(o, at); putLong(o, at, w | v); return w; }
    public boolean compareAndSetReference(Object o, long at, Object a, Object b) { return casRef(o, at, a, b); }
    public boolean weakCompareAndSetReferencePlain(Object o, long at, Object a, Object b) { return casRef(o, at, a, b); }
    public boolean weakCompareAndSetReferenceAcquire(Object o, long at, Object a, Object b) { return casRef(o, at, a, b); }
    public boolean weakCompareAndSetReferenceRelease(Object o, long at, Object a, Object b) { return casRef(o, at, a, b); }
    public boolean weakCompareAndSetReference(Object o, long at, Object a, Object b) { return casRef(o, at, a, b); }
    public Object compareAndExchangeReference(Object o, long at, Object a, Object b) { Object v = getRef(o, at); if (v == a) putRef(o, at, b); return v; }
    public Object getReferenceVolatile(Object o, long at) { return getRef(o, at); }
    public Object getReferenceAcquire(Object o, long at) { return getRef(o, at); }
    public Object getReferenceOpaque(Object o, long at) { return getRef(o, at); }
    public void putReferenceVolatile(Object o, long at, Object v) { putRef(o, at, v); }
    public void putReferenceRelease(Object o, long at, Object v) { putRef(o, at, v); }
    public void putReferenceOpaque(Object o, long at, Object v) { putRef(o, at, v); }
    public Object getAndSetReference(Object o, long at, Object v) { Object w = getRef(o, at); putRef(o, at, v); return w; }
    public Object getReference(Object o, long at) { return getRef(o, at); }
    public void putReference(Object o, long at, Object v) { putRef(o, at, v); }
    public boolean isBigEndian() { return false; }
    public void storeFence() {}
    public void fullFence() {}
    public void loadFence() {}
}
//// java/util/concurrent/ForkJoinTask
package java.util.concurrent;
public abstract class ForkJoinTask<V> {
    private boolean done;
    public abstract V getRawResult();
    protected abstract void setRawResult(V v);
    protected abstract boolean exec();
    private void once() { if (!done) { done = true; exec(); } }
    public final ForkJoinTask<V> fork() { once(); return this; }
    public final V join() { once(); return getRawResult(); }
    public final V invoke() { once(); return getRawResult(); }
    public final V get() { once(); return getRawResult(); }
    public static void invokeAll(ForkJoinTask<?> a, ForkJoinTask<?> b) { a.once(); b.once(); }
    public static int getSurplusQueuedTaskCount() { return 4; }
    public static boolean inForkJoinPool() { return false; }
    public static ForkJoinPool getPool() { return ForkJoinPool.commonPool(); }
    private volatile int tag;
    public final short getForkJoinTaskTag() { return (short) tag; }
    public final boolean compareAndSetForkJoinTaskTag(short a, short b) { if (tag != a) return false; tag = b; return true; }
}
//// java/util/concurrent/RecursiveTask
package java.util.concurrent;
public abstract class RecursiveTask<V> extends ForkJoinTask<V> {
    private V result;
    protected abstract V compute();
    public final V getRawResult() { return result; }
    protected final void setRawResult(V v) { result = v; }
    protected final boolean exec() { result = compute(); return true; }
}
//// java/util/concurrent/RecursiveAction
package java.util.concurrent;
public abstract class RecursiveAction extends ForkJoinTask<Void> {
    protected abstract void compute();
    public final Void getRawResult() { return null; }
    protected final void setRawResult(Void v) {}
    protected final boolean exec() { compute(); return true; }
}
//// java/util/concurrent/ForkJoinPool
package java.util.concurrent;
public class ForkJoinPool implements Executor {
    static void helpAsyncBlocker(Executor e, ManagedBlocker b) {}
    static boolean helpQuiesce(ForkJoinPool p, long n, boolean i) { return true; }
    public void execute(Runnable r) { Thread t = new Thread(r); t.setDaemon(true); t.start(); }
    public interface ManagedBlocker { boolean block() throws InterruptedException; boolean isReleasable(); }
    public static void managedBlock(ManagedBlocker b) throws InterruptedException { while (!b.isReleasable() && !b.block()) ; }
    public static ForkJoinPool asyncCommonPool() { return one; }
    private static final ForkJoinPool one = new ForkJoinPool();
    public ForkJoinPool() {}
    public ForkJoinPool(int n) {}
    public static ForkJoinPool commonPool() { return one; }
    public static int getCommonPoolParallelism() { return 1; }
    public int getParallelism() { return 1; }
    public <T> T invoke(ForkJoinTask<T> t) { return t.invoke(); }
}
//// java/lang/Thread
package java.lang;
import java.util.HashMap;
public class Thread implements Runnable {
    private static Thread main;
    private static int count;
    private static UncaughtExceptionHandler handler;
    private final Runnable run;
    private String name;
    private long handle;
    private final long id = ++count;
    private boolean daemon, started, ended;
    private int priority = NORM_PRIORITY;
    private UncaughtExceptionHandler own;
    HashMap<ThreadLocal<?>, Object> locals;
    private ThreadGroup group = ThreadGroup.main;
    public static final int MIN_PRIORITY = 1, NORM_PRIORITY = 5, MAX_PRIORITY = 10;
    public enum State { NEW, RUNNABLE, BLOCKED, WAITING, TIMED_WAITING, TERMINATED }
    @FunctionalInterface public interface UncaughtExceptionHandler { void uncaughtException(Thread t, Throwable e); }
    private native void start0();
    private static native Thread current0();
    private static native void main0(Thread t);
    private static native boolean interrupted0(boolean clear);
    private static native void interrupt0(long handle);
    private static native void yield0();
    private static native void exits(int n);
    private static native int running();
    public static native boolean holdsLock(Object o);
    public Thread() { this(null, null, null); }
    public Thread(String n) { this(null, null, n); }
    public Thread(Runnable r) { this(null, r, null); }
    public Thread(Runnable r, String n) { this(null, r, n); }
    public Thread(ThreadGroup g, String n) { this(g, null, n); }
    public Thread(ThreadGroup g, Runnable r) { this(g, r, null); }
    public Thread(ThreadGroup g, Runnable r, String n) { run = r; name = n == null ? "Thread-" + id : n; Thread c = current0(); daemon = c != null && c.daemon; if (g != null) group = g; }
    public Thread(ThreadGroup g, Runnable r, String n, long stack) { this(g, r, n); }
    public Thread(ThreadGroup g, Runnable r, String n, long stack, boolean inherit) { this(g, r, n); }
    public static Thread currentThread() {
        Thread t = current0();
        if (t == null) { t = main = new Thread((ThreadGroup) null, null, "main"); t.started = true; main0(t); }
        return t;
    }
    static void entry(Thread t) {
        try { t.run(); }
        catch (Throwable e) { t.getUncaughtExceptionHandler().uncaughtException(t, e); }
        synchronized (t) { t.ended = true; t.locals = null; t.notifyAll(); }
        if (!t.daemon) exits(-1);
    }
    static void finish() { while (running() > 0) try { sleep(5); } catch (InterruptedException e) {} Runtime.hooks(); }
    public void start() {
        currentThread();
        synchronized (this) { if (started) throw new IllegalThreadStateException(); started = true; }
        if (!daemon) exits(1);
        start0();
    }
    public static void sleep(long ms) throws InterruptedException { System.sleep0(ms * 1000000); if (interrupted0(true)) throw new InterruptedException("sleep interrupted"); }
    public static void sleep(long ms, int ns) throws InterruptedException { sleep(ms); }
    public static void sleep(java.time.Duration d) throws InterruptedException { sleep(d.toMillis()); }
    public static void yield() { yield0(); }
    public static void onSpinWait() { yield0(); }
    public static boolean interrupted() { return interrupted0(true); }
    public boolean isInterrupted() { return this == current0() && interrupted0(false); }
    public void interrupt() { if (handle != 0 && !ended) interrupt0(handle); }
    long handle() { return ended ? 0 : handle; }
    public final boolean isAlive() { return started && !ended; }
    public State getState() { return !started ? State.NEW : ended ? State.TERMINATED : State.RUNNABLE; }
    public final String getName() { return name; }
    public final void setName(String n) { name = n; }
    public final long threadId() { return id; }
    public long getId() { return id; }
    public void run() { if (run != null) run.run(); }
    public final void join() throws InterruptedException { join(0); }
    public final synchronized void join(long ms) throws InterruptedException { if (ms > 0) { if (isAlive()) wait(ms); } else while (isAlive()) wait(); }
    public final boolean isDaemon() { return daemon; }
    public final void setDaemon(boolean b) { daemon = b; }
    public final int getPriority() { return priority; }
    public final void setPriority(int p) { priority = p; }
    public final boolean isVirtual() { return false; }
    public final ThreadGroup getThreadGroup() { return group; }
    public ClassLoader getContextClassLoader() { return ClassLoader.getSystemClassLoader(); }
    public void setContextClassLoader(ClassLoader l) {}
    public StackTraceElement[] getStackTrace() { return new StackTraceElement[0]; }
    public static void dumpStack() {}
    public UncaughtExceptionHandler getUncaughtExceptionHandler() { return own != null ? own : handler != null ? handler : (t, e) -> { System.err.print("Exception in thread \"" + t.getName() + "\" "); e.printStackTrace(); }; }
    public void setUncaughtExceptionHandler(UncaughtExceptionHandler h) { own = h; }
    public static UncaughtExceptionHandler getDefaultUncaughtExceptionHandler() { return handler; }
    public static void setDefaultUncaughtExceptionHandler(UncaughtExceptionHandler h) { handler = h; }
    public String toString() { return "Thread[#" + id + "," + name + "," + priority + "," + group.getName() + "]"; }
}
//// java/lang/ThreadGroup
package java.lang;
public class ThreadGroup {
    static final ThreadGroup main = new ThreadGroup("main");
    private final String name;
    public ThreadGroup(String n) { name = n; }
    public ThreadGroup(ThreadGroup p, String n) { name = n; }
    public final String getName() { return name; }
    public final ThreadGroup getParent() { return null; }
}
//// java/lang/ThreadLocal
package java.lang;
import java.util.function.Supplier;
public class ThreadLocal<T> {
    private Supplier<? extends T> first;
    public static <S> ThreadLocal<S> withInitial(Supplier<? extends S> s) { ThreadLocal<S> t = new ThreadLocal<>(); t.first = s; return t; }
    protected T initialValue() { return first == null ? null : first.get(); }
    private java.util.HashMap<ThreadLocal<?>, Object> map() { Thread t = Thread.currentThread(); if (t.locals == null) t.locals = new java.util.HashMap<>(); return t.locals; }
    public T get() { var m = map(); Object v = m.get(this); if (v == null && !m.containsKey(this)) m.put(this, v = initialValue()); return (T) v; }
    public void set(T v) { map().put(this, v); }
    public void remove() { map().remove(this); }
}
//// java/lang/InheritableThreadLocal
package java.lang;
public class InheritableThreadLocal<T> extends ThreadLocal<T> {}
//// java/util/concurrent/ForkJoinWorkerThread
package java.util.concurrent;
public class ForkJoinWorkerThread extends Thread { final ForkJoinPool pool = ForkJoinPool.commonPool(); public ForkJoinPool getPool() { return ForkJoinPool.commonPool(); } }
//// java/util/concurrent/locks/LockSupport
package java.util.concurrent.locks;
public class LockSupport {
    private static native void park0(long ns);
    private static native void unpark0(long handle);
    public static void unpark(Thread t) { if (t != null) { long h = jdk.internal.access.SharedSecrets.getJavaLangAccess().handle(t); if (h != 0) unpark0(h); } }
    public static void park() { park0(-1); }
    public static void park(Object o) { park0(-1); }
    public static void parkNanos(long ns) { if (ns > 0) park0(ns); }
    public static void parkNanos(Object o, long ns) { if (ns > 0) park0(ns); }
    public static void parkUntil(long t) { parkNanos((t - System.currentTimeMillis()) * 1000000); }
    public static void parkUntil(Object o, long t) { parkUntil(t); }
    public static void setCurrentBlocker(Object o) {}
    public static Object getBlocker(Thread t) { return null; }
}
//// java/lang/ref/Reference
package java.lang.ref;
public abstract class Reference<T> {
    T referent;
    ReferenceQueue<? super T> queue;
    Reference next;
    static native Reference pending();
    Reference(T r, ReferenceQueue<? super T> q) { referent = r; queue = q; }
    public T get() { return referent; }
    public final boolean refersTo(T o) { return referent == o; }
    public void clear() { referent = null; }
    public boolean enqueue() { ReferenceQueue<? super T> q = queue; referent = null; if (q == null) return false; queue = null; q.put(this); return true; }
    public boolean isEnqueued() { return queue == null; }
    public static void reachabilityFence(Object o) {}
}
//// java/lang/ref/WeakReference
package java.lang.ref;
public class WeakReference<T> extends Reference<T> {
    
    public WeakReference(T r) { super(r, null);  }
    public WeakReference(T r, ReferenceQueue<? super T> q) { super(r, q);  }
    
}
//// java/lang/ref/SoftReference
package java.lang.ref;
public class SoftReference<T> extends Reference<T> {
    private T kept;
    public SoftReference(T r) { super(r, null); kept = r; }
    public SoftReference(T r, ReferenceQueue<? super T> q) { super(r, q); kept = r; }
    public void clear() { kept = null; super.clear(); }
}
//// java/lang/ref/PhantomReference
package java.lang.ref;
public class PhantomReference<T> extends Reference<T> {
    public PhantomReference(T r, ReferenceQueue<? super T> q) { super(r, q); }
    public T get() { return null; }
}
//// java/lang/ref/ReferenceQueue
package java.lang.ref;
public class ReferenceQueue<T> {
    private final java.util.ArrayDeque<Reference<? extends T>> all = new java.util.ArrayDeque<>();
    synchronized void put(Reference r) { all.add(r); notifyAll(); }
    private static void sort() { for (Reference r = Reference.pending(), n; r != null; r = n) { n = r.next; r.next = null; r.enqueue(); } }
    public synchronized Reference<? extends T> poll() { sort(); return all.poll(); }
    public Reference<? extends T> remove() throws InterruptedException { return remove(0); }
    public Reference<? extends T> remove(long ms) throws InterruptedException {
        long end = System.currentTimeMillis() + ms;
        for (;;) { Reference<? extends T> r = poll(); if (r != null) return r; if (ms > 0 && System.currentTimeMillis() >= end) return null; Thread.sleep(50); }
    }
}
//// java/lang/ref/Cleaner
package java.lang.ref;
public final class Cleaner {
    public static Cleaner create() { return new Cleaner(); }
    public Cleanable register(Object o, Runnable r) { return () -> r.run(); }
    public interface Cleanable { void clean(); }
}
//// java/lang/invoke/VarHandle
package java.lang.invoke;
import jdk.internal.misc.Unsafe;
public class VarHandle {
    private static final Unsafe U = Unsafe.getUnsafe();
    final long at;
    final Class<?> type, array;
    VarHandle(long at, Class<?> type, Class<?> array) { this.at = at; this.type = type; this.array = array; }
    private Object box(Object o, long p) { return type == int.class ? (Object) U.getInt(o, p) : type == long.class ? (Object) U.getLong(o, p) : type == boolean.class ? (Object) U.getBoolean(o, p) : type == byte.class ? (Object) U.getByte(o, p) : U.getRef(o, p); }
    private long spot(Object a, int i) { if (i < 0 || i >= java.lang.reflect.Array.getLength(a)) throw new ArrayIndexOutOfBoundsException(i); return 16 + (long) i * U.arrayIndexScale(array); }
    public static void fullFence() {}
    public static void acquireFence() {}
    public static void releaseFence() {}
    public static void loadLoadFence() {}
    public static void storeStoreFence() {}
    public Object get(Object o) { return box(java.util.Objects.requireNonNull(o), at); }
    public Object get(Object a, int i) { return box(a, spot(a, i)); }
    public Object getVolatile(Object o) { return box(java.util.Objects.requireNonNull(o), at); }
    public Object getVolatile(Object a, int i) { return box(a, spot(a, i)); }
    public Object getAcquire(Object o) { return box(java.util.Objects.requireNonNull(o), at); }
    public Object getAcquire(Object a, int i) { return box(a, spot(a, i)); }
    public Object getOpaque(Object o) { return box(java.util.Objects.requireNonNull(o), at); }
    public Object getOpaque(Object a, int i) { return box(a, spot(a, i)); }
    public void set(Object o, Object v) { U.putRef(o, at, v); }
    public void set(Object a, int i, Object v) { U.putRef(a, spot(a, i), v); }
    public void setVolatile(Object o, Object v) { U.putRef(o, at, v); }
    public void setVolatile(Object a, int i, Object v) { U.putRef(a, spot(a, i), v); }
    public void setRelease(Object o, Object v) { U.putRef(o, at, v); }
    public void setRelease(Object a, int i, Object v) { U.putRef(a, spot(a, i), v); }
    public void setOpaque(Object o, Object v) { U.putRef(o, at, v); }
    public void setOpaque(Object a, int i, Object v) { U.putRef(a, spot(a, i), v); }
    public boolean compareAndSet(Object o, Object a, Object b) { return U.casRef(o, at, a, b); }
    public boolean compareAndSet(Object x, int i, Object a, Object b) { return U.casRef(x, spot(x, i), a, b); }
    public boolean weakCompareAndSet(Object o, Object a, Object b) { return U.casRef(o, at, a, b); }
    public boolean weakCompareAndSet(Object x, int i, Object a, Object b) { return U.casRef(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetPlain(Object o, Object a, Object b) { return U.casRef(o, at, a, b); }
    public boolean weakCompareAndSetPlain(Object x, int i, Object a, Object b) { return U.casRef(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetAcquire(Object o, Object a, Object b) { return U.casRef(o, at, a, b); }
    public boolean weakCompareAndSetAcquire(Object x, int i, Object a, Object b) { return U.casRef(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetRelease(Object o, Object a, Object b) { return U.casRef(o, at, a, b); }
    public boolean weakCompareAndSetRelease(Object x, int i, Object a, Object b) { return U.casRef(x, spot(x, i), a, b); }
    public Object getAndSet(Object o, Object v) { Object w = U.getRef(o, at); U.putRef(o, at, v); return w; }
    public Object getAndSetAcquire(Object o, Object v) { return getAndSet(o, v); }
    public Object getAndSetRelease(Object o, Object v) { return getAndSet(o, v); }
    public Object getAndSet(Object a, int i, Object v) { long p = spot(a, i); Object w = U.getRef(a, p); U.putRef(a, p, v); return w; }
    public Object compareAndExchange(Object o, Object a, Object b) { Object w = U.getRef(o, at); if (w == a) U.putRef(o, at, b); return w; }
    public void set(Object o, int v) { if (type == long.class) U.putLong(o, at, v); else U.putInt(o, at, v); }
    public void set(Object a, int i, int v) { U.putInt(a, spot(a, i), v); }
    public void setVolatile(Object o, int v) { if (type == long.class) U.putLong(o, at, v); else U.putInt(o, at, v); }
    public void setVolatile(Object a, int i, int v) { U.putInt(a, spot(a, i), v); }
    public void setRelease(Object o, int v) { if (type == long.class) U.putLong(o, at, v); else U.putInt(o, at, v); }
    public void setRelease(Object a, int i, int v) { U.putInt(a, spot(a, i), v); }
    public void setOpaque(Object o, int v) { if (type == long.class) U.putLong(o, at, v); else U.putInt(o, at, v); }
    public void setOpaque(Object a, int i, int v) { U.putInt(a, spot(a, i), v); }
    public boolean compareAndSet(Object o, int a, int b) { if (type == long.class) return U.casLong(o, at, a, b); return U.casInt(o, at, a, b); }
    public boolean compareAndSet(Object x, int i, int a, int b) { return U.casInt(x, spot(x, i), a, b); }
    public boolean weakCompareAndSet(Object o, int a, int b) { if (type == long.class) return U.casLong(o, at, a, b); return U.casInt(o, at, a, b); }
    public boolean weakCompareAndSet(Object x, int i, int a, int b) { return U.casInt(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetPlain(Object o, int a, int b) { if (type == long.class) return U.casLong(o, at, a, b); return U.casInt(o, at, a, b); }
    public boolean weakCompareAndSetPlain(Object x, int i, int a, int b) { return U.casInt(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetAcquire(Object o, int a, int b) { if (type == long.class) return U.casLong(o, at, a, b); return U.casInt(o, at, a, b); }
    public boolean weakCompareAndSetAcquire(Object x, int i, int a, int b) { return U.casInt(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetRelease(Object o, int a, int b) { if (type == long.class) return U.casLong(o, at, a, b); return U.casInt(o, at, a, b); }
    public boolean weakCompareAndSetRelease(Object x, int i, int a, int b) { return U.casInt(x, spot(x, i), a, b); }
    public int getAndSet(Object o, int v) { int w = U.getInt(o, at); U.putInt(o, at, v); return w; }
    public int getAndSetAcquire(Object o, int v) { return getAndSet(o, v); }
    public int getAndSetRelease(Object o, int v) { return getAndSet(o, v); }
    public int getAndSet(Object a, int i, int v) { long p = spot(a, i); int w = U.getInt(a, p); U.putInt(a, p, v); return w; }
    public int compareAndExchange(Object o, int a, int b) { int w = U.getInt(o, at); if (w == a) U.putInt(o, at, b); return w; }
    public int getAndAdd(Object o, int v) { int w = U.getInt(o, at); U.putInt(o, at, w + v); return w; }
    public int getAndBitwiseOr(Object o, int v) { int w = U.getInt(o, at); U.putInt(o, at, w | v); return w; }
    public int getAndBitwiseAnd(Object o, int v) { int w = U.getInt(o, at); U.putInt(o, at, w & v); return w; }
    public void set(Object o, long v) { U.putLong(o, at, v); }
    public void set(Object a, int i, long v) { U.putLong(a, spot(a, i), v); }
    public void setVolatile(Object o, long v) { U.putLong(o, at, v); }
    public void setVolatile(Object a, int i, long v) { U.putLong(a, spot(a, i), v); }
    public void setRelease(Object o, long v) { U.putLong(o, at, v); }
    public void setRelease(Object a, int i, long v) { U.putLong(a, spot(a, i), v); }
    public void setOpaque(Object o, long v) { U.putLong(o, at, v); }
    public void setOpaque(Object a, int i, long v) { U.putLong(a, spot(a, i), v); }
    public boolean compareAndSet(Object o, long a, long b) { return U.casLong(o, at, a, b); }
    public boolean compareAndSet(Object x, int i, long a, long b) { return U.casLong(x, spot(x, i), a, b); }
    public boolean weakCompareAndSet(Object o, long a, long b) { return U.casLong(o, at, a, b); }
    public boolean weakCompareAndSet(Object x, int i, long a, long b) { return U.casLong(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetPlain(Object o, long a, long b) { return U.casLong(o, at, a, b); }
    public boolean weakCompareAndSetPlain(Object x, int i, long a, long b) { return U.casLong(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetAcquire(Object o, long a, long b) { return U.casLong(o, at, a, b); }
    public boolean weakCompareAndSetAcquire(Object x, int i, long a, long b) { return U.casLong(x, spot(x, i), a, b); }
    public boolean weakCompareAndSetRelease(Object o, long a, long b) { return U.casLong(o, at, a, b); }
    public boolean weakCompareAndSetRelease(Object x, int i, long a, long b) { return U.casLong(x, spot(x, i), a, b); }
    public long getAndSet(Object o, long v) { long w = U.getLong(o, at); U.putLong(o, at, v); return w; }
    public long getAndSetAcquire(Object o, long v) { return getAndSet(o, v); }
    public long getAndSetRelease(Object o, long v) { return getAndSet(o, v); }
    public long getAndSet(Object a, int i, long v) { long p = spot(a, i); long w = U.getLong(a, p); U.putLong(a, p, v); return w; }
    public long compareAndExchange(Object o, long a, long b) { long w = U.getLong(o, at); if (w == a) U.putLong(o, at, b); return w; }
    public long getAndAdd(Object o, long v) { long w = U.getLong(o, at); U.putLong(o, at, w + v); return w; }
    public long getAndBitwiseOr(Object o, long v) { long w = U.getLong(o, at); U.putLong(o, at, w | v); return w; }
    public long getAndBitwiseAnd(Object o, long v) { long w = U.getLong(o, at); U.putLong(o, at, w & v); return w; }
    public void set(Object o, boolean v) { U.putBoolean(o, at, v); }
    public void set(Object a, int i, boolean v) { U.putBoolean(a, spot(a, i), v); }
    public void setVolatile(Object o, boolean v) { U.putBoolean(o, at, v); }
    public void setVolatile(Object a, int i, boolean v) { U.putBoolean(a, spot(a, i), v); }
    public void setRelease(Object o, boolean v) { U.putBoolean(o, at, v); }
    public void setRelease(Object a, int i, boolean v) { U.putBoolean(a, spot(a, i), v); }
    public void setOpaque(Object o, boolean v) { U.putBoolean(o, at, v); }
    public void setOpaque(Object a, int i, boolean v) { U.putBoolean(a, spot(a, i), v); }
    public boolean compareAndSet(Object o, boolean a, boolean b) { if (U.getBoolean(o, at) != a) return false; U.putBoolean(o, at, b); return true; }
    public boolean weakCompareAndSet(Object o, boolean a, boolean b) { if (U.getBoolean(o, at) != a) return false; U.putBoolean(o, at, b); return true; }
    public boolean weakCompareAndSetPlain(Object o, boolean a, boolean b) { if (U.getBoolean(o, at) != a) return false; U.putBoolean(o, at, b); return true; }
    public boolean weakCompareAndSetAcquire(Object o, boolean a, boolean b) { if (U.getBoolean(o, at) != a) return false; U.putBoolean(o, at, b); return true; }
    public boolean weakCompareAndSetRelease(Object o, boolean a, boolean b) { if (U.getBoolean(o, at) != a) return false; U.putBoolean(o, at, b); return true; }
    public boolean getAndSet(Object o, boolean v) { boolean w = U.getBoolean(o, at); U.putBoolean(o, at, v); return w; }
    public boolean getAndSetAcquire(Object o, boolean v) { return getAndSet(o, v); }
    public boolean getAndSetRelease(Object o, boolean v) { return getAndSet(o, v); }
    public boolean getAndSet(Object a, int i, boolean v) { long p = spot(a, i); boolean w = U.getBoolean(a, p); U.putBoolean(a, p, v); return w; }
    public boolean compareAndExchange(Object o, boolean a, boolean b) { boolean w = U.getBoolean(o, at); if (w == a) U.putBoolean(o, at, b); return w; }
    public VarHandle withInvokeExactBehavior() { return this; }
}
//// java/lang/invoke/MethodHandles
package java.lang.invoke;
public class MethodHandles {
    private static final Lookup one = new Lookup(Object.class);
    public static Lookup lookup() { return one; }
    public static Lookup lookupIn(Class<?> c) { return new Lookup(c); }
    public static Lookup privateLookupIn(Class<?> c, Lookup l) { return new Lookup(c); }
    public static VarHandle arrayElementVarHandle(Class<?> c) { return new VarHandle(16, c.getComponentType(), c); }
    public static final class Lookup {
        private final Class<?> in;
        Lookup(Class<?> c) { in = c; }
        public Class<?> lookupClass() { return in; }
        public VarHandle findVarHandle(Class<?> c, String n, Class<?> t) throws NoSuchFieldException, IllegalAccessException { return new VarHandle(jdk.internal.access.SharedSecrets.getJavaLangAccess().offset(c, n), t, null); }
    }
}
//// java/lang/invoke/MethodHandle
package java.lang.invoke;
public abstract class MethodHandle {
    public abstract Object invokeWithArguments(Object... a) throws Throwable;
    public final Object invoke(Object... a) throws Throwable { return invokeWithArguments(a); }
    public final Object invokeExact(Object... a) throws Throwable { return invokeWithArguments(a); }
}
//// java/util/concurrent/atomic/AtomicIntegerFieldUpdater
package java.util.concurrent.atomic;
import jdk.internal.misc.Unsafe;
public class AtomicIntegerFieldUpdater<T> {
    private static final Unsafe U = Unsafe.getUnsafe();
    private final long at;
    private AtomicIntegerFieldUpdater(long a) { at = a; }
    public static <X> AtomicIntegerFieldUpdater<X> newUpdater(Class<X> c, String n) { return new AtomicIntegerFieldUpdater<>(U.objectFieldOffset(c, n)); }
    public boolean compareAndSet(T o, int a, int b) { return U.casInt(o, at, a, b); }
    public int get(T o) { return U.getInt(o, at); }
    public void set(T o, int v) { U.putInt(o, at, v); }
    public int getAndSet(T o, int v) { return U.getAndSetInt(o, at, v); }
    public int getAndIncrement(T o) { return U.getAndAddInt(o, at, 1); }
    public int incrementAndGet(T o) { return U.getAndAddInt(o, at, 1) + 1; }
    public int decrementAndGet(T o) { return U.getAndAddInt(o, at, -1) - 1; }
}
//// java/util/concurrent/atomic/AtomicLongFieldUpdater
package java.util.concurrent.atomic;
import jdk.internal.misc.Unsafe;
public class AtomicLongFieldUpdater<T> {
    private static final Unsafe U = Unsafe.getUnsafe();
    private final long at;
    private AtomicLongFieldUpdater(long a) { at = a; }
    public static <X> AtomicLongFieldUpdater<X> newUpdater(Class<X> c, String n) { return new AtomicLongFieldUpdater<>(U.objectFieldOffset(c, n)); }
    public boolean compareAndSet(T o, long a, long b) { return U.casLong(o, at, a, b); }
    public long get(T o) { return U.getLong(o, at); }
    public void set(T o, long v) { U.putLong(o, at, v); }
    public long getAndSet(T o, long v) { return U.getAndSetLong(o, at, v); }
    public long getAndIncrement(T o) { return U.getAndAddLong(o, at, 1); }
    public long incrementAndGet(T o) { return U.getAndAddLong(o, at, 1) + 1; }
    public long decrementAndGet(T o) { return U.getAndAddLong(o, at, -1) - 1; }
}
//// java/util/concurrent/atomic/AtomicReferenceFieldUpdater
package java.util.concurrent.atomic;
import jdk.internal.misc.Unsafe;
public class AtomicReferenceFieldUpdater<T, V> {
    private static final Unsafe U = Unsafe.getUnsafe();
    private final long at;
    private AtomicReferenceFieldUpdater(long a) { at = a; }
    public static <X, W> AtomicReferenceFieldUpdater<X, W> newUpdater(Class<X> c, Class<W> w, String n) { return new AtomicReferenceFieldUpdater<>(U.objectFieldOffset(c, n)); }
    public boolean compareAndSet(T o, V a, V b) { return U.casRef(o, at, a, b); }
    public V get(T o) { return (V) U.getRef(o, at); }
    public void set(T o, V v) { U.putRef(o, at, v); }
    public V getAndSet(T o, V v) { V w = (V) U.getRef(o, at); U.putRef(o, at, v); return w; }
}
//// java/lang/Module
package java.lang;
import java.lang.module.ModuleDescriptor;
import java.util.*;
public final class Module {
    static final Module unnamed = new Module(null), base = new Module(ModuleDescriptor.named("java.base"));
    static final LinkedHashMap<String, Module> all = new LinkedHashMap<>();
    private static final HashMap<String, Module> byPackage = new HashMap<>();
    static {
        all.put("java.base", base);
        byte[] b = Class.bytes("META-INF/ftlc/modules");
        if (b != null) for (ModuleDescriptor d : ModuleDescriptor.parse(new String(b))) { Module m = new Module(d); all.put(d.name(), m); for (String p : d.packages()) byPackage.put(p, m); }
        for (Module m : List.copyOf(all.values())) if (m.descriptor != null) for (ModuleDescriptor.Requires r : m.descriptor.requires()) if (!all.containsKey(r.name()) && !r.modifiers().contains(ModuleDescriptor.Requires.Modifier.STATIC)) all.put(r.name(), new Module(ModuleDescriptor.named(r.name())));
    }
    private final ModuleDescriptor descriptor;
    private Module(ModuleDescriptor d) { descriptor = d; }
    static Module of(Class<?> c) {
        while (c.isArray()) c = c.getComponentType();
        String p = c.getPackageName();
        Module m = byPackage.get(p);
        return m != null ? m : c.isPrimitive() || p.startsWith("java.") || p.startsWith("jdk.") || p.startsWith("sun.") ? base : unnamed;
    }
    public boolean isNamed() { return descriptor != null; }
    public String getName() { return descriptor == null ? null : descriptor.name(); }
    public ModuleDescriptor getDescriptor() { return descriptor; }
    public ModuleLayer getLayer() { return descriptor == null ? null : ModuleLayer.boot(); }
    public ClassLoader getClassLoader() { return this == base ? null : ClassLoader.getSystemClassLoader(); }
    public Set<String> getPackages() { return descriptor == null ? Set.of() : descriptor.packages(); }
    public Module addReads(Module m) { return this; }
    public Module addExports(String p, Module m) { return this; }
    public Module addOpens(String p, Module m) { return this; }
    public Module addUses(Class<?> c) { return this; }
    public boolean canRead(Module m) {
        if (descriptor == null || m == this || m == base) return true;
        return m.isNamed() && reads(descriptor, m.getName(), true, 0);
    }
    private static boolean reads(ModuleDescriptor d, String n, boolean direct, int depth) {
        for (ModuleDescriptor.Requires r : d.requires()) {
            if (!direct && !r.modifiers().contains(ModuleDescriptor.Requires.Modifier.TRANSITIVE)) continue;
            if (r.name().equals(n)) return true;
            Module m = all.get(r.name());
            if (m != null && m.descriptor != null && depth < 20 && reads(m.descriptor, n, false, depth + 1)) return true;
        }
        return false;
    }
    public boolean canUse(Class<?> c) { return descriptor == null || descriptor.uses().contains(c.getName()); }
    private boolean given(Set<? extends ModuleDescriptor.Gives> s, String p, Module m) { for (ModuleDescriptor.Gives g : s) if (g.source().equals(p)) return !g.isQualified() || (m != null && g.targets().contains(m.getName())); return false; }
    private boolean own(String p, Module m) { return descriptor == null || m == this || this == base && p.startsWith("java."); }
    public boolean isExported(String p) { return own(p, null) || descriptor.isOpen() || given(descriptor.exports(), p, null) || given(descriptor.opens(), p, null); }
    public boolean isExported(String p, Module m) { return own(p, m) || descriptor.isOpen() || given(descriptor.exports(), p, m) || given(descriptor.opens(), p, m); }
    public boolean isOpen(String p) { return descriptor == null || descriptor.isOpen() || given(descriptor.opens(), p, null); }
    public boolean isOpen(String p, Module m) { return descriptor == null || m == this || descriptor.isOpen() || given(descriptor.opens(), p, m); }
    public java.io.InputStream getResourceAsStream(String n) { byte[] b = Class.bytes(n.startsWith("/") ? n.substring(1) : n); return b == null ? null : new java.io.ByteArrayInputStream(b); }
    public String toString() { return descriptor == null ? "unnamed module @" + Integer.toHexString(hashCode()) : "module " + getName(); }
}
//// java/lang/ModuleLayer
package java.lang;
import java.util.*;
public final class ModuleLayer {
    private static final ModuleLayer boot = new ModuleLayer();
    private ModuleLayer() {}
    public static ModuleLayer boot() { return boot; }
    public static ModuleLayer empty() { return boot; }
    public Set<Module> modules() { return new LinkedHashSet<>(Module.all.values()); }
    public Optional<Module> findModule(String n) { return Optional.ofNullable(Module.all.get(n)); }
    public List<ModuleLayer> parents() { return List.of(); }
    public String toString() { StringBuilder b = new StringBuilder(); for (String n : Module.all.keySet()) b.append(b.isEmpty() ? "" : ", ").append(n); return b.toString(); }
}
//// java/lang/module/ModuleDescriptor
package java.lang.module;
import java.util.*;
import java.util.stream.Collectors;
public final class ModuleDescriptor implements Comparable<ModuleDescriptor> {
    public enum Modifier { OPEN, AUTOMATIC, SYNTHETIC, MANDATED }
    public static abstract class Gives {  // what exports and opens have in common
        final String source; final Set<String> targets;
        Gives(String s, Set<String> t) { source = s; targets = t; }
        public boolean isQualified() { return !targets.isEmpty(); }
        public String source() { return source; }
        public Set<String> targets() { return targets; }
        public String toString() { return targets.isEmpty() ? source : source + " to " + targets; }
        public int hashCode() { return source.hashCode() * 43 + targets.hashCode(); }
        public boolean equals(Object o) { return o != null && o.getClass() == getClass() && ((Gives) o).source.equals(source) && ((Gives) o).targets.equals(targets); }
    }
    public static final class Exports extends Gives { Exports(String s, Set<String> t) { super(s, t); } }
    public static final class Opens extends Gives { Opens(String s, Set<String> t) { super(s, t); } }
    public static final class Requires implements Comparable<Requires> {
        public enum Modifier { TRANSITIVE, STATIC, SYNTHETIC, MANDATED }
        private final Set<Modifier> modifiers; private final String name;
        Requires(Set<Modifier> m, String n) { modifiers = m; name = n; }
        public Set<Modifier> modifiers() { return modifiers; }
        public String name() { return name; }
        public int compareTo(Requires r) { return name.compareTo(r.name); }
        public String toString() { String w = modifiers.stream().map(m -> m.toString().toLowerCase()).collect(Collectors.joining(" ")); return w.isEmpty() ? name : w + " " + name; }
        public int hashCode() { return name.hashCode() * 43 + modifiers.hashCode(); }
        public boolean equals(Object o) { return o instanceof Requires r && r.name.equals(name) && r.modifiers.equals(modifiers); }
    }
    public static final class Provides implements Comparable<Provides> {
        private final String service; private final List<String> providers;
        Provides(String s, List<String> p) { service = s; providers = p; }
        public String service() { return service; }
        public List<String> providers() { return providers; }
        public int compareTo(Provides p) { return service.compareTo(p.service); }
        public String toString() { return service + " with " + providers; }
        public int hashCode() { return service.hashCode() * 43 + providers.hashCode(); }
        public boolean equals(Object o) { return o instanceof Provides p && p.service.equals(service) && p.providers.equals(providers); }
    }
    private final String name;
    private String version;
    private boolean open;
    private final Set<String> packages = new TreeSet<>(), uses = new TreeSet<>();
    private final Set<Requires> requires = new TreeSet<>();
    private final Set<Exports> exports = new LinkedHashSet<>();
    private final Set<Opens> opens = new LinkedHashSet<>();
    private final Set<Provides> provides = new TreeSet<>();
    private ModuleDescriptor(String n) { name = n; }
    public static ModuleDescriptor named(String n) { return new ModuleDescriptor(n); }
    public static List<ModuleDescriptor> parse(String text) {  // as the compiler writes it
        List<ModuleDescriptor> all = new ArrayList<>();
        ModuleDescriptor d = null;
        for (String l : text.split("\n")) {
            String[] w = l.split(" ");
            List<String> more = w.length > 2 ? List.of(w).subList(2, w.length) : List.of();
            switch (w[0]) {
                case "module" -> { all.add(d = new ModuleDescriptor(w[1])); d.version = w[2].equals("-") ? null : w[2]; d.open = w[3].equals("open"); }
                case "packages" -> d.packages.addAll(List.of(w).subList(1, w.length));
                case "uses" -> d.uses.addAll(List.of(w).subList(1, w.length));
                case "requires" -> { Set<Requires.Modifier> m = new LinkedHashSet<>(); for (String s : more) m.add(Requires.Modifier.valueOf(s.toUpperCase())); d.requires.add(new Requires(m, w[1])); }
                case "exports" -> d.exports.add(new Exports(w[1], new TreeSet<>(more)));
                case "opens" -> d.opens.add(new Opens(w[1], new TreeSet<>(more)));
                case "provides" -> d.provides.add(new Provides(w[1], more));
                default -> {}
            }
        }
        return all;
    }
    public String name() { return name; }
    public Set<Modifier> modifiers() { return open ? Set.of(Modifier.OPEN) : Set.of(); }
    public boolean isOpen() { return open; }
    public boolean isAutomatic() { return false; }
    public Set<Requires> requires() { return requires; }
    public Set<Exports> exports() { return exports; }
    public Set<Opens> opens() { return opens; }
    public Set<String> uses() { return uses; }
    public Set<Provides> provides() { return provides; }
    public Set<String> packages() { return packages; }
    public Optional<String> rawVersion() { return Optional.ofNullable(version); }
    public String toNameAndVersion() { return version == null ? name : name + "@" + version; }
    public int compareTo(ModuleDescriptor d) { return name.compareTo(d.name); }
    public String toString() { return "module { name: " + toNameAndVersion() + ", " + requires + (uses.isEmpty() ? "" : ", uses: " + uses) + (exports.isEmpty() ? "" : ", exports: " + exports) + (opens.isEmpty() ? "" : ", opens: " + opens) + (provides.isEmpty() ? "" : ", provides: " + provides) + " }"; }
}
//// java/lang/ClassLoader
package java.lang;
public class ClassLoader {
    private static final ClassLoader system = new ClassLoader();
    protected ClassLoader() {}
    protected ClassLoader(ClassLoader p) {}
    public static ClassLoader getSystemClassLoader() { return system; }
    public static ClassLoader getPlatformClassLoader() { return system; }
    public final ClassLoader getParent() { return null; }
    public Class<?> loadClass(String n) throws ClassNotFoundException { return Class.forName(n); }
    public java.io.InputStream getResourceAsStream(String n) { byte[] b = Class.bytes(n); return b == null ? null : new java.io.ByteArrayInputStream(b); }
    public java.net.URL getResource(String n) { return Class.bytes(n) == null ? null : new java.net.URL("resource", n); }
    public static java.io.InputStream getSystemResourceAsStream(String n) { return system.getResourceAsStream(n); }
    public static byte[] bytesOf(String n) { return Class.bytes(n); }
}
//// java/net/URLClassLoader
package java.net;
public class URLClassLoader extends ClassLoader implements java.io.Closeable {
    private URL[] urls;
    public URLClassLoader(URL[] urls) { this.urls = urls.clone(); }
    public URLClassLoader(URL[] urls, ClassLoader parent) { this(urls); }
    public static URLClassLoader newInstance(URL[] urls) { return new URLClassLoader(urls); }
    public URL[] getURLs() { return urls.clone(); }
    protected void addURL(URL u) { urls = java.util.Arrays.copyOf(urls, urls.length + 1); urls[urls.length - 1] = u; }
    public Class<?> loadClass(String n) throws ClassNotFoundException {
        StringBuilder b = new StringBuilder();
        for (URL u : urls) b.append(b.isEmpty() ? "" : ":").append(u.getPath());
        return AotReflect.load(n, b.toString());
    }
    public void close() {}
}
//// java/lang/AotReflect
package java.lang;
public final class AotReflect {
    static java.lang.reflect.Method method(int k) { return new java.lang.reflect.Method(k, Class.methodName0(k), Class.methodKind0(k), Class.methodParams0(k), Class.numbered(Class.methodClass0(k))); }
    static java.lang.reflect.Constructor<?> constructor(int k, Class<?> c) { return new java.lang.reflect.Constructor<>(k, Class.methodParams0(k), c); }
    public static Class<?>[] classes(String d) { return Class.classes(d); }
    public static Object call(int k, Object o, long[] p, Object[] r) { return Class.call0(k, o, p, r); }
    public static Object make(Class<?> c) { return c.make(); }
    public static Class<?> load(String n, String path) throws ClassNotFoundException { return Class.load(n, path); }
}
//// java/lang/reflect/Executable
package java.lang.reflect;
public abstract class Executable extends AccessibleObject {
    final int number; final String params;
    Executable(int n, String p) { number = n; params = p; }
    public Class<?>[] getParameterTypes() { return AotReflect.classes(params); }
    public int getParameterCount() { return getParameterTypes().length; }
    Object run(Object self, Object[] a, int kind) throws InvocationTargetException {
        int n = a == null ? 0 : a.length;
        long[] prims = new long[n + 1]; Object[] refs = new Object[n];
        for (int i = 0, p = 0; i < n; i++) {
            char c = params.charAt(p++);
            if (c == '[') { while (params.charAt(p) == '[') p++; if (params.charAt(p++) == 'L') p = params.indexOf(';', p) + 1; refs[i] = a[i]; }
            else if (c == 'L') { p = params.indexOf(';', p) + 1; refs[i] = a[i]; }
            else prims[i] = c == 'Z' ? (Boolean) a[i] ? 1 : 0 : c == 'C' ? (Character) a[i] : c == 'D' ? Double.doubleToRawLongBits(((Number) a[i]).doubleValue()) : c == 'F' ? Float.floatToRawIntBits(((Number) a[i]).floatValue()) : ((Number) a[i]).longValue();
        }
        Object r;
        try { r = AotReflect.call(number, self, prims, refs); } catch (Throwable t) { throw new InvocationTargetException(t); }
        long v = prims[n];
        return switch ((char) (kind & 255)) { case 'Z' -> (v & 255) != 0; case 'B' -> (byte) v; case 'C' -> (char) v; case 'S' -> (short) v; case 'I' -> (int) v; case 'J' -> v; case 'F' -> Float.intBitsToFloat((int) v); case 'D' -> Double.longBitsToDouble(v); default -> r; };
    }
}
//// java/lang/reflect/AccessibleObject
package java.lang.reflect;
public class AccessibleObject {
    public void setAccessible(boolean b) {}
    public final boolean trySetAccessible() { return true; }
}
//// java/lang/reflect/Method
package java.lang.reflect;
public final class Method extends Executable {
    private final String name; private final int kind; private final Class<?> in;
    public Method(int k, String n, int kind, String p, Class<?> c) { super(k, p); name = n; this.kind = kind; in = c; }
    public String getName() { return name; }
    public Class<?> getDeclaringClass() { return in; }
    public int getModifiers() { return 1 | ((kind & 256) != 0 ? 8 : 0); }
    public Object invoke(Object o, Object... a) throws IllegalAccessException, InvocationTargetException { if ((kind & 256) == 0) o.getClass(); return run(o, a, kind); }
}
//// java/lang/reflect/Constructor
package java.lang.reflect;
public final class Constructor<T> extends Executable {
    private final Class<?> in;
    public Constructor(int k, String p, Class<?> c) { super(k, p); in = c; }
    public Class<?> getDeclaringClass() { return in; }
    public int getModifiers() { return 1; }
    public T newInstance(Object... a) throws InstantiationException, IllegalAccessException, InvocationTargetException { Object o = AotReflect.make(in); run(o, a, 'V'); return (T) o; }
}
//// java/lang/reflect/Modifier
package java.lang.reflect;
public class Modifier {
    public static final int PUBLIC = 1, STATIC = 8, ABSTRACT = 1024;
    public static boolean isPublic(int m) { return (m & 1) != 0; }
    public static boolean isStatic(int m) { return (m & 8) != 0; }
    public static boolean isAbstract(int m) { return (m & 1024) != 0; }
}
//// java/net/URL
package java.net;
import java.io.*;
public final class URL {
    private String protocol, host = "", authority, path = "", query, ref;
    private int port = -1;
    public URL(String protocol, String path) { this.protocol = protocol; this.path = path; }
    public URL(String protocol, String host, int port, String file) throws MalformedURLException { this(protocol + "://" + host + (port < 0 ? "" : ":" + port) + file); }
    public URL(String protocol, String host, String file) throws MalformedURLException { this(protocol, host, -1, file); }
    public URL(String s) throws MalformedURLException { this((URL) null, s); }
    public URL(URL base, String s) throws MalformedURLException {  // as URLStreamHandler.parseURL
        s = s.trim();
        int colon = s.indexOf(':'), slash = s.indexOf('/');
        String p = colon > 0 && (slash < 0 || colon < slash) && s.charAt(0) != '#' ? s.substring(0, colon) : null;
        if (p != null && !(Character.isLetter(p.charAt(0)) && p.chars().allMatch(c -> Character.isLetterOrDigit(c) || c == '.' || c == '+' || c == '-'))) p = null;
        if (p != null) { s = s.substring(colon + 1); p = p.toLowerCase(); if (base != null && (!p.equals(base.protocol) || s.startsWith("/"))) base = null; }
        protocol = p != null ? p : base != null ? base.protocol : null;
        if (protocol == null) throw new MalformedURLException("no protocol: " + s);
        if (!java.util.List.of("file", "resource", "http", "https", "jar", "ftp", "mailto").contains(protocol)) throw new MalformedURLException("unknown protocol: " + protocol);
        int hash = s.indexOf('#');
        if (base != null && s.isEmpty()) ref = base.ref;
        if (hash >= 0) { ref = s.substring(hash + 1); s = s.substring(0, hash); }
        boolean only = false;
        if (base != null) { authority = base.authority; host = base.host; port = base.port; path = base.path; if (s.isEmpty()) query = base.query; }
        int q = s.indexOf('?');
        if (q >= 0) { query = s.substring(q + 1); only = q == 0; s = s.substring(0, q); }
        if (s.startsWith("//") && !s.startsWith("////")) {
            int e = s.indexOf('/', 2);
            authority = e < 0 ? s.substring(2) : s.substring(2, e);
            s = e < 0 ? "" : s.substring(e);
            path = "";
            host = authority.substring(authority.lastIndexOf('@') + 1);
            port = -1;
            int c = host.lastIndexOf(':');
            if (c >= 0 && c > host.indexOf(']')) {
                try { if (c + 1 < host.length()) port = Integer.parseInt(host.substring(c + 1)); } catch (NumberFormatException x) { throw new MalformedURLException("For input string: \"" + host.substring(c + 1) + "\""); }
                host = host.substring(0, c);
            }
        }
        if (!s.isEmpty()) {
            if (s.startsWith("/")) path = s;
            else if (!path.isEmpty()) path = path.substring(0, path.lastIndexOf('/') + 1) + s;
            else { path = (authority != null ? "/" : "") + s; return; }
        } else if (only) path = path.substring(0, Math.max(0, path.lastIndexOf('/')) ) + "/";
        for (int i; (i = path.indexOf("/./")) >= 0; ) path = path.substring(0, i) + path.substring(i + 2);
        for (int i = 0; (i = path.indexOf("/../", i)) >= 0; ) {
            int from = i > 0 ? path.lastIndexOf('/', i - 1) : -1;
            if (from >= 0 && !path.startsWith("/../", from)) { path = path.substring(0, from) + path.substring(i + 3); i = 0; } else i += 3;
        }
        while (path.endsWith("/..")) { int i = path.length() - 3, from = path.lastIndexOf('/', i - 1); if (from < 0) break; path = path.substring(0, from + 1); }
        if (path.startsWith("./") && path.length() > 2) path = path.substring(2);
        if (path.endsWith("/.")) path = path.substring(0, path.length() - 1);
    }
    public static URL of(URI u, Object handler) throws MalformedURLException { return new URL(u.toString()); }
    public String getProtocol() { return protocol; }
    public String getPath() { return path; }
    public String getFile() { return query == null ? path : path + "?" + query; }
    public String getHost() { return host; }
    public int getPort() { return port; }
    public int getDefaultPort() { return protocol.equals("http") ? 80 : protocol.equals("https") ? 443 : protocol.equals("ftp") ? 21 : -1; }
    public String getAuthority() { return authority; }
    public String getUserInfo() { int i = authority == null ? -1 : authority.lastIndexOf('@'); return i < 0 ? null : authority.substring(0, i); }
    public String getQuery() { return query; }
    public String getRef() { return ref; }
    public boolean sameFile(URL u) { return protocol.equals(u.protocol) && host.equalsIgnoreCase(u.host) && getFile().equals(u.getFile()) && (port < 0 ? getDefaultPort() : port) == (u.port < 0 ? u.getDefaultPort() : u.port); }
    public InputStream openStream() throws IOException {
        if (protocol.equals("file")) return new FileInputStream(path);
        byte[] b = protocol.equals("resource") ? ClassLoader.bytesOf(path) : null;
        if (b == null) throw new FileNotFoundException(toString());
        return new ByteArrayInputStream(b);
    }
    public URLConnection openConnection() throws IOException { return new URLConnection(this); }
    public String toExternalForm() { return protocol + ":" + (authority != null && !authority.isEmpty() ? "//" + authority : "") + getFile() + (ref == null ? "" : "#" + ref); }
    public String toString() { return toExternalForm(); }
    public URI toURI() throws URISyntaxException { return new URI(toString()); }
    public boolean equals(Object o) { return o instanceof URL u && sameFile(u) && java.util.Objects.equals(ref, u.ref); }
    public int hashCode() { return toString().hashCode(); }
}
//// java/net/URLConnection
package java.net;
import java.io.*;
public class URLConnection {
    private final URL url;
    URLConnection(URL u) { url = u; }
    public void connect() {}
    public void setConnectTimeout(int i) {}
    public void setReadTimeout(int i) {}
    public int getContentLength() { return -1; }
    public URL getURL() { return url; }
    public InputStream getInputStream() throws IOException { return url.openStream(); }
}
//// java/nio/Buffer
package java.nio;
public abstract class Buffer {
    long address; int capacity, limit, position, mark = -1, shift; Object base; Object keeper; boolean big, readOnly;
    static final jdk.internal.misc.Unsafe U = jdk.internal.misc.Unsafe.getUnsafe();
    public final int capacity() { return capacity; }
    public final int position() { return position; }
    public final int limit() { return limit; }
    public final int remaining() { return Math.max(0, limit - position); }
    public final boolean hasRemaining() { return position < limit; }
    public boolean isReadOnly() { return readOnly; }
    public boolean isDirect() { return base == null; }
    public final boolean hasArray() { return base != null && !readOnly; }
    public Object array() { if (!hasArray()) throw new UnsupportedOperationException(); return base; }
    public final int arrayOffset() { return (int) ((address - 16) >> shift); }
    Buffer setPosition(int p) { if (p < 0 || p > limit) throw new IllegalArgumentException("newPosition " + p + ", limit " + limit); position = p; if (mark > p) mark = -1; return this; }
    Buffer setLimit(int l) { if (l < 0 || l > capacity) throw new IllegalArgumentException("newLimit " + l + ", capacity " + capacity); limit = l; if (position > l) position = l; return this; }
    public Buffer position(int p) { return setPosition(p); }
    public Buffer limit(int l) { return setLimit(l); }
    public Buffer clear() { position = 0; limit = capacity; mark = -1; return this; }
    public Buffer flip() { limit = position; position = 0; mark = -1; return this; }
    public Buffer rewind() { position = 0; mark = -1; return this; }
    public Buffer mark() { mark = position; return this; }
    public Buffer reset() { if (mark < 0) throw new InvalidMarkException(); position = mark; return this; }
    final long next(int n) { int p = position; if (limit - p < n) throw new BufferUnderflowException(); position = p + n; return address + ((long) p << shift); }
    final long nextPut(int n) { if (readOnly) throw new ReadOnlyBufferException(); int p = position; if (limit - p < n) throw new BufferOverflowException(); position = p + n; return address + ((long) p << shift); }
    final long at(int i, int n) { if (i < 0 || n > limit - i) throw new IndexOutOfBoundsException("" + i); return address + ((long) i << shift); }
    void share(Buffer b, long a, int n, int sh) { base = b.base; keeper = b.keeper == null ? b : b.keeper; address = a; capacity = limit = n; shift = sh; big = b.big; readOnly = b.readOnly; }
    public String toString() { return getClass().getName() + "[pos=" + position + " lim=" + limit + " cap=" + capacity + "]"; }
}
//// java/nio/InvalidMarkException
package java.nio;
public class InvalidMarkException extends IllegalStateException {}
//// java/nio/BufferUnderflowException
package java.nio;
public class BufferUnderflowException extends RuntimeException {}
//// java/nio/BufferOverflowException
package java.nio;
public class BufferOverflowException extends RuntimeException {}
//// java/nio/ReadOnlyBufferException
package java.nio;
public class ReadOnlyBufferException extends UnsupportedOperationException {}
//// java/nio/ByteOrder
package java.nio;
public final class ByteOrder {
    public static final ByteOrder BIG_ENDIAN = new ByteOrder("BIG_ENDIAN"), LITTLE_ENDIAN = new ByteOrder("LITTLE_ENDIAN");
    private final String name;
    private ByteOrder(String n) { name = n; }
    public static ByteOrder nativeOrder() { return LITTLE_ENDIAN; }
    public String toString() { return name; }
}
//// java/nio/ByteBuffer
package java.nio;
public class ByteBuffer extends Buffer implements Comparable<ByteBuffer> {
    ByteBuffer() {}
    ByteBuffer(byte[] a, int off, int n) { base = a; address = 16; shift = 0; capacity = a.length; position = off; limit = off + n; big = true; }
    ByteBuffer(Buffer b, long at, int n) { share(b, at, n, 0); }
    public static ByteBuffer allocate(int n) { if (n < 0) throw new IllegalArgumentException("capacity < 0"); return new ByteBuffer(new byte[n], 0, n); }
    public static ByteBuffer wrap(byte[] a) { return new ByteBuffer(a, 0, a.length); }
    public static ByteBuffer wrap(byte[] a, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, a.length); return new ByteBuffer(a, off, n); }
    public byte[] array() { return (byte[]) super.array(); }
    public byte get() { long a = next(1); return U.getByte(base, a); }
    public byte get(int i) { long a = at(i, 1); return U.getByte(base, a); }
    public ByteBuffer put(byte v) { long a = nextPut(1); U.putByte(base, a, v); return this; }
    public ByteBuffer put(int i, byte v) { long a = at(i, 1); if (readOnly) throw new ReadOnlyBufferException(); U.putByte(base, a, v); return this; }
    public ByteBuffer get(byte[] d) { return get(d, 0, d.length); }
    public ByteBuffer get(byte[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = next(n); U.copyMemory(base, a, d, 16 + off, n); return this; }
    public ByteBuffer get(int at, byte[] d) { for (int i = 0; i < d.length; i++) d[i] = get(at + i); return this; }
    public ByteBuffer get(int at, byte[] d, int off, int n) { for (int i = 0; i < n; i++) d[off + i] = get(at + i); return this; }
    public ByteBuffer put(byte[] d) { return put(d, 0, d.length); }
    public ByteBuffer put(byte[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = nextPut(n); if (!big || 1 == 1) U.copyMemory(d, 16 + ((long) off << 0), base, a, (long) n << 0); else for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); U.putByte(base, p, d[off + i]); } return this; }
    public ByteBuffer put(ByteBuffer b) { int n = b.remaining(); if (n > remaining()) throw new BufferOverflowException(); if (b.big == big || 1 == 1) U.copyMemory(b.base, b.next(n), base, nextPut(n), (long) n << 0); else while (n-- > 0) put(b.get()); return this; }
    public ByteBuffer slice() { return new ByteBuffer(this, address + ((long) position << shift), remaining()); }
    public ByteBuffer slice(int i, int n) { return new ByteBuffer(this, at(i, n), n); }
    public ByteBuffer duplicate() { ByteBuffer b = new ByteBuffer(this, address, capacity); b.limit = limit; b.position = position; b.mark = mark; b.big = true; return b; }
    public ByteBuffer asReadOnlyBuffer() { ByteBuffer b = duplicate(); b.readOnly = true; return b; }
    public ByteBuffer compact() { int n = remaining(); U.copyMemory(base, address + ((long) position << shift), base, address, (long) n << shift); position = n; limit = capacity; mark = -1; return this; }
    public ByteBuffer position(int p) { setPosition(p); return this; }
    public ByteBuffer limit(int l) { setLimit(l); return this; }
    public ByteBuffer clear() { super.clear(); return this; }
    public ByteBuffer flip() { super.flip(); return this; }
    public ByteBuffer rewind() { super.rewind(); return this; }
    public ByteBuffer mark() { super.mark(); return this; }
    public ByteBuffer reset() { super.reset(); return this; }
    public ByteBuffer order(ByteOrder o) { big = o == ByteOrder.BIG_ENDIAN; return this; }
    public static ByteBuffer allocateDirect(int n) { ByteBuffer b = new ByteBuffer(); b.address = U.allocateMemory(Math.max(1, n)); b.capacity = b.limit = n; b.big = true; return b; }
    public ByteOrder order() { return big ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN; }
    public int compareTo(ByteBuffer b) { int n = Math.min(remaining(), b.remaining()); for (int i = 0; i < n; i++) { int c = Byte.compare(get(position + i), b.get(b.position + i)); if (c != 0) return c; } return remaining() - b.remaining(); }
    public boolean equals(Object o) { return o instanceof ByteBuffer b && b.remaining() == remaining() && compareTo(b) == 0; }
    public int hashCode() { int h = 1; for (int i = limit - 1; i >= position; i--) h = 31 * h + (int) get(i); return h; }
    public char getChar() { long a = next(2); return big ? Character.reverseBytes(U.getChar(base, a)) : U.getChar(base, a); }
    public char getChar(int i) { long a = at(i, 2); return big ? Character.reverseBytes(U.getChar(base, a)) : U.getChar(base, a); }
    public ByteBuffer putChar(char v) { long a = nextPut(2); U.putChar(base, a, big ? Character.reverseBytes(v) : v); return this; }
    public ByteBuffer putChar(int i, char v) { long a = at(i, 2); U.putChar(base, a, big ? Character.reverseBytes(v) : v); return this; }
    public CharBuffer asCharBuffer() { return new CharBuffer(this, address + position, remaining() >> 1); }
    public short getShort() { long a = next(2); return big ? Short.reverseBytes(U.getShort(base, a)) : U.getShort(base, a); }
    public short getShort(int i) { long a = at(i, 2); return big ? Short.reverseBytes(U.getShort(base, a)) : U.getShort(base, a); }
    public ByteBuffer putShort(short v) { long a = nextPut(2); U.putShort(base, a, big ? Short.reverseBytes(v) : v); return this; }
    public ByteBuffer putShort(int i, short v) { long a = at(i, 2); U.putShort(base, a, big ? Short.reverseBytes(v) : v); return this; }
    public ShortBuffer asShortBuffer() { return new ShortBuffer(this, address + position, remaining() >> 1); }
    public int getInt() { long a = next(4); return big ? Integer.reverseBytes(U.getInt(base, a)) : U.getInt(base, a); }
    public int getInt(int i) { long a = at(i, 4); return big ? Integer.reverseBytes(U.getInt(base, a)) : U.getInt(base, a); }
    public ByteBuffer putInt(int v) { long a = nextPut(4); U.putInt(base, a, big ? Integer.reverseBytes(v) : v); return this; }
    public ByteBuffer putInt(int i, int v) { long a = at(i, 4); U.putInt(base, a, big ? Integer.reverseBytes(v) : v); return this; }
    public IntBuffer asIntBuffer() { return new IntBuffer(this, address + position, remaining() >> 2); }
    public long getLong() { long a = next(8); return big ? Long.reverseBytes(U.getLong(base, a)) : U.getLong(base, a); }
    public long getLong(int i) { long a = at(i, 8); return big ? Long.reverseBytes(U.getLong(base, a)) : U.getLong(base, a); }
    public ByteBuffer putLong(long v) { long a = nextPut(8); U.putLong(base, a, big ? Long.reverseBytes(v) : v); return this; }
    public ByteBuffer putLong(int i, long v) { long a = at(i, 8); U.putLong(base, a, big ? Long.reverseBytes(v) : v); return this; }
    public LongBuffer asLongBuffer() { return new LongBuffer(this, address + position, remaining() >> 3); }
    public float getFloat() { long a = next(4); return big ? Float.intBitsToFloat(Integer.reverseBytes(U.getInt(base, a))) : U.getFloat(base, a); }
    public float getFloat(int i) { long a = at(i, 4); return big ? Float.intBitsToFloat(Integer.reverseBytes(U.getInt(base, a))) : U.getFloat(base, a); }
    public ByteBuffer putFloat(float v) { long a = nextPut(4); if (big) U.putInt(base, a, Integer.reverseBytes(Float.floatToRawIntBits(v))); else U.putFloat(base, a, v); return this; }
    public ByteBuffer putFloat(int i, float v) { long a = at(i, 4); if (big) U.putInt(base, a, Integer.reverseBytes(Float.floatToRawIntBits(v))); else U.putFloat(base, a, v); return this; }
    public FloatBuffer asFloatBuffer() { return new FloatBuffer(this, address + position, remaining() >> 2); }
    public double getDouble() { long a = next(8); return big ? Double.longBitsToDouble(Long.reverseBytes(U.getLong(base, a))) : U.getDouble(base, a); }
    public double getDouble(int i) { long a = at(i, 8); return big ? Double.longBitsToDouble(Long.reverseBytes(U.getLong(base, a))) : U.getDouble(base, a); }
    public ByteBuffer putDouble(double v) { long a = nextPut(8); if (big) U.putLong(base, a, Long.reverseBytes(Double.doubleToRawLongBits(v))); else U.putDouble(base, a, v); return this; }
    public ByteBuffer putDouble(int i, double v) { long a = at(i, 8); if (big) U.putLong(base, a, Long.reverseBytes(Double.doubleToRawLongBits(v))); else U.putDouble(base, a, v); return this; }
    public DoubleBuffer asDoubleBuffer() { return new DoubleBuffer(this, address + position, remaining() >> 3); }
}
//// java/nio/CharBuffer
package java.nio;
public class CharBuffer extends Buffer implements Comparable<CharBuffer> {
    CharBuffer() {}
    CharBuffer(char[] a, int off, int n) { base = a; address = 16; shift = 1; capacity = a.length; position = off; limit = off + n;  }
    CharBuffer(Buffer b, long at, int n) { share(b, at, n, 1); }
    public static CharBuffer allocate(int n) { if (n < 0) throw new IllegalArgumentException("capacity < 0"); return new CharBuffer(new char[n], 0, n); }
    public static CharBuffer wrap(char[] a) { return new CharBuffer(a, 0, a.length); }
    public static CharBuffer wrap(char[] a, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, a.length); return new CharBuffer(a, off, n); }
    public char[] array() { return (char[]) super.array(); }
    public char get() { long a = next(1); return (big ? Character.reverseBytes(U.getChar(base, a)) : U.getChar(base, a)); }
    public char get(int i) { long a = at(i, 1); return (big ? Character.reverseBytes(U.getChar(base, a)) : U.getChar(base, a)); }
    public CharBuffer put(char v) { long a = nextPut(1); U.putChar(base, a, big ? Character.reverseBytes(v) : v); return this; }
    public CharBuffer put(int i, char v) { long a = at(i, 1); if (readOnly) throw new ReadOnlyBufferException(); U.putChar(base, a, big ? Character.reverseBytes(v) : v); return this; }
    public CharBuffer get(char[] d) { return get(d, 0, d.length); }
    public CharBuffer get(char[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = next(n); for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); d[off + i] = (big ? Character.reverseBytes(U.getChar(base, p)) : U.getChar(base, p)); } return this; }
    public CharBuffer get(int at, char[] d) { for (int i = 0; i < d.length; i++) d[i] = get(at + i); return this; }
    public CharBuffer get(int at, char[] d, int off, int n) { for (int i = 0; i < n; i++) d[off + i] = get(at + i); return this; }
    public CharBuffer put(char[] d) { return put(d, 0, d.length); }
    public CharBuffer put(char[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = nextPut(n); if (!big || 2 == 1) U.copyMemory(d, 16 + ((long) off << 1), base, a, (long) n << 1); else for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); U.putChar(base, p, big ? Character.reverseBytes(d[off + i]) : d[off + i]); } return this; }
    public CharBuffer put(CharBuffer b) { int n = b.remaining(); if (n > remaining()) throw new BufferOverflowException(); if (b.big == big || 2 == 1) U.copyMemory(b.base, b.next(n), base, nextPut(n), (long) n << 1); else while (n-- > 0) put(b.get()); return this; }
    public CharBuffer slice() { return new CharBuffer(this, address + ((long) position << shift), remaining()); }
    public CharBuffer slice(int i, int n) { return new CharBuffer(this, at(i, n), n); }
    public CharBuffer duplicate() { CharBuffer b = new CharBuffer(this, address, capacity); b.limit = limit; b.position = position; b.mark = mark;  return b; }
    public CharBuffer asReadOnlyBuffer() { CharBuffer b = duplicate(); b.readOnly = true; return b; }
    public CharBuffer compact() { int n = remaining(); U.copyMemory(base, address + ((long) position << shift), base, address, (long) n << shift); position = n; limit = capacity; mark = -1; return this; }
    public CharBuffer position(int p) { setPosition(p); return this; }
    public CharBuffer limit(int l) { setLimit(l); return this; }
    public CharBuffer clear() { super.clear(); return this; }
    public CharBuffer flip() { super.flip(); return this; }
    public CharBuffer rewind() { super.rewind(); return this; }
    public CharBuffer mark() { super.mark(); return this; }
    public CharBuffer reset() { super.reset(); return this; }
    public ByteOrder order() { return big ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN; }
    public int compareTo(CharBuffer b) { int n = Math.min(remaining(), b.remaining()); for (int i = 0; i < n; i++) { int c = Character.compare(get(position + i), b.get(b.position + i)); if (c != 0) return c; } return remaining() - b.remaining(); }
    public boolean equals(Object o) { return o instanceof CharBuffer b && b.remaining() == remaining() && compareTo(b) == 0; }
    public int hashCode() { int h = 1; for (int i = limit - 1; i >= position; i--) h = 31 * h + (int) get(i); return h; }
    public char charAt(int i) { return get(position + i); }
    public int length() { return remaining(); }
    public String toString() { char[] c = new char[remaining()]; duplicate().get(c); return new String(c); }
}
//// java/nio/ShortBuffer
package java.nio;
public class ShortBuffer extends Buffer implements Comparable<ShortBuffer> {
    ShortBuffer() {}
    ShortBuffer(short[] a, int off, int n) { base = a; address = 16; shift = 1; capacity = a.length; position = off; limit = off + n;  }
    ShortBuffer(Buffer b, long at, int n) { share(b, at, n, 1); }
    public static ShortBuffer allocate(int n) { if (n < 0) throw new IllegalArgumentException("capacity < 0"); return new ShortBuffer(new short[n], 0, n); }
    public static ShortBuffer wrap(short[] a) { return new ShortBuffer(a, 0, a.length); }
    public static ShortBuffer wrap(short[] a, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, a.length); return new ShortBuffer(a, off, n); }
    public short[] array() { return (short[]) super.array(); }
    public short get() { long a = next(1); return (big ? Short.reverseBytes(U.getShort(base, a)) : U.getShort(base, a)); }
    public short get(int i) { long a = at(i, 1); return (big ? Short.reverseBytes(U.getShort(base, a)) : U.getShort(base, a)); }
    public ShortBuffer put(short v) { long a = nextPut(1); U.putShort(base, a, big ? Short.reverseBytes(v) : v); return this; }
    public ShortBuffer put(int i, short v) { long a = at(i, 1); if (readOnly) throw new ReadOnlyBufferException(); U.putShort(base, a, big ? Short.reverseBytes(v) : v); return this; }
    public ShortBuffer get(short[] d) { return get(d, 0, d.length); }
    public ShortBuffer get(short[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = next(n); for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); d[off + i] = (big ? Short.reverseBytes(U.getShort(base, p)) : U.getShort(base, p)); } return this; }
    public ShortBuffer get(int at, short[] d) { for (int i = 0; i < d.length; i++) d[i] = get(at + i); return this; }
    public ShortBuffer get(int at, short[] d, int off, int n) { for (int i = 0; i < n; i++) d[off + i] = get(at + i); return this; }
    public ShortBuffer put(short[] d) { return put(d, 0, d.length); }
    public ShortBuffer put(short[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = nextPut(n); if (!big || 2 == 1) U.copyMemory(d, 16 + ((long) off << 1), base, a, (long) n << 1); else for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); U.putShort(base, p, big ? Short.reverseBytes(d[off + i]) : d[off + i]); } return this; }
    public ShortBuffer put(ShortBuffer b) { int n = b.remaining(); if (n > remaining()) throw new BufferOverflowException(); if (b.big == big || 2 == 1) U.copyMemory(b.base, b.next(n), base, nextPut(n), (long) n << 1); else while (n-- > 0) put(b.get()); return this; }
    public ShortBuffer slice() { return new ShortBuffer(this, address + ((long) position << shift), remaining()); }
    public ShortBuffer slice(int i, int n) { return new ShortBuffer(this, at(i, n), n); }
    public ShortBuffer duplicate() { ShortBuffer b = new ShortBuffer(this, address, capacity); b.limit = limit; b.position = position; b.mark = mark;  return b; }
    public ShortBuffer asReadOnlyBuffer() { ShortBuffer b = duplicate(); b.readOnly = true; return b; }
    public ShortBuffer compact() { int n = remaining(); U.copyMemory(base, address + ((long) position << shift), base, address, (long) n << shift); position = n; limit = capacity; mark = -1; return this; }
    public ShortBuffer position(int p) { setPosition(p); return this; }
    public ShortBuffer limit(int l) { setLimit(l); return this; }
    public ShortBuffer clear() { super.clear(); return this; }
    public ShortBuffer flip() { super.flip(); return this; }
    public ShortBuffer rewind() { super.rewind(); return this; }
    public ShortBuffer mark() { super.mark(); return this; }
    public ShortBuffer reset() { super.reset(); return this; }
    public ByteOrder order() { return big ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN; }
    public int compareTo(ShortBuffer b) { int n = Math.min(remaining(), b.remaining()); for (int i = 0; i < n; i++) { int c = Short.compare(get(position + i), b.get(b.position + i)); if (c != 0) return c; } return remaining() - b.remaining(); }
    public boolean equals(Object o) { return o instanceof ShortBuffer b && b.remaining() == remaining() && compareTo(b) == 0; }
    public int hashCode() { int h = 1; for (int i = limit - 1; i >= position; i--) h = 31 * h + (int) get(i); return h; }
}
//// java/nio/IntBuffer
package java.nio;
public class IntBuffer extends Buffer implements Comparable<IntBuffer> {
    IntBuffer() {}
    IntBuffer(int[] a, int off, int n) { base = a; address = 16; shift = 2; capacity = a.length; position = off; limit = off + n;  }
    IntBuffer(Buffer b, long at, int n) { share(b, at, n, 2); }
    public static IntBuffer allocate(int n) { if (n < 0) throw new IllegalArgumentException("capacity < 0"); return new IntBuffer(new int[n], 0, n); }
    public static IntBuffer wrap(int[] a) { return new IntBuffer(a, 0, a.length); }
    public static IntBuffer wrap(int[] a, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, a.length); return new IntBuffer(a, off, n); }
    public int[] array() { return (int[]) super.array(); }
    public int get() { long a = next(1); return (big ? Integer.reverseBytes(U.getInt(base, a)) : U.getInt(base, a)); }
    public int get(int i) { long a = at(i, 1); return (big ? Integer.reverseBytes(U.getInt(base, a)) : U.getInt(base, a)); }
    public IntBuffer put(int v) { long a = nextPut(1); U.putInt(base, a, big ? Integer.reverseBytes(v) : v); return this; }
    public IntBuffer put(int i, int v) { long a = at(i, 1); if (readOnly) throw new ReadOnlyBufferException(); U.putInt(base, a, big ? Integer.reverseBytes(v) : v); return this; }
    public IntBuffer get(int[] d) { return get(d, 0, d.length); }
    public IntBuffer get(int[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = next(n); for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); d[off + i] = (big ? Integer.reverseBytes(U.getInt(base, p)) : U.getInt(base, p)); } return this; }
    public IntBuffer get(int at, int[] d) { for (int i = 0; i < d.length; i++) d[i] = get(at + i); return this; }
    public IntBuffer get(int at, int[] d, int off, int n) { for (int i = 0; i < n; i++) d[off + i] = get(at + i); return this; }
    public IntBuffer put(int[] d) { return put(d, 0, d.length); }
    public IntBuffer put(int[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = nextPut(n); if (!big || 4 == 1) U.copyMemory(d, 16 + ((long) off << 2), base, a, (long) n << 2); else for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); U.putInt(base, p, big ? Integer.reverseBytes(d[off + i]) : d[off + i]); } return this; }
    public IntBuffer put(IntBuffer b) { int n = b.remaining(); if (n > remaining()) throw new BufferOverflowException(); if (b.big == big || 4 == 1) U.copyMemory(b.base, b.next(n), base, nextPut(n), (long) n << 2); else while (n-- > 0) put(b.get()); return this; }
    public IntBuffer slice() { return new IntBuffer(this, address + ((long) position << shift), remaining()); }
    public IntBuffer slice(int i, int n) { return new IntBuffer(this, at(i, n), n); }
    public IntBuffer duplicate() { IntBuffer b = new IntBuffer(this, address, capacity); b.limit = limit; b.position = position; b.mark = mark;  return b; }
    public IntBuffer asReadOnlyBuffer() { IntBuffer b = duplicate(); b.readOnly = true; return b; }
    public IntBuffer compact() { int n = remaining(); U.copyMemory(base, address + ((long) position << shift), base, address, (long) n << shift); position = n; limit = capacity; mark = -1; return this; }
    public IntBuffer position(int p) { setPosition(p); return this; }
    public IntBuffer limit(int l) { setLimit(l); return this; }
    public IntBuffer clear() { super.clear(); return this; }
    public IntBuffer flip() { super.flip(); return this; }
    public IntBuffer rewind() { super.rewind(); return this; }
    public IntBuffer mark() { super.mark(); return this; }
    public IntBuffer reset() { super.reset(); return this; }
    public ByteOrder order() { return big ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN; }
    public int compareTo(IntBuffer b) { int n = Math.min(remaining(), b.remaining()); for (int i = 0; i < n; i++) { int c = Integer.compare(get(position + i), b.get(b.position + i)); if (c != 0) return c; } return remaining() - b.remaining(); }
    public boolean equals(Object o) { return o instanceof IntBuffer b && b.remaining() == remaining() && compareTo(b) == 0; }
    public int hashCode() { int h = 1; for (int i = limit - 1; i >= position; i--) h = 31 * h + (int) get(i); return h; }
}
//// java/nio/LongBuffer
package java.nio;
public class LongBuffer extends Buffer implements Comparable<LongBuffer> {
    LongBuffer() {}
    LongBuffer(long[] a, int off, int n) { base = a; address = 16; shift = 3; capacity = a.length; position = off; limit = off + n;  }
    LongBuffer(Buffer b, long at, int n) { share(b, at, n, 3); }
    public static LongBuffer allocate(int n) { if (n < 0) throw new IllegalArgumentException("capacity < 0"); return new LongBuffer(new long[n], 0, n); }
    public static LongBuffer wrap(long[] a) { return new LongBuffer(a, 0, a.length); }
    public static LongBuffer wrap(long[] a, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, a.length); return new LongBuffer(a, off, n); }
    public long[] array() { return (long[]) super.array(); }
    public long get() { long a = next(1); return (big ? Long.reverseBytes(U.getLong(base, a)) : U.getLong(base, a)); }
    public long get(int i) { long a = at(i, 1); return (big ? Long.reverseBytes(U.getLong(base, a)) : U.getLong(base, a)); }
    public LongBuffer put(long v) { long a = nextPut(1); U.putLong(base, a, big ? Long.reverseBytes(v) : v); return this; }
    public LongBuffer put(int i, long v) { long a = at(i, 1); if (readOnly) throw new ReadOnlyBufferException(); U.putLong(base, a, big ? Long.reverseBytes(v) : v); return this; }
    public LongBuffer get(long[] d) { return get(d, 0, d.length); }
    public LongBuffer get(long[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = next(n); for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); d[off + i] = (big ? Long.reverseBytes(U.getLong(base, p)) : U.getLong(base, p)); } return this; }
    public LongBuffer get(int at, long[] d) { for (int i = 0; i < d.length; i++) d[i] = get(at + i); return this; }
    public LongBuffer get(int at, long[] d, int off, int n) { for (int i = 0; i < n; i++) d[off + i] = get(at + i); return this; }
    public LongBuffer put(long[] d) { return put(d, 0, d.length); }
    public LongBuffer put(long[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = nextPut(n); if (!big || 8 == 1) U.copyMemory(d, 16 + ((long) off << 3), base, a, (long) n << 3); else for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); U.putLong(base, p, big ? Long.reverseBytes(d[off + i]) : d[off + i]); } return this; }
    public LongBuffer put(LongBuffer b) { int n = b.remaining(); if (n > remaining()) throw new BufferOverflowException(); if (b.big == big || 8 == 1) U.copyMemory(b.base, b.next(n), base, nextPut(n), (long) n << 3); else while (n-- > 0) put(b.get()); return this; }
    public LongBuffer slice() { return new LongBuffer(this, address + ((long) position << shift), remaining()); }
    public LongBuffer slice(int i, int n) { return new LongBuffer(this, at(i, n), n); }
    public LongBuffer duplicate() { LongBuffer b = new LongBuffer(this, address, capacity); b.limit = limit; b.position = position; b.mark = mark;  return b; }
    public LongBuffer asReadOnlyBuffer() { LongBuffer b = duplicate(); b.readOnly = true; return b; }
    public LongBuffer compact() { int n = remaining(); U.copyMemory(base, address + ((long) position << shift), base, address, (long) n << shift); position = n; limit = capacity; mark = -1; return this; }
    public LongBuffer position(int p) { setPosition(p); return this; }
    public LongBuffer limit(int l) { setLimit(l); return this; }
    public LongBuffer clear() { super.clear(); return this; }
    public LongBuffer flip() { super.flip(); return this; }
    public LongBuffer rewind() { super.rewind(); return this; }
    public LongBuffer mark() { super.mark(); return this; }
    public LongBuffer reset() { super.reset(); return this; }
    public ByteOrder order() { return big ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN; }
    public int compareTo(LongBuffer b) { int n = Math.min(remaining(), b.remaining()); for (int i = 0; i < n; i++) { int c = Long.compare(get(position + i), b.get(b.position + i)); if (c != 0) return c; } return remaining() - b.remaining(); }
    public boolean equals(Object o) { return o instanceof LongBuffer b && b.remaining() == remaining() && compareTo(b) == 0; }
    public int hashCode() { int h = 1; for (int i = limit - 1; i >= position; i--) h = 31 * h + (int) get(i); return h; }
}
//// java/nio/FloatBuffer
package java.nio;
public class FloatBuffer extends Buffer implements Comparable<FloatBuffer> {
    FloatBuffer() {}
    FloatBuffer(float[] a, int off, int n) { base = a; address = 16; shift = 2; capacity = a.length; position = off; limit = off + n;  }
    FloatBuffer(Buffer b, long at, int n) { share(b, at, n, 2); }
    public static FloatBuffer allocate(int n) { if (n < 0) throw new IllegalArgumentException("capacity < 0"); return new FloatBuffer(new float[n], 0, n); }
    public static FloatBuffer wrap(float[] a) { return new FloatBuffer(a, 0, a.length); }
    public static FloatBuffer wrap(float[] a, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, a.length); return new FloatBuffer(a, off, n); }
    public float[] array() { return (float[]) super.array(); }
    public float get() { long a = next(1); return (big ? Float.intBitsToFloat(Integer.reverseBytes(U.getInt(base, a))) : U.getFloat(base, a)); }
    public float get(int i) { long a = at(i, 1); return (big ? Float.intBitsToFloat(Integer.reverseBytes(U.getInt(base, a))) : U.getFloat(base, a)); }
    public FloatBuffer put(float v) { long a = nextPut(1); if (big) U.putInt(base, a, Integer.reverseBytes(Float.floatToRawIntBits(v))); else U.putFloat(base, a, v); return this; }
    public FloatBuffer put(int i, float v) { long a = at(i, 1); if (readOnly) throw new ReadOnlyBufferException(); if (big) U.putInt(base, a, Integer.reverseBytes(Float.floatToRawIntBits(v))); else U.putFloat(base, a, v); return this; }
    public FloatBuffer get(float[] d) { return get(d, 0, d.length); }
    public FloatBuffer get(float[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = next(n); for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); d[off + i] = (big ? Float.intBitsToFloat(Integer.reverseBytes(U.getInt(base, p))) : U.getFloat(base, p)); } return this; }
    public FloatBuffer get(int at, float[] d) { for (int i = 0; i < d.length; i++) d[i] = get(at + i); return this; }
    public FloatBuffer get(int at, float[] d, int off, int n) { for (int i = 0; i < n; i++) d[off + i] = get(at + i); return this; }
    public FloatBuffer put(float[] d) { return put(d, 0, d.length); }
    public FloatBuffer put(float[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = nextPut(n); if (!big || 4 == 1) U.copyMemory(d, 16 + ((long) off << 2), base, a, (long) n << 2); else for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); if (big) U.putInt(base, p, Integer.reverseBytes(Float.floatToRawIntBits(d[off + i]))); else U.putFloat(base, p, d[off + i]); } return this; }
    public FloatBuffer put(FloatBuffer b) { int n = b.remaining(); if (n > remaining()) throw new BufferOverflowException(); if (b.big == big || 4 == 1) U.copyMemory(b.base, b.next(n), base, nextPut(n), (long) n << 2); else while (n-- > 0) put(b.get()); return this; }
    public FloatBuffer slice() { return new FloatBuffer(this, address + ((long) position << shift), remaining()); }
    public FloatBuffer slice(int i, int n) { return new FloatBuffer(this, at(i, n), n); }
    public FloatBuffer duplicate() { FloatBuffer b = new FloatBuffer(this, address, capacity); b.limit = limit; b.position = position; b.mark = mark;  return b; }
    public FloatBuffer asReadOnlyBuffer() { FloatBuffer b = duplicate(); b.readOnly = true; return b; }
    public FloatBuffer compact() { int n = remaining(); U.copyMemory(base, address + ((long) position << shift), base, address, (long) n << shift); position = n; limit = capacity; mark = -1; return this; }
    public FloatBuffer position(int p) { setPosition(p); return this; }
    public FloatBuffer limit(int l) { setLimit(l); return this; }
    public FloatBuffer clear() { super.clear(); return this; }
    public FloatBuffer flip() { super.flip(); return this; }
    public FloatBuffer rewind() { super.rewind(); return this; }
    public FloatBuffer mark() { super.mark(); return this; }
    public FloatBuffer reset() { super.reset(); return this; }
    public ByteOrder order() { return big ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN; }
    public int compareTo(FloatBuffer b) { int n = Math.min(remaining(), b.remaining()); for (int i = 0; i < n; i++) { int c = Float.compare(get(position + i), b.get(b.position + i)); if (c != 0) return c; } return remaining() - b.remaining(); }
    public boolean equals(Object o) { return o instanceof FloatBuffer b && b.remaining() == remaining() && compareTo(b) == 0; }
    public int hashCode() { int h = 1; for (int i = limit - 1; i >= position; i--) h = 31 * h + (int) get(i); return h; }
}
//// java/nio/DoubleBuffer
package java.nio;
public class DoubleBuffer extends Buffer implements Comparable<DoubleBuffer> {
    DoubleBuffer() {}
    DoubleBuffer(double[] a, int off, int n) { base = a; address = 16; shift = 3; capacity = a.length; position = off; limit = off + n;  }
    DoubleBuffer(Buffer b, long at, int n) { share(b, at, n, 3); }
    public static DoubleBuffer allocate(int n) { if (n < 0) throw new IllegalArgumentException("capacity < 0"); return new DoubleBuffer(new double[n], 0, n); }
    public static DoubleBuffer wrap(double[] a) { return new DoubleBuffer(a, 0, a.length); }
    public static DoubleBuffer wrap(double[] a, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, a.length); return new DoubleBuffer(a, off, n); }
    public double[] array() { return (double[]) super.array(); }
    public double get() { long a = next(1); return (big ? Double.longBitsToDouble(Long.reverseBytes(U.getLong(base, a))) : U.getDouble(base, a)); }
    public double get(int i) { long a = at(i, 1); return (big ? Double.longBitsToDouble(Long.reverseBytes(U.getLong(base, a))) : U.getDouble(base, a)); }
    public DoubleBuffer put(double v) { long a = nextPut(1); if (big) U.putLong(base, a, Long.reverseBytes(Double.doubleToRawLongBits(v))); else U.putDouble(base, a, v); return this; }
    public DoubleBuffer put(int i, double v) { long a = at(i, 1); if (readOnly) throw new ReadOnlyBufferException(); if (big) U.putLong(base, a, Long.reverseBytes(Double.doubleToRawLongBits(v))); else U.putDouble(base, a, v); return this; }
    public DoubleBuffer get(double[] d) { return get(d, 0, d.length); }
    public DoubleBuffer get(double[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = next(n); for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); d[off + i] = (big ? Double.longBitsToDouble(Long.reverseBytes(U.getLong(base, p))) : U.getDouble(base, p)); } return this; }
    public DoubleBuffer get(int at, double[] d) { for (int i = 0; i < d.length; i++) d[i] = get(at + i); return this; }
    public DoubleBuffer get(int at, double[] d, int off, int n) { for (int i = 0; i < n; i++) d[off + i] = get(at + i); return this; }
    public DoubleBuffer put(double[] d) { return put(d, 0, d.length); }
    public DoubleBuffer put(double[] d, int off, int n) { java.util.Objects.checkFromIndexSize(off, n, d.length); long a = nextPut(n); if (!big || 8 == 1) U.copyMemory(d, 16 + ((long) off << 3), base, a, (long) n << 3); else for (int i = 0; i < n; i++) { long p = a + ((long) i << shift); if (big) U.putLong(base, p, Long.reverseBytes(Double.doubleToRawLongBits(d[off + i]))); else U.putDouble(base, p, d[off + i]); } return this; }
    public DoubleBuffer put(DoubleBuffer b) { int n = b.remaining(); if (n > remaining()) throw new BufferOverflowException(); if (b.big == big || 8 == 1) U.copyMemory(b.base, b.next(n), base, nextPut(n), (long) n << 3); else while (n-- > 0) put(b.get()); return this; }
    public DoubleBuffer slice() { return new DoubleBuffer(this, address + ((long) position << shift), remaining()); }
    public DoubleBuffer slice(int i, int n) { return new DoubleBuffer(this, at(i, n), n); }
    public DoubleBuffer duplicate() { DoubleBuffer b = new DoubleBuffer(this, address, capacity); b.limit = limit; b.position = position; b.mark = mark;  return b; }
    public DoubleBuffer asReadOnlyBuffer() { DoubleBuffer b = duplicate(); b.readOnly = true; return b; }
    public DoubleBuffer compact() { int n = remaining(); U.copyMemory(base, address + ((long) position << shift), base, address, (long) n << shift); position = n; limit = capacity; mark = -1; return this; }
    public DoubleBuffer position(int p) { setPosition(p); return this; }
    public DoubleBuffer limit(int l) { setLimit(l); return this; }
    public DoubleBuffer clear() { super.clear(); return this; }
    public DoubleBuffer flip() { super.flip(); return this; }
    public DoubleBuffer rewind() { super.rewind(); return this; }
    public DoubleBuffer mark() { super.mark(); return this; }
    public DoubleBuffer reset() { super.reset(); return this; }
    public ByteOrder order() { return big ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN; }
    public int compareTo(DoubleBuffer b) { int n = Math.min(remaining(), b.remaining()); for (int i = 0; i < n; i++) { int c = Double.compare(get(position + i), b.get(b.position + i)); if (c != 0) return c; } return remaining() - b.remaining(); }
    public boolean equals(Object o) { return o instanceof DoubleBuffer b && b.remaining() == remaining() && compareTo(b) == 0; }
    public int hashCode() { int h = 1; for (int i = limit - 1; i >= position; i--) h = 31 * h + (int) get(i); return h; }
}
//// java/util/concurrent/ThreadLocalRandom
package java.util.concurrent;
public class ThreadLocalRandom extends java.util.Random {
    private static final ThreadLocalRandom one = new ThreadLocalRandom();
    public static ThreadLocalRandom current() { return one; }
    static void localInit() {}
    static int getProbe() { return 1; }
    static int advanceProbe(int p) { return p + 1; }
    static int nextSecondarySeed() { return one.nextInt(); }
}
//// patch java/util/concurrent/ConcurrentHashMap
static Class<?> comparableClassFor(Object x) { return x instanceof Comparable ? x.getClass() : null; }
static int compareComparables(Class<?> k, Object a, Object b) { return b == null || b.getClass() != k ? 0 : ((Comparable) a).compareTo(b); }
//// jdk/internal/vm/SharedThreadContainer
package jdk.internal.vm;
public class SharedThreadContainer extends ThreadContainer implements AutoCloseable {
    public static SharedThreadContainer create(String n) { return new SharedThreadContainer(); }
    public static SharedThreadContainer create(ThreadContainer p, String n) { return new SharedThreadContainer(); }
    public void start(Thread t) { t.start(); }
    public void close() {}
}
//// jdk/internal/vm/ThreadContainer
package jdk.internal.vm;
public abstract class ThreadContainer {}
//// java/util/Locale
package java.util;
public final class Locale implements Cloneable, java.io.Serializable {
    public static final Locale ROOT = new Locale("", ""), ENGLISH = new Locale("en", ""), US = new Locale("en", "US"), UK = new Locale("en", "GB"), GERMANY = new Locale("de", "DE"), FRANCE = new Locale("fr", "FR"), JAPAN = new Locale("ja", "JP");
    public enum Category { DISPLAY, FORMAT }
    private final String language, country;
    private static Locale current = US;
    public Locale(String l) { this(l, ""); }
    public Locale(String l, String c) { language = l; country = c; }
    public Locale(String l, String c, String v) { this(l, c); }
    public static Locale of(String l) { return new Locale(l, ""); }
    public static Locale of(String l, String c) { return new Locale(l, c); }
    public static Locale forLanguageTag(String t) { int i = t.indexOf('-'); return i < 0 ? new Locale(t, "") : new Locale(t.substring(0, i), t.substring(i + 1)); }
    public static Locale getDefault() { return current; }
    public static Locale getDefault(Category c) { return current; }
    public static void setDefault(Locale l) { current = l; }
    public static Locale[] getAvailableLocales() { return new Locale[] {ROOT, US}; }
    public String getLanguage() { return language; }
    public String getCountry() { return country; }
    public String getVariant() { return ""; }
    public String getScript() { return ""; }
    public String getDisplayName() { return toString(); }
    public String getDisplayLanguage() { return language; }
    public String toLanguageTag() { return language.isEmpty() ? "und" : country.isEmpty() ? language : language + "-" + country; }
    public boolean hasExtensions() { return false; }
    public Locale stripExtensions() { return this; }
    public String getUnicodeLocaleType(String k) { return null; }
    public boolean equals(Object o) { return o instanceof Locale l && l.language.equals(language) && l.country.equals(country); }
    public int hashCode() { return toString().hashCode(); }
    public String toString() { return country.isEmpty() ? language : language + "_" + country; }
}
//// java/lang/Package
package java.lang;
public class Package { private final String name; Package(String n) { name = n; } public String getName() { return name; } public String toString() { return "package " + name; } }
//// java/lang/StackWalker
package java.lang;
public final class StackWalker {
    public enum Option { RETAIN_CLASS_REFERENCE, SHOW_REFLECT_FRAMES, SHOW_HIDDEN_FRAMES }
    public static StackWalker getInstance(Option o) { return new StackWalker(); }
    public Class<?> getCallerClass() { return Object.class; }
}
//// java/util/concurrent/atomic/LongAdder
package java.util.concurrent.atomic;
public class LongAdder extends AtomicLong { public void add(long x) { addAndGet(x); } public void increment() { add(1); } public void decrement() { add(-1); } public long sum() { return get(); } public void reset() { set(0); } }
//// java/io/File
package java.io;
import java.util.*;
public class File implements Comparable<File>, Serializable {
    public static final char separatorChar = '/', pathSeparatorChar = ':';
    public static final String separator = "/", pathSeparator = ":";
    private final String path;
    private static native boolean stat0(String p, long[] to);
    private static native String[] list0(String p);
    private static native boolean change0(int what, String a, String b);
    private static String clean(String p) { while (p.contains("//")) p = p.replace("//", "/"); return p.length() > 1 && p.endsWith("/") ? p.substring(0, p.length() - 1) : p; }
    public File(String p) { path = clean(p); }
    public File(String d, String p) { path = clean(d == null ? p : d.isEmpty() ? "/" + p : d + "/" + p); }
    public File(File d, String p) { this(d == null ? null : d.path, p); }
    public File(java.net.URI u) { this(u.getPath()); }
    public String getPath() { return path; }
    public String getName() { return path.substring(path.lastIndexOf('/') + 1); }
    public String getParent() { int i = path.lastIndexOf('/'); return i < 0 ? null : i == 0 ? path.length() == 1 ? null : "/" : path.substring(0, i); }
    public File getParentFile() { String p = getParent(); return p == null ? null : new File(p); }
    public boolean isAbsolute() { return path.startsWith("/"); }
    public String getAbsolutePath() { return isAbsolute() ? path : path.isEmpty() ? System.getProperty("user.dir") : System.getProperty("user.dir") + "/" + path; }
    public File getAbsoluteFile() { return new File(getAbsolutePath()); }
    public String getCanonicalPath() throws IOException { return toPath().toAbsolutePath().normalize().toString(); }
    public File getCanonicalFile() throws IOException { return new File(getCanonicalPath()); }
    private long of(int k) { long[] a = new long[3]; return stat0(path, a) ? a[k] : 0; }
    private int kind() { return (int) of(0) & 0xf000; }
    public boolean exists() { return of(0) != 0; }
    public boolean isFile() { return kind() == 0x8000; }
    public boolean isDirectory() { return kind() == 0x4000; }
    public boolean isHidden() { return getName().startsWith("."); }
    public long length() { return of(1); }
    public long lastModified() { return of(2); }
    public boolean canRead() { return change0(5, path, ""); }
    public boolean canWrite() { return change0(6, path, ""); }
    public boolean canExecute() { return change0(7, path, ""); }
    public boolean delete() { return change0(0, path, ""); }
    public void deleteOnExit() {}
    public boolean mkdir() { return change0(1, path, ""); }
    public boolean mkdirs() { if (exists()) return false; File p = getParentFile(); if (p != null && !p.exists()) p.mkdirs(); return mkdir(); }
    public boolean renameTo(File f) { return change0(2, path, f.path); }
    public boolean createNewFile() throws IOException { if (exists()) return false; new FileOutputStream(this).close(); return true; }
    public String[] list() { return list0(path); }
    public String[] list(FilenameFilter f) { String[] l = list(); return l == null ? null : Arrays.stream(l).filter(x -> f.accept(this, x)).toArray(String[]::new); }
    public File[] listFiles() { String[] l = list(); if (l == null) return null; File[] r = new File[l.length]; for (int i = 0; i < r.length; i++) r[i] = new File(this, l[i]); return r; }
    public File[] listFiles(FilenameFilter f) { File[] l = listFiles(); return l == null ? null : Arrays.stream(l).filter(x -> f.accept(this, x.getName())).toArray(File[]::new); }
    public File[] listFiles(FileFilter f) { File[] l = listFiles(); return l == null ? null : Arrays.stream(l).filter(f::accept).toArray(File[]::new); }
    private static int count;
    public static File createTempFile(String a, String b) throws IOException { return createTempFile(a, b, null); }
    public static File createTempFile(String a, String b, File d) throws IOException { File f = new File(d == null ? new File("/tmp") : d, a + System.nanoTime() + "_" + ++count + (b == null ? ".tmp" : b)); f.createNewFile(); return f; }
    public java.nio.file.Path toPath() { return java.nio.file.Path.of(path); }
    public java.net.URI toURI() { return java.net.URI.create("file:" + getAbsolutePath().replace(" ", "%20") + (isDirectory() ? "/" : "")); }
    public int compareTo(File f) { return path.compareTo(f.path); }
    public boolean equals(Object o) { return o instanceof File f && f.path.equals(path); }
    public int hashCode() { return path.hashCode() ^ 1234321; }
    public String toString() { return path; }
}
//// java/io/FileReader
package java.io;
public class FileReader extends InputStreamReader {
    public FileReader(String p) throws FileNotFoundException { super(new BufferedInputStream(new FileInputStream(p))); }
    public FileReader(File p) throws FileNotFoundException { this(p.getPath()); }
}
//// java/io/RandomAccessFile
package java.io;
public class RandomAccessFile implements DataInput, Closeable {
    private final byte[] all; private int at;
    public RandomAccessFile(File f, String mode) throws FileNotFoundException { this(f.getPath(), mode); }
    public RandomAccessFile(String p, String mode) throws FileNotFoundException { if (!mode.equals("r")) throw new UnsupportedOperationException("mode " + mode); try (FileInputStream in = new FileInputStream(p)) { all = in.readAllBytes(); } catch (FileNotFoundException e) { throw e; } catch (IOException e) { throw new FileNotFoundException(p); } }
    public long length() { return all.length; }
    public long getFilePointer() { return at; }
    public void seek(long p) { at = (int) p; }
    public int read() { return at < all.length ? all[at++] & 255 : -1; }
    public int read(byte[] b, int off, int n) { if (at >= all.length) return -1; int k = Math.min(n, all.length - at); System.arraycopy(all, at, b, off, k); at += k; return k; }
    public int read(byte[] b) { return read(b, 0, b.length); }
    private int need() throws IOException { int c = read(); if (c < 0) throw new EOFException(); return c; }
    public void readFully(byte[] b) throws IOException { readFully(b, 0, b.length); }
    public void readFully(byte[] b, int off, int n) throws IOException { if (n > 0 && read(b, off, n) < n) throw new EOFException(); }
    public int skipBytes(int n) { n = Math.min(n, all.length - at); at += n; return n; }
    public boolean readBoolean() throws IOException { return need() != 0; }
    public byte readByte() throws IOException { return (byte) need(); }
    public int readUnsignedByte() throws IOException { return need(); }
    public short readShort() throws IOException { return (short) (need() << 8 | need()); }
    public int readUnsignedShort() throws IOException { return need() << 8 | need(); }
    public char readChar() throws IOException { return (char) readUnsignedShort(); }
    public int readInt() throws IOException { return readUnsignedShort() << 16 | readUnsignedShort(); }
    public long readLong() throws IOException { return (long) readInt() << 32 | readInt() & 0xffffffffL; }
    public float readFloat() throws IOException { return Float.intBitsToFloat(readInt()); }
    public double readDouble() throws IOException { return Double.longBitsToDouble(readLong()); }
    public String readLine() { StringBuilder b = new StringBuilder(); int c = read(); if (c < 0) return null; for (; c >= 0 && c != 10; c = read()) if (c != 13) b.append((char) c); return b.toString(); }
    public String readUTF() throws IOException { byte[] b = new byte[readUnsignedShort()]; readFully(b); return new String(b); }
    public java.nio.channels.FileChannel getChannel() { return new java.nio.channels.FileChannel(all); }
    public void close() {}
}
//// java/nio/channels/FileChannel
package java.nio.channels;
public class FileChannel implements java.io.Closeable {
    public static class MapMode { public static final MapMode READ_ONLY = new MapMode(); }
    private final byte[] all;
    public FileChannel(byte[] b) { all = b; }
    public long size() { return all.length; }
    public java.nio.ByteBuffer map(MapMode m, long at, long n) { return java.nio.ByteBuffer.wrap(all).slice((int) at, (int) n); }
    public int read(java.nio.ByteBuffer b, long at) { int n = (int) Math.min(b.remaining(), all.length - at); if (n <= 0) return -1; b.put(all, (int) at, n); return n; }
    public void close() {}
}
//// java/nio/file/Path
package java.nio.file;
public final class Path implements Comparable<Path> {
    private final String p;
    private Path(String s) { p = s; }
    public static Path of(String a, String... more) { StringBuilder b = new StringBuilder(a); for (String s : more) if (!s.isEmpty()) b.append(b.length() == 0 ? "" : "/").append(s); return new Path(new java.io.File(b.toString()).getPath()); }
    public static Path of(java.net.URI u) { return of(u.getPath()); }
    public Path resolve(String s) { return s.isEmpty() ? this : s.startsWith("/") || p.isEmpty() ? of(s) : of(p, s); }
    public Path resolve(Path s) { return resolve(s.p); }
    public Path resolveSibling(String s) { Path q = getParent(); return q == null ? of(s) : q.resolve(s); }
    public Path getParent() { String q = toFile().getParent(); return q == null ? null : new Path(q); }
    public Path getFileName() { return new Path(toFile().getName()); }
    public Path toAbsolutePath() { return new Path(toFile().getAbsolutePath()); }
    public boolean isAbsolute() { return p.startsWith("/"); }
    public boolean startsWith(Path q) { return p.equals(q.p) || p.startsWith(q.p + "/"); }
    public boolean endsWith(String s) { return p.equals(s) || p.endsWith("/" + s); }
    public Path normalize() { java.util.ArrayDeque<String> d = new java.util.ArrayDeque<>(); for (String s : p.split("/")) if (s.equals("..") && !d.isEmpty()) d.removeLast(); else if (!s.isEmpty() && !s.equals(".")) d.add(s); return new Path((isAbsolute() ? "/" : "") + String.join("/", d)); }
    public java.io.File toFile() { return new java.io.File(p); }
    public java.net.URI toUri() { return toFile().toURI(); }
    public int compareTo(Path q) { return p.compareTo(q.p); }
    public boolean equals(Object o) { return o instanceof Path q && q.p.equals(p); }
    public int hashCode() { return p.hashCode(); }
    public String toString() { return p; }
}
//// java/nio/file/Paths
package java.nio.file;
public final class Paths { public static Path get(String a, String... b) { return Path.of(a, b); } public static Path get(java.net.URI u) { return Path.of(u); } }
//// java/nio/file/NoSuchFileException
package java.nio.file;
public class NoSuchFileException extends java.io.IOException { public NoSuchFileException(String s) { super(s); } }
//// java/nio/file/OpenOption
package java.nio.file;
public interface OpenOption {}
//// java/nio/file/CopyOption
package java.nio.file;
public interface CopyOption {}
//// java/nio/file/StandardOpenOption
package java.nio.file;
public enum StandardOpenOption implements OpenOption { READ, WRITE, APPEND, TRUNCATE_EXISTING, CREATE, CREATE_NEW }
//// java/nio/file/LinkOption
package java.nio.file;
public enum LinkOption implements OpenOption, CopyOption { NOFOLLOW_LINKS }
//// java/nio/file/Files
package java.nio.file;
import java.io.*;
import java.util.*;
import java.util.stream.Stream;
public final class Files {
    private static boolean append(OpenOption[] o) { for (OpenOption x : o) if (x == StandardOpenOption.APPEND) return true; return false; }
    public static InputStream newInputStream(Path p, OpenOption... o) throws IOException { if (!exists(p)) throw new NoSuchFileException(p.toString()); return new FileInputStream(p.toString()); }
    public static OutputStream newOutputStream(Path p, OpenOption... o) throws IOException { return new FileOutputStream(p.toString(), append(o)); }
    public static BufferedReader newBufferedReader(Path p) throws IOException { return new BufferedReader(new InputStreamReader(new BufferedInputStream(newInputStream(p)))); }
    public static BufferedReader newBufferedReader(Path p, java.nio.charset.Charset c) throws IOException { return newBufferedReader(p); }
    public static byte[] readAllBytes(Path p) throws IOException { try (InputStream in = newInputStream(p)) { return in.readAllBytes(); } }
    public static String readString(Path p) throws IOException { return new String(readAllBytes(p)); }
    public static List<String> readAllLines(Path p) throws IOException { return readString(p).lines().toList(); }
    public static Stream<String> lines(Path p) throws IOException { return readString(p).lines(); }
    public static Path write(Path p, byte[] b, OpenOption... o) throws IOException { try (OutputStream out = newOutputStream(p, o)) { out.write(b, 0, b.length); } return p; }
    public static Path write(Path p, Iterable<? extends CharSequence> l, OpenOption... o) throws IOException { StringBuilder b = new StringBuilder(); for (CharSequence s : l) b.append(s).append('\n'); return write(p, b.toString().getBytes(), o); }
    public static Path writeString(Path p, CharSequence s, OpenOption... o) throws IOException { return write(p, s.toString().getBytes(), o); }
    public static boolean exists(Path p, LinkOption... o) { return p.toFile().exists(); }
    public static boolean notExists(Path p, LinkOption... o) { return !exists(p); }
    public static boolean isDirectory(Path p, LinkOption... o) { return p.toFile().isDirectory(); }
    public static boolean isRegularFile(Path p, LinkOption... o) { return p.toFile().isFile(); }
    public static boolean isReadable(Path p) { return p.toFile().canRead(); }
    public static boolean isExecutable(Path p) { return p.toFile().canExecute(); }
    public static long size(Path p) throws IOException { if (!exists(p)) throw new NoSuchFileException(p.toString()); return p.toFile().length(); }
    public static void delete(Path p) throws IOException { if (!p.toFile().delete()) throw new NoSuchFileException(p.toString()); }
    public static boolean deleteIfExists(Path p) { return p.toFile().delete(); }
    public static Path createDirectory(Path p) throws IOException { if (!p.toFile().mkdir()) throw new IOException(p.toString()); return p; }
    public static Path createDirectories(Path p) throws IOException { p.toFile().mkdirs(); return p; }
    public static Path createTempDirectory(String n) throws IOException { return createDirectory(Path.of("/tmp/" + n + System.nanoTime())); }
    public static Path createTempFile(String a, String b) throws IOException { return File.createTempFile(a, b).toPath(); }
    public static Stream<Path> list(Path p) throws IOException { String[] l = p.toFile().list(); if (l == null) throw new NoSuchFileException(p.toString()); return Arrays.stream(l).map(p::resolve); }
}
//// java/lang/ProcessBuilder
package java.lang;
import java.io.File;
import java.util.*;
public final class ProcessBuilder {
    public static class Redirect { final String to; final boolean append; Redirect(String t, boolean a) { to = t; append = a; } public static final Redirect INHERIT = new Redirect(null, false), DISCARD = new Redirect("/dev/null", false); public static Redirect to(File f) { return new Redirect(f.getPath(), false); } public static Redirect appendTo(File f) { return new Redirect(f.getPath(), true); } }
    private final List<String> command; private File dir; private boolean merge; private String out, err;
    static native int start0(String[] c, String dir, String out, String err, boolean merge);
    static native int wait0(int pid, boolean now);
    static native void kill0(int pid);
    static native int pid0();
    public ProcessBuilder(String... c) { command = new ArrayList<>(Arrays.asList(c)); }
    public ProcessBuilder(List<String> c) { command = c; }
    public List<String> command() { return command; }
    public ProcessBuilder directory(File d) { dir = d; return this; }
    public ProcessBuilder redirectErrorStream(boolean b) { merge = b; return this; }
    public ProcessBuilder redirectOutput(File f) { out = f.getPath(); return this; }
    public ProcessBuilder redirectOutput(Redirect r) { out = r.to; return this; }
    public ProcessBuilder redirectError(File f) { err = f.getPath(); return this; }
    public ProcessBuilder redirectError(Redirect r) { err = r.to; return this; }
    public ProcessBuilder inheritIO() { out = err = null; return this; }
    public Process start() throws java.io.IOException {
        int pid = start0(command.toArray(new String[0]), dir == null ? null : dir.getPath(), out, err, merge);
        if (pid < 0) throw new java.io.IOException("Cannot run program \"" + command.get(0) + "\"");
        return new Process(pid);
    }
}
//// java/lang/Process
package java.lang;
public class Process {
    private final int pid; private int code = -1;
    Process(int p) { pid = p; }
    public long pid() { return pid; }
    public int waitFor() throws InterruptedException { while (code < 0) { code = ProcessBuilder.wait0(pid, true); if (code < 0) Thread.sleep(2); } return code; }
    public boolean waitFor(long n, java.util.concurrent.TimeUnit u) throws InterruptedException { long end = System.nanoTime() + u.toNanos(n); while (isAlive()) { if (System.nanoTime() > end) return false; Thread.sleep(2); } return true; }
    public boolean isAlive() { if (code < 0) code = ProcessBuilder.wait0(pid, true); return code < 0; }
    public int exitValue() { if (isAlive()) throw new IllegalThreadStateException("process has not exited"); return code; }
    public void destroy() { ProcessBuilder.kill0(pid); }
}
//// java/lang/ProcessHandle
package java.lang;
public class ProcessHandle { public static ProcessHandle current() { return new ProcessHandle(); } public long pid() { return ProcessBuilder.pid0(); } }
//// java/lang/foreign/ValueLayout
package java.lang.foreign;
public class ValueLayout implements MemoryLayout {
    public static final class OfFloat extends ValueLayout { OfFloat() { super('F', 4); } }
    public static final class OfInt extends ValueLayout { OfInt() { super('I', 4); } }
    public static final class OfLong extends ValueLayout { OfLong() { super('J', 8); } }
    public static final class OfDouble extends ValueLayout { OfDouble() { super('D', 8); } }
    public static final class OfByte extends ValueLayout { OfByte() { super('B', 1); } }
    final char kind; final int size;
    ValueLayout(char k, int s) { kind = k; size = s; }
    public long byteSize() { return size; }
    public static final OfFloat JAVA_FLOAT = new OfFloat();
    public static final OfInt JAVA_INT = new OfInt();
    public static final OfLong JAVA_LONG = new OfLong();
    public static final OfDouble JAVA_DOUBLE = new OfDouble();
    public static final OfByte JAVA_BYTE = new OfByte();
    public static final ValueLayout ADDRESS = new ValueLayout('A', 8);
}
//// java/lang/foreign/MemoryLayout
package java.lang.foreign;
public interface MemoryLayout { long byteSize(); }
//// java/lang/foreign/SegmentAllocator
package java.lang.foreign;
public interface SegmentAllocator { MemorySegment allocate(long n); default MemorySegment allocate(MemoryLayout l, long n) { return allocate(l.byteSize() * n); } default MemorySegment allocate(MemoryLayout l) { return allocate(l.byteSize()); } default MemorySegment allocateFrom(String s) { byte[] b = s.getBytes(); MemorySegment m = allocate(b.length + 1); for (int i = 0; i < b.length; i++) m.set(ValueLayout.JAVA_BYTE, i, b[i]); return m; } }
//// java/lang/foreign/Arena
package java.lang.foreign;
public class Arena implements SegmentAllocator, AutoCloseable {
    public MemorySegment allocate(long n, long align) { return allocate(n); }
    private static final Arena all = new Arena();
    public static Arena global() { return all; }
    public static Arena ofAuto() { return all; }
    public static Arena ofConfined() { return new Arena(); }
    public static Arena ofShared() { return new Arena(); }
    private final java.util.ArrayList<Long> taken = new java.util.ArrayList<>();
    public MemorySegment allocate(long n) { long p = MemorySegment.U.allocateMemory(n); if (this != all) taken.add(p); return new MemorySegment(p, n); }
    public void close() { for (long p : taken) MemorySegment.U.freeMemory(p); taken.clear(); }
}
//// java/lang/foreign/MemorySegment
package java.lang.foreign;
public final class MemorySegment {
    static final jdk.internal.misc.Unsafe U = jdk.internal.misc.Unsafe.getUnsafe();
    public static final MemorySegment NULL = new MemorySegment(0, 0);
    private final long p, size;
    MemorySegment(long p, long n) { this.p = p; size = n; }
    public static MemorySegment ofAddress(long a) { return new MemorySegment(a, 0); }
    public MemorySegment reinterpret(long n) { return new MemorySegment(p, n); }
    public long address() { return p; }
    public long byteSize() { return size; }
    private long spot(long at, int n) { if (at < 0 || at > size - n) throw new IndexOutOfBoundsException("Out of bound access on segment: " + at); return p + at; }
    public float get(ValueLayout.OfFloat l, long at) { return U.getFloat(null, spot(at, 4)); }
    public void set(ValueLayout.OfFloat l, long at, float v) { U.putFloat(null, spot(at, 4), v); }
    public float getAtIndex(ValueLayout.OfFloat l, long i) { return get(l, i * 4); }
    public void setAtIndex(ValueLayout.OfFloat l, long i, float v) { set(l, i * 4, v); }
    public int get(ValueLayout.OfInt l, long at) { return U.getInt(null, spot(at, 4)); }
    public void set(ValueLayout.OfInt l, long at, int v) { U.putInt(null, spot(at, 4), v); }
    public int getAtIndex(ValueLayout.OfInt l, long i) { return get(l, i * 4); }
    public void setAtIndex(ValueLayout.OfInt l, long i, int v) { set(l, i * 4, v); }
    public long get(ValueLayout.OfLong l, long at) { return U.getLong(null, spot(at, 8)); }
    public void set(ValueLayout.OfLong l, long at, long v) { U.putLong(null, spot(at, 8), v); }
    public long getAtIndex(ValueLayout.OfLong l, long i) { return get(l, i * 8); }
    public void setAtIndex(ValueLayout.OfLong l, long i, long v) { set(l, i * 8, v); }
    public double get(ValueLayout.OfDouble l, long at) { return U.getDouble(null, spot(at, 8)); }
    public void set(ValueLayout.OfDouble l, long at, double v) { U.putDouble(null, spot(at, 8), v); }
    public double getAtIndex(ValueLayout.OfDouble l, long i) { return get(l, i * 8); }
    public void setAtIndex(ValueLayout.OfDouble l, long i, double v) { set(l, i * 8, v); }
    public byte get(ValueLayout.OfByte l, long at) { return U.getByte(null, spot(at, 1)); }
    public void set(ValueLayout.OfByte l, long at, byte v) { U.putByte(null, spot(at, 1), v); }
    public byte getAtIndex(ValueLayout.OfByte l, long i) { return get(l, i * 1); }
    public void setAtIndex(ValueLayout.OfByte l, long i, byte v) { set(l, i * 1, v); }
}
//// java/lang/foreign/FunctionDescriptor
package java.lang.foreign;
public final class FunctionDescriptor {
    final ValueLayout result; final MemoryLayout[] params;
    private FunctionDescriptor(ValueLayout r, MemoryLayout[] p) { result = r; params = p; }
    public static FunctionDescriptor of(MemoryLayout r, MemoryLayout... p) { return new FunctionDescriptor((ValueLayout) r, p); }
    public static FunctionDescriptor ofVoid(MemoryLayout... p) { return new FunctionDescriptor(null, p); }
}
//// java/lang/foreign/SymbolLookup
package java.lang.foreign;
public final class SymbolLookup {
    private final long lib;
    private SymbolLookup(long l) { lib = l; }
    public static SymbolLookup libraryLookup(java.nio.file.Path p, Arena a) { return libraryLookup(p.toAbsolutePath().toString(), a); }
    public static SymbolLookup libraryLookup(String n, Arena a) { long l = Linker.open0(n); if (l == 0) throw new IllegalArgumentException("Cannot open library: " + n); return new SymbolLookup(l); }
    public java.util.Optional<MemorySegment> find(String n) { long p = Linker.find0(lib, n); return p == 0 ? java.util.Optional.empty() : java.util.Optional.of(MemorySegment.ofAddress(p)); }
}
//// java/lang/foreign/Linker
package java.lang.foreign;
import java.lang.invoke.MethodHandle;
public final class Linker {
    public interface Option {}
    private static final Linker one = new Linker();
    static native long open0(String n);
    static native long find0(long lib, String n);
    static native long call0(long f, long[] ints, double[] floats, int kind);
    public static Linker nativeLinker() { return one; }
    public MethodHandle downcallHandle(MemorySegment f, FunctionDescriptor d, Option... o) {
        return new MethodHandle() {
            public Object invokeWithArguments(Object... a) {
                long[] in = new long[6]; double[] fl = new double[8];
                int i = 0, k = 0;
                if (a.length != d.params.length) throw new IllegalArgumentException("expected " + d.params.length + " arguments, not " + a.length);
                for (int n = 0; n < a.length; n++) switch (((ValueLayout) d.params[n]).kind) {
                    case 'F' -> fl[k++] = Double.longBitsToDouble(Float.floatToRawIntBits(((Number) a[n]).floatValue()) & 0xffffffffL);
                    case 'D' -> fl[k++] = ((Number) a[n]).doubleValue();
                    case 'A' -> in[i++] = ((MemorySegment) a[n]).address();
                    default -> in[i++] = ((Number) a[n]).longValue();
                }
                char r = d.result == null ? 'V' : d.result.kind;
                long v = call0(f.address(), in, fl, r);
                return switch (r) { case 'V' -> null; case 'I' -> (Object) (int) v; case 'B' -> (byte) v; case 'F' -> Float.intBitsToFloat((int) v); case 'D' -> Double.longBitsToDouble(v); case 'A' -> MemorySegment.ofAddress(v); default -> v; };
            }
        };
    }
}
//// java/util/ServiceLoader
package java.util;
import java.util.function.Supplier;
import java.util.stream.Stream;
public final class ServiceLoader<S> implements Iterable<S> {
    public interface Provider<S> extends Supplier<S> { Class<? extends S> type(); S get(); }
    private final Class<S> service;
    private ArrayList<Provider<S>> providers;
    private final ArrayList<S> made = new ArrayList<>();
    private ServiceLoader(Class<S> c) { service = Objects.requireNonNull(c, "Service interface cannot be null"); }
    public static <T> ServiceLoader<T> load(Class<T> c) { return new ServiceLoader<>(c); }
    public static <T> ServiceLoader<T> load(Class<T> c, ClassLoader l) { return new ServiceLoader<>(c); }
    public static <T> ServiceLoader<T> loadInstalled(Class<T> c) { return new ServiceLoader<>(c); }
    public static <T> ServiceLoader<T> load(Module m, Class<T> c) { return new ServiceLoader<>(c); }
    public static <T> ServiceLoader<T> load(ModuleLayer l, Class<T> c) { return new ServiceLoader<>(c); }
    private static final class Named<S> implements Provider<S> {
        final Class<S> service; final String name;
        Named(Class<S> s, String n) { service = s; name = n; }
        private ServiceConfigurationError bad(String what, Throwable t) { return new ServiceConfigurationError(service.getName() + ": Provider " + name + " " + what, t); }
        private java.lang.reflect.Method method() { try { java.lang.reflect.Method m = Class.forName(name).getMethod("provider"); return (m.getModifiers() & 8) != 0 ? m : null; } catch (ClassNotFoundException | NoSuchMethodException e) { return null; } }
        public Class<? extends S> type() { if (method() != null) return service; try { return (Class<? extends S>) Class.forName(name); } catch (ClassNotFoundException e) { throw bad("not found", null); } }
        public S get() {
            Class<?> c;
            try { c = Class.forName(name); } catch (ClassNotFoundException e) { throw bad("not found", null); }
            try {
                java.lang.reflect.Method m = method();
                return service.cast(m != null ? m.invoke(null) : c.getConstructor().newInstance());
            } catch (java.lang.reflect.InvocationTargetException e) { throw bad("could not be instantiated", e.getCause()); }
            catch (ClassCastException e) { throw bad("not a subtype", null); }
            catch (ReflectiveOperationException e) { throw bad("Unable to get public no-arg constructor", e); }
        }
    }
    private ArrayList<Provider<S>> all() {
        if (providers == null) {
            providers = new ArrayList<>();
            byte[] b = ClassLoader.bytesOf("META-INF/ftlc/services/" + service.getName().replace('$', '.'));
            if (b == null) b = ClassLoader.bytesOf("META-INF/ftlc/services/" + service.getName());
            if (b != null) for (String n : new String(b).split("\n")) if (!n.isEmpty()) providers.add(new Named<>(service, n));
        }
        return providers;
    }
    public Iterator<S> iterator() {
        return new Iterator<S>() {
            private int at;
            public boolean hasNext() { return at < all().size(); }
            public S next() { if (!hasNext()) throw new NoSuchElementException(); if (at == made.size()) made.add(all().get(at).get()); return made.get(at++); }
        };
    }
    public Stream<Provider<S>> stream() { return all().stream(); }
    public Optional<S> findFirst() { Iterator<S> i = iterator(); return i.hasNext() ? Optional.of(i.next()) : Optional.empty(); }
    public void reload() { made.clear(); }
    public String toString() { return "java.util.ServiceLoader[" + service.getName() + "]"; }
}
//// java/util/ResourceBundle
package java.util;
public abstract class ResourceBundle {
    protected ResourceBundle parent;
    public static ResourceBundle getBundle(String n) {
        byte[] b = ClassLoader.bytesOf(n.replace('.', '/') + ".properties");
        if (b == null) throw new MissingResourceException("Can't find bundle for base name " + n, n, "");
        Properties p = new Properties();
        try { p.load(new java.io.ByteArrayInputStream(b)); } catch (java.io.IOException e) {}
        return new ResourceBundle() { protected Object handleGetObject(String k) { return p.getProperty(k); } public Enumeration<String> getKeys() { return (Enumeration) p.propertyNames(); } };
    }
    public static ResourceBundle getBundle(String n, Locale l) { return getBundle(n); }
    public static ResourceBundle getBundle(String n, Locale l, ClassLoader c) { return getBundle(n); }
    public static ResourceBundle getBundle(String n, Module m) { return getBundle(n); }
    public static ResourceBundle getBundle(String n, Locale l, Module m) { return getBundle(n); }
    protected abstract Object handleGetObject(String k);
    public abstract Enumeration<String> getKeys();
    protected void setParent(ResourceBundle p) { parent = p; }
    public final Object getObject(String k) { Object o = handleGetObject(k); if (o == null && parent != null) o = parent.getObject(k); if (o == null) throw new MissingResourceException("Can't find resource for key " + k, getClass().getName(), k); return o; }
    public final String getString(String k) { return (String) getObject(k); }
    public boolean containsKey(String k) { return handleGetObject(k) != null; }
    public Locale getLocale() { return Locale.ROOT; }
}
//// java/text/Bidi
package java.text;
/** Text from left to right only. */
public final class Bidi {
    public static final int DIRECTION_LEFT_TO_RIGHT = 0, DIRECTION_RIGHT_TO_LEFT = 1, DIRECTION_DEFAULT_LEFT_TO_RIGHT = -2, DIRECTION_DEFAULT_RIGHT_TO_LEFT = -1;
    private final int n;
    public Bidi(String s, int flags) { n = s.length(); }
    public Bidi(char[] t, int at, byte[] e, int eat, int n, int flags) { this.n = n; }
    public static boolean requiresBidi(char[] t, int a, int b) { return false; }
    public static void reorderVisually(byte[] l, int a, Object[] o, int b, int n) {}
    public int getLength() { return n; }
    public int getRunCount() { return 1; }
    public int getRunLevel(int r) { return 0; }
    public int getRunStart(int r) { return 0; }
    public int getRunLimit(int r) { return n; }
    public int getLevelAt(int i) { return 0; }
    public int getBaseLevel() { return 0; }
    public boolean baseIsLeftToRight() { return true; }
    public boolean isLeftToRight() { return true; }
    public boolean isRightToLeft() { return false; }
    public boolean isMixed() { return false; }
}
//// java/text/BreakIterator
package java.text;
/** Breaks at spaces, and between characters. */
public final class BreakIterator implements Cloneable {
    public static final int DONE = -1;
    private final int kind; private String s = ""; private int at;
    private BreakIterator(int k) { kind = k; }
    public static BreakIterator getWordInstance() { return new BreakIterator(1); }
    public static BreakIterator getLineInstance() { return new BreakIterator(2); }
    public static BreakIterator getCharacterInstance() { return new BreakIterator(0); }
    public static BreakIterator getSentenceInstance() { return new BreakIterator(3); }
    public static BreakIterator getWordInstance(java.util.Locale l) { return getWordInstance(); }
    public static BreakIterator getLineInstance(java.util.Locale l) { return getLineInstance(); }
    public static BreakIterator getCharacterInstance(java.util.Locale l) { return getCharacterInstance(); }
    public void setText(String t) { s = t; at = 0; }
    public void setText(CharacterIterator c) { StringBuilder b = new StringBuilder(); for (char x = c.first(); x != CharacterIterator.DONE; x = c.next()) b.append(x); setText(b.toString()); }
    public int first() { return at = 0; }
    public int last() { return at = s.length(); }
    public int current() { return at; }
    public boolean isBoundary(int i) {
        if (i <= 0 || i >= s.length()) return true;
        char a = s.charAt(i - 1), b = s.charAt(i);
        if (Character.isLowSurrogate(b) || Character.getType(b) == Character.NON_SPACING_MARK) return false;
        return switch (kind) { case 0 -> true; case 1 -> Character.isLetterOrDigit(a) != Character.isLetterOrDigit(b) || !Character.isLetterOrDigit(a); case 2 -> (Character.isWhitespace(a) || a == '-') && !Character.isWhitespace(b); default -> ".!?".indexOf(a) >= 0; };
    }
    public int next() { if (at >= s.length()) return DONE; do at++; while (!isBoundary(at)); return at; }
    public int previous() { if (at <= 0) return DONE; do at--; while (!isBoundary(at)); return at; }
    public int following(int i) { if (i >= s.length()) { at = s.length(); return DONE; } at = i; return next(); }
    public int preceding(int i) { if (i <= 0) { at = 0; return DONE; } at = i; return previous(); }
    public Object clone() { BreakIterator b = new BreakIterator(kind); b.s = s; b.at = at; return b; }
}
//// java/awt/image/BufferedImage
package java.awt.image;
public class BufferedImage {
    public static final int TYPE_INT_RGB = 1, TYPE_INT_ARGB = 2;
    private final int w, h, type; private final int[] p;
    public BufferedImage(int w, int h, int t) { this.w = w; this.h = h; type = t; p = new int[w * h]; }
    public int getWidth() { return w; }
    public int getHeight() { return h; }
    public int getType() { return type; }
    public int getRGB(int x, int y) { return type == 1 ? p[y * w + x] | 0xff000000 : p[y * w + x]; }
    public void setRGB(int x, int y, int v) { p[y * w + x] = v; }
}
//// javax/imageio/ImageIO
package javax.imageio;
import java.io.*;
import java.awt.image.BufferedImage;
public final class ImageIO {
    private static int[] table;
    private static void chunk(OutputStream o, String kind, byte[] d) throws IOException {
        if (table == null) { table = new int[256]; for (int i = 0; i < 256; i++) { int c = i; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xedb88320 ^ c >>> 1 : c >>> 1; table[i] = c; } }
        int c = -1;
        for (int i = 0; i < 4; i++) c = table[(c ^ kind.charAt(i)) & 255] ^ c >>> 8;
        for (byte b : d) c = table[(c ^ b) & 255] ^ c >>> 8;
        word(o, d.length); o.write(kind.getBytes()); o.write(d); word(o, ~c);
    }
    private static void word(OutputStream o, int v) throws IOException { o.write(new byte[] {(byte) (v >> 24), (byte) (v >> 16), (byte) (v >> 8), (byte) v}); }
    /** PNG, stored without compression */
    public static boolean write(BufferedImage m, String format, File f) throws IOException {
        if (!format.equalsIgnoreCase("png")) return false;
        int w = m.getWidth(), h = m.getHeight(), n = m.getType() == 1 ? 3 : 4, a = 1, b = 0;
        byte[] raw = new byte[(w * n + 1) * h];
        for (int y = 0, k = 0; y < h; y++) { k++; for (int x = 0; x < w; x++) { int v = m.getRGB(x, y); raw[k++] = (byte) (v >> 16); raw[k++] = (byte) (v >> 8); raw[k++] = (byte) v; if (n == 4) raw[k++] = (byte) (v >> 24); } }
        for (byte x : raw) { a = (a + (x & 255)) % 65521; b = (b + a) % 65521; }
        ByteArrayOutputStream z = new ByteArrayOutputStream();
        z.write(0x78); z.write(1);
        for (int i = 0; i < raw.length; i += 65535) { int k = Math.min(65535, raw.length - i); z.write(i + k == raw.length ? 1 : 0); z.write(k & 255); z.write(k >> 8); z.write(~k & 255); z.write(~k >> 8 & 255); z.write(raw, i, k); }
        word(z, b << 16 | a);
        try (OutputStream o = new FileOutputStream(f)) {
            o.write(new byte[] {(byte) 137, 80, 78, 71, 13, 10, 26, 10});
            ByteArrayOutputStream d = new ByteArrayOutputStream();
            word(d, w); word(d, h); d.write(8); d.write(n == 3 ? 2 : 6); d.write(0); d.write(0); d.write(0);
            chunk(o, "IHDR", d.toByteArray()); chunk(o, "IDAT", z.toByteArray()); chunk(o, "IEND", new byte[0]);
        }
        return true;
    }
}
//// javax/sound/sampled/AudioFormat
package javax.sound.sampled;
public class AudioFormat { final int rate, bits, channels; public AudioFormat(float r, int b, int c, boolean signed, boolean big) { rate = (int) r; bits = b; channels = c; if (b != 16 || !signed || big) throw new IllegalArgumentException("only signed 16 bit"); } }
//// javax/sound/sampled/LineUnavailableException
package javax.sound.sampled;
public class LineUnavailableException extends Exception { public LineUnavailableException(String s) { super(s); } }
//// javax/sound/sampled/AudioSystem
package javax.sound.sampled;
public class AudioSystem { public static SourceDataLine getSourceDataLine(AudioFormat f) throws LineUnavailableException { return new SourceDataLine(); } }
//// javax/sound/sampled/SourceDataLine
package javax.sound.sampled;
import java.lang.foreign.*;
import java.lang.invoke.MethodHandle;
/** By SDL2, which is asked for when a line is opened. */
public class SourceDataLine implements AutoCloseable {
    private static MethodHandle queue, queued, pause, clear, shut;
    private MemorySegment buffer; private int device, size;
    private static MethodHandle of(SymbolLookup l, String n, MemoryLayout r, MemoryLayout... p) { return Linker.nativeLinker().downcallHandle(l.find(n).orElseThrow(), r == null ? FunctionDescriptor.ofVoid(p) : FunctionDescriptor.of(r, p)); }
    private static int call(MethodHandle h, Object... a) { try { Object r = h.invokeWithArguments(a); return r == null ? 0 : (Integer) r; } catch (Throwable t) { throw new IllegalStateException(t); } }
    public void open(AudioFormat f, int bytes) throws LineUnavailableException {
        try {
            SymbolLookup l = SymbolLookup.libraryLookup("libSDL2-2.0.so.0", Arena.global());
            ValueLayout i = ValueLayout.JAVA_INT, a = ValueLayout.ADDRESS;
            if (call(of(l, "SDL_InitSubSystem", i, i), 0x10) != 0) throw new LineUnavailableException("no sound");
            queue = of(l, "SDL_QueueAudio", i, i, a, i); queued = of(l, "SDL_GetQueuedAudioSize", i, i); pause = of(l, "SDL_PauseAudioDevice", null, i, i); clear = of(l, "SDL_ClearQueuedAudio", null, i); shut = of(l, "SDL_CloseAudioDevice", null, i);
            MemorySegment want = Arena.global().allocate(64);
            want.set(ValueLayout.JAVA_INT, 0, f.rate); want.set(ValueLayout.JAVA_INT, 4, 0x8010 | f.channels << 16); want.set(ValueLayout.JAVA_INT, 8, 1024);
            device = call(of(l, "SDL_OpenAudioDevice", i, a, i, a, a, i), MemorySegment.NULL, 0, want, MemorySegment.NULL, 0);
        } catch (IllegalArgumentException | java.util.NoSuchElementException e) { throw new LineUnavailableException(e.toString()); }
        if (device == 0) throw new LineUnavailableException("no sound device");
        size = bytes; buffer = Arena.global().allocate(bytes);
    }
    public int getBufferSize() { return size; }
    public int available() { return Math.max(0, size - call(queued, device)); }
    public void start() { call(pause, device, 0); }
    public void stop() { call(pause, device, 1); }
    public void flush() { call(clear, device); }
    public void drain() { while (call(queued, device) > 0) nap(); }
    private static void nap() { try { Thread.sleep(3); } catch (InterruptedException e) { Thread.currentThread().interrupt(); } }
    public int write(byte[] b, int off, int n) {
        for (int k = 0; k < n; ) {
            int m = Math.min(n - k, available() & ~3);
            if (m <= 0) { if (Thread.currentThread().isInterrupted()) return k; nap(); continue; }
            jdk.internal.misc.Unsafe.getUnsafe().copyMemory(b, 16 + off + k, null, buffer.address(), m);
            call(queue, device, buffer, m);
            k += m;
        }
        return n;
    }
    public void close() { if (device != 0) call(shut, device); device = 0; }
}
//// java/nio/charset/IllegalCharsetNameException
package java.nio.charset;
public class IllegalCharsetNameException extends IllegalArgumentException { public IllegalCharsetNameException(String s) { super(s); } }
//// java/nio/charset/UnsupportedCharsetException
package java.nio.charset;
public class UnsupportedCharsetException extends IllegalArgumentException { public UnsupportedCharsetException(String s) { super(s); } }
//// java/io/OutputStreamWriter
package java.io;
public class OutputStreamWriter extends Writer {
    private final OutputStream out;
    public OutputStreamWriter(OutputStream o) { out = o; }
    public OutputStreamWriter(OutputStream o, String c) { out = o; }
    public OutputStreamWriter(OutputStream o, java.nio.charset.Charset c) { out = o; }
    public void write(char[] b, int off, int n) throws IOException { byte[] u = new String(b, off, n).getBytes(); out.write(u, 0, u.length); }
    public void flush() throws IOException { out.flush(); }
    public void close() throws IOException { out.close(); }
}
//// java/net/URI
package java.net;
public final class URI implements Comparable<URI> {
    private final String s, scheme, rest, path, query, fragment, host;
    public URI(String t) throws URISyntaxException {
        s = t;
        int f = t.indexOf('#');
        fragment = f < 0 ? null : t.substring(f + 1);
        if (f >= 0) t = t.substring(0, f);
        int c = t.indexOf(':'), q = t.indexOf('/');
        scheme = c > 0 && (q < 0 || c < q) ? t.substring(0, c) : null;
        String r = scheme == null ? t : t.substring(c + 1);
        rest = r;
        int k = r.indexOf('?');
        query = k < 0 ? null : r.substring(k + 1);
        if (k >= 0) r = r.substring(0, k);
        if (r.startsWith("//")) { int e = r.indexOf('/', 2); host = e < 0 ? r.substring(2) : r.substring(2, e); r = e < 0 ? "" : r.substring(e); } else host = null;
        path = scheme != null && !r.startsWith("/") && !r.isEmpty() ? null : r;
        if (t.indexOf(' ') >= 0) throw new URISyntaxException(t, "Illegal character");
    }
    public static URI create(String s) { try { return new URI(s); } catch (URISyntaxException e) { throw new IllegalArgumentException(e.getMessage(), e); } }
    public String getScheme() { return scheme; }
    public String getSchemeSpecificPart() { return rest; }
    public String getHost() { return host == null || host.isEmpty() ? null : host; }
    public String getPath() { return path == null || path.indexOf('%') < 0 ? path : URLDecoder.decode(path.replace("+", "%2B"), java.nio.charset.StandardCharsets.UTF_8); }
    public String getRawPath() { return path; }
    public String getQuery() { return query; }
    public String getFragment() { return fragment; }
    public boolean isAbsolute() { return scheme != null; }
    public boolean isOpaque() { return path == null; }
    public URL toURL() throws MalformedURLException { return new URL(s); }
    public URI resolve(String t) { URI u = create(t); return u.isAbsolute() || path == null ? u : create(t.startsWith("/") ? s.substring(0, s.length() - path.length()) + t : s.substring(0, s.lastIndexOf('/') + 1) + t); }
    public URI resolve(URI u) { return resolve(u.s); }
    public int compareTo(URI u) { return s.compareTo(u.s); }
    public boolean equals(Object o) { return o instanceof URI u && u.s.equals(s); }
    public int hashCode() { return s.hashCode(); }
    public String toString() { return s; }
}
//// jdk/internal/util/ByteArray
package jdk.internal.util;
public final class ByteArray {
    private static final jdk.internal.misc.Unsafe U = jdk.internal.misc.Unsafe.getUnsafe();
    private static long at(byte[] a, int i, int n) { java.util.Objects.checkFromIndexSize(i, n, a.length); return 16 + i; }
    public static boolean getBoolean(byte[] a, int i) { return a[i] != 0; }
    public static void setBoolean(byte[] a, int i, boolean v) { a[i] = (byte) (v ? 1 : 0); }
    public static char getChar(byte[] a, int i) { return Character.reverseBytes(U.getChar(a, at(a, i, 2))); }
    public static void setChar(byte[] a, int i, char v) { U.putChar(a, at(a, i, 2), Character.reverseBytes(v)); }
    public static short getShort(byte[] a, int i) { return Short.reverseBytes(U.getShort(a, at(a, i, 2))); }
    public static void setShort(byte[] a, int i, short v) { U.putShort(a, at(a, i, 2), Short.reverseBytes(v)); }
    public static int getInt(byte[] a, int i) { return Integer.reverseBytes(U.getInt(a, at(a, i, 4))); }
    public static void setInt(byte[] a, int i, int v) { U.putInt(a, at(a, i, 4), Integer.reverseBytes(v)); }
    public static long getLong(byte[] a, int i) { return Long.reverseBytes(U.getLong(a, at(a, i, 8))); }
    public static void setLong(byte[] a, int i, long v) { U.putLong(a, at(a, i, 8), Long.reverseBytes(v)); }
    public static int getUnsignedShort(byte[] a, int i) { return getShort(a, i) & 0xffff; }
    public static void setUnsignedShort(byte[] a, int i, int v) { setShort(a, i, (short) v); }
    public static float getFloat(byte[] a, int i) { return Float.intBitsToFloat(getInt(a, i)); }
    public static double getDouble(byte[] a, int i) { return Double.longBitsToDouble(getLong(a, i)); }
    public static void setFloat(byte[] a, int i, float v) { setInt(a, i, Float.floatToRawIntBits(v)); }
    public static void setDouble(byte[] a, int i, double v) { setLong(a, i, Double.doubleToRawLongBits(v)); }
}
//// jdk/internal/util/ByteArrayLittleEndian
package jdk.internal.util;
public final class ByteArrayLittleEndian {
    private static final jdk.internal.misc.Unsafe U = jdk.internal.misc.Unsafe.getUnsafe();
    private static long at(byte[] a, int i, int n) { java.util.Objects.checkFromIndexSize(i, n, a.length); return 16 + i; }
    public static boolean getBoolean(byte[] a, int i) { return a[i] != 0; }
    public static void setBoolean(byte[] a, int i, boolean v) { a[i] = (byte) (v ? 1 : 0); }
    public static char getChar(byte[] a, int i) { return (U.getChar(a, at(a, i, 2))); }
    public static void setChar(byte[] a, int i, char v) { U.putChar(a, at(a, i, 2), (v)); }
    public static short getShort(byte[] a, int i) { return (U.getShort(a, at(a, i, 2))); }
    public static void setShort(byte[] a, int i, short v) { U.putShort(a, at(a, i, 2), (v)); }
    public static int getInt(byte[] a, int i) { return (U.getInt(a, at(a, i, 4))); }
    public static void setInt(byte[] a, int i, int v) { U.putInt(a, at(a, i, 4), (v)); }
    public static long getLong(byte[] a, int i) { return (U.getLong(a, at(a, i, 8))); }
    public static void setLong(byte[] a, int i, long v) { U.putLong(a, at(a, i, 8), (v)); }
    public static int getUnsignedShort(byte[] a, int i) { return getShort(a, i) & 0xffff; }
    public static void setUnsignedShort(byte[] a, int i, int v) { setShort(a, i, (short) v); }
    public static float getFloat(byte[] a, int i) { return Float.intBitsToFloat(getInt(a, i)); }
    public static double getDouble(byte[] a, int i) { return Double.longBitsToDouble(getLong(a, i)); }
    public static void setFloat(byte[] a, int i, float v) { setInt(a, i, Float.floatToRawIntBits(v)); }
    public static void setDouble(byte[] a, int i, double v) { setLong(a, i, Double.doubleToRawLongBits(v)); }
}
//// java/nio/charset/Charset
package java.nio.charset;
public final class Charset implements Comparable<Charset> {
    private static final Charset utf8 = new Charset("UTF-8", 0), latin = new Charset("ISO-8859-1", 1), ascii = new Charset("US-ASCII", 2), be = new Charset("UTF-16BE", 3), le = new Charset("UTF-16LE", 4), u16 = new Charset("UTF-16", 5);
    private final String name; private final int kind;
    private Charset(String n, int k) { name = n; kind = k; }
    public static Charset defaultCharset() { return utf8; }
    private static Charset find(String n) { return switch (n.toUpperCase()) { case "UTF-8", "UTF8" -> utf8; case "ISO-8859-1", "ISO8859_1", "LATIN1", "WINDOWS-1252" -> latin; case "US-ASCII", "ASCII" -> ascii; case "UTF-16BE", "UNICODEBIG" -> be; case "UTF-16LE" -> le; case "UTF-16" -> u16; default -> null; }; }
    public static Charset forName(String n) { Charset c = find(n); if (c == null) throw new UnsupportedCharsetException(n); return c; }
    public static boolean isSupported(String n) { return find(n) != null; }
    public boolean isUtf8() { return kind == 0; }
    public char[] decode(byte[] b, int off, int n) {
        if (kind < 3) { char[] c = new char[n]; for (int i = 0; i < n; i++) { int v = b[off + i] & 255; c[i] = kind == 2 && v > 127 ? (char) 0xfffd : (char) v; } return c; }
        boolean big = kind != 4;
        if (kind == 5 && n >= 2 && (b[off] & 255) + (b[off + 1] & 255) == 0xfe + 0xff) { big = (b[off] & 255) == 0xfe; off += 2; n -= 2; }
        char[] c = new char[n / 2];
        for (int i = 0; i < c.length; i++) { int x = b[off + 2 * i] & 255, y = b[off + 2 * i + 1] & 255; c[i] = (char) (big ? x << 8 | y : y << 8 | x); }
        return c;
    }
    public byte[] encode(char[] v) {
        if (kind < 3) { byte[] b = new byte[v.length]; for (int i = 0; i < b.length; i++) b[i] = v[i] < (kind == 1 ? 256 : 128) ? (byte) v[i] : (byte) '?'; return b; }
        int k = kind == 5 ? 2 : 0;
        byte[] b = new byte[v.length * 2 + k];
        if (k > 0) { b[0] = (byte) 0xfe; b[1] = (byte) 0xff; }
        for (int i = 0; i < v.length; i++) { b[k + 2 * i + (kind == 4 ? 1 : 0)] = (byte) (v[i] >> 8); b[k + 2 * i + (kind == 4 ? 0 : 1)] = (byte) v[i]; }
        return b;
    }
    public java.nio.CharBuffer decode(java.nio.ByteBuffer b) { byte[] a = new byte[b.remaining()]; b.get(a); return java.nio.CharBuffer.wrap(new String(a, this).toCharArray()); }
    public java.nio.ByteBuffer encode(String s) { return java.nio.ByteBuffer.wrap(s.getBytes(this)); }
    public String name() { return name; }
    public String displayName() { return name; }
    public boolean canEncode() { return true; }
    public CharsetEncoder newEncoder() { return new CharsetEncoder(this, kind == 1 ? 256 : kind == 2 ? 128 : 65536); }
    public int compareTo(Charset c) { return name.compareTo(c.name); }
    public String toString() { return name; }
}
//// java/nio/charset/CharsetEncoder
package java.nio.charset;
public class CharsetEncoder {
    private final Charset charset;
    private final int limit;
    CharsetEncoder(Charset c, int limit) { charset = c; this.limit = limit; }
    public final Charset charset() { return charset; }
    public boolean canEncode(char c) { return c < limit && !Character.isSurrogate(c); }
    public boolean canEncode(CharSequence s) {
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c >= limit) return false;
            if (Character.isSurrogate(c) && !(Character.isHighSurrogate(c) && i + 1 < s.length() && Character.isLowSurrogate(s.charAt(++i)))) return false;
        }
        return true;
    }
    public final float maxBytesPerChar() { return limit < 65536 ? 1 : charset.isUtf8() ? 3 : 4; }
    public final float averageBytesPerChar() { return limit < 65536 ? 1 : charset.isUtf8() ? 1.1f : 2; }
    public final java.nio.ByteBuffer encode(java.nio.CharBuffer b) { return charset.encode(b.toString()); }
    public final CharsetEncoder reset() { return this; }
}
//// java/nio/charset/StandardCharsets
package java.nio.charset;
public final class StandardCharsets {
    public static final Charset UTF_8 = Charset.defaultCharset(), US_ASCII = Charset.forName("US-ASCII"), ISO_8859_1 = Charset.forName("ISO-8859-1"), UTF_16BE = Charset.forName("UTF-16BE"), UTF_16LE = Charset.forName("UTF-16LE"), UTF_16 = Charset.forName("UTF-16");
}
//// java/util/zip/Inflater
package java.util.zip;
import java.util.Arrays;
public class Inflater implements AutoCloseable {
    private static final class More extends RuntimeException {}   // than there is of the input yet
    private static final More more = new More();
    private static final int[] BASE = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, EXTRA = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0},
        FAR = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577}, ORDER = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    private final boolean raw;
    private byte[] in = new byte[0], out = new byte[65536];
    private int inEnd, outEnd, outAt, step, stored;      // step: 0 header, 1 a block begins, 2 stored, 3 codes, 4 the end of all
    private long bit, taken; private long given;
    private boolean last, done;
    private short[] lit, dist; private static short[] fixedLit, fixedDist;
    public Inflater() { this(false); }
    public Inflater(boolean nowrap) { raw = nowrap; }
    public void setInput(byte[] b) { setInput(b, 0, b.length); }
    public void setInput(byte[] b, int off, int n) {
        int from = (int) (bit >> 3), keep = Math.max(0, inEnd - from);
        if (in.length < keep + n) { byte[] w = new byte[Math.max(keep + n, 2048)]; System.arraycopy(in, from, w, 0, keep); in = w; } else System.arraycopy(in, from, in, 0, keep);
        System.arraycopy(b, off, in, keep, n);
        inEnd = keep + n; bit &= 7; given += n;
    }
    private int bits(int n) { if (bit + n > (long) inEnd << 3) throw more; int v = 0; for (int i = 0; i < n; i += 8) v |= (in[(int) ((bit + i) >> 3)] & 255) << i; int o = (int) bit & 7; if (o != 0 || n > 24) { long w = 0; int p = (int) (bit >> 3); for (int i = 0; i < 5 && p + i < inEnd; i++) w |= (in[p + i] & 255L) << 8 * i; v = (int) (w >>> o); } bit += n; return n == 32 ? v : v & (1 << n) - 1; }
    /** Codes by their bits: (symbol << 4 | length) for all that begin with them; the table has all 15 bits. */
    private static short[] table(int[] len, int from, int n) {
        int[] count = new int[16], next = new int[16];
        for (int i = 0; i < n; i++) count[len[from + i]]++;
        count[0] = 0;
        int max = 15; while (max > 1 && count[max] == 0) max--;
        for (int i = 1, c = 0; i < 16; i++) { c = c + count[i - 1] << 1; next[i] = c; }
        short[] t = new short[1 << max];
        for (int i = 0; i < n; i++) { int l = len[from + i]; if (l == 0) continue; int c = Integer.reverse(next[l]++) >>> 32 - l; for (; c < t.length; c += 1 << l) t[c] = (short) (i << 4 | l); }
        return t;
    }
    private int symbol(short[] t) throws DataFormatException {
        int p = (int) (bit >> 3), w = 0;
        for (int i = 0; i < 3 && p + i < inEnd; i++) w |= (in[p + i] & 255) << 8 * i;
        int e = t[w >>> ((int) bit & 7) & t.length - 1] & 0xffff, l = e & 15;
        if (bit + Math.max(l, 1) > (long) inEnd << 3) throw more;
        if (l == 0) throw new DataFormatException("invalid code");
        bit += l;
        return e >>> 4;
    }
    private void room(int n) { if (outEnd + n > out.length) { if (outAt > 65536) { int cut = Math.min(outAt, outEnd - 32768); System.arraycopy(out, cut, out, 0, outEnd - cut); outAt -= cut; outEnd -= cut; } if (outEnd + n > out.length) out = Arrays.copyOf(out, Math.max(out.length * 2, outEnd + n)); } }
    private void run(int want) throws DataFormatException {
        while (step < 5 && outEnd - outAt < want) {
            long mark = bit;
            try {
                switch (step) {
                    case 0 -> { if (!raw) { int h = bits(16); if ((h & 15) != 8 || ((h & 255) << 8 | h >> 8) % 31 != 0) throw new DataFormatException("incorrect header check"); } step = 1; }
                    case 1 -> block();
                    case 2 -> { int n = Math.min(stored, inEnd - (int) (bit >> 3)); if (n == 0 && stored > 0) throw more; room(n); System.arraycopy(in, (int) (bit >> 3), out, outEnd, n); outEnd += n; bit += (long) n << 3; stored -= n; if (stored == 0) step = last ? 4 : 1; }
                    case 3 -> {
                        int s = symbol(lit);
                        if (s < 256) { room(1); out[outEnd++] = (byte) s; }
                        else if (s == 256) step = last ? 4 : 1;
                        else {
                            int n = BASE[s - 257] + bits(EXTRA[s - 257]), d = symbol(dist), x = d < 4 ? 0 : d / 2 - 1, far = FAR[d] + bits(x);
                            if (far > outEnd) throw new DataFormatException("invalid distance too far back");
                            room(n);
                            for (int i = 0; i < n; i++, outEnd++) out[outEnd] = out[outEnd - far];
                        }
                    }
                    default -> { bit = bit + 7 & ~7L; if (!raw) bits(32); step = 5; done = true; }
                }
            } catch (More e) { bit = mark; return; }
        }
    }
    private void block() throws DataFormatException {
        boolean end = bits(1) == 1;
        switch (bits(2)) {
            case 0 -> { bit = bit + 7 & ~7L; stored = bits(16); bits(16); step = 2; }
            case 1 -> {
                if (fixedLit == null) { int[] l = new int[288]; Arrays.fill(l, 0, 144, 8); Arrays.fill(l, 144, 256, 9); Arrays.fill(l, 256, 280, 7); Arrays.fill(l, 280, 288, 8); int[] d = new int[30]; Arrays.fill(d, 5); fixedDist = table(d, 0, 30); fixedLit = table(l, 0, 288); }
                lit = fixedLit; dist = fixedDist; step = 3;
            }
            case 2 -> {
                int a = bits(5) + 257, b = bits(5) + 1, c = bits(4) + 4;
                int[] l = new int[19];
                for (int i = 0; i < c; i++) l[ORDER[i]] = bits(3);
                short[] t = table(l, 0, 19);
                int[] all = new int[a + b];
                for (int i = 0; i < a + b; ) {
                    int s = symbol(t);
                    if (s < 16) { all[i++] = s; continue; }
                    int v = s == 16 ? all[i - 1] : 0, n = s == 16 ? 3 + bits(2) : s == 17 ? 3 + bits(3) : 11 + bits(7);
                    while (n-- > 0) all[i++] = v;
                }
                lit = table(all, 0, a); dist = table(all, a, b); step = 3;
            }
            default -> throw new DataFormatException("invalid block type");
        }
        last = end;
    }
    public int inflate(byte[] b) throws DataFormatException { return inflate(b, 0, b.length); }
    public int inflate(byte[] b, int off, int n) throws DataFormatException {
        run(n);
        int k = Math.min(n, outEnd - outAt);
        System.arraycopy(out, outAt, b, off, k);
        outAt += k; taken += k;
        return k;
    }
    public boolean finished() { return done && outAt == outEnd; }
    public boolean needsInput() { return !done && outAt == outEnd; }
    public boolean needsDictionary() { return false; }
    boolean hasPendingOutput() { return outAt < outEnd; }
    public int getRemaining() { return inEnd - (int) (bit + 7 >> 3); }
    public int getTotalIn() { return (int) getBytesRead(); }
    public int getTotalOut() { return (int) taken; }
    public long getBytesRead() { return given - getRemaining(); }
    public long getBytesWritten() { return taken; }
    public void reset() { inEnd = outEnd = outAt = step = 0; bit = taken = given = 0; done = last = false; }
    public void end() {}
    public void close() {}
}
//// java/util/TimeZone
package java.util;
import java.time.*;
public class TimeZone implements Cloneable, java.io.Serializable {
    public static final int SHORT = 0, LONG = 1;
    private static native String name0();
    static native int offset0(String zone, long second);
    private static TimeZone system;
    private final ZoneId id;
    private TimeZone(ZoneId i) { id = i; }
    public static TimeZone getDefault() { if (system == null) { ZoneId z; try { z = ZoneId.of(name0()); } catch (DateTimeException e) { z = ZoneOffset.UTC; } system = new TimeZone(z); } return system; }
    public static void setDefault(TimeZone z) { system = z; }
    public static TimeZone getTimeZone(String n) { try { return new TimeZone(ZoneId.of(n)); } catch (DateTimeException e) { return new TimeZone(ZoneId.of("GMT")); } }
    public static TimeZone getTimeZone(ZoneId z) { return new TimeZone(z); }
    public static int offset(String zone, long second) { return offset0(zone, second); }
    public String getID() { return id.getId(); }
    public String getDisplayName() { return getID(); }
    public ZoneId toZoneId() { return id; }
    public int getOffset(long ms) { return id.getRules().getOffset(Instant.ofEpochMilli(ms)).getTotalSeconds() * 1000; }
    public int getRawOffset() { return id.getRules().getStandardOffset(Instant.now()).getTotalSeconds() * 1000; }
    public int getDSTSavings() { return 3600000; }
    public boolean useDaylightTime() { return !id.getRules().isFixedOffset(); }
    public boolean inDaylightTime(Date d) { return id.getRules().isDaylightSavings(Instant.ofEpochMilli(d.getTime())); }
    public boolean equals(Object o) { return o instanceof TimeZone t && t.id.equals(id); }
    public int hashCode() { return id.hashCode(); }
    public Object clone() { return new TimeZone(id); }
    public String toString() { return getID(); }
}
//// java/time/zone/ZoneRulesProvider
package java.time.zone;
import java.time.*;
import java.util.*;
/** What the system's C library knows of a zone, from 1970 to 2100. */
public abstract class ZoneRulesProvider {
    private static final HashMap<String, ZoneRules> known = new HashMap<>();
    public static Set<String> getAvailableZoneIds() { return Set.of("UTC", TimeZone.getDefault().getID()); }
    public static synchronized ZoneRules getRules(String id, boolean caching) {
        ZoneRules r = known.get(id);
        if (r != null) return r;
        if (!id.equals("UTC") && !id.equals("GMT") && !new java.io.File("/usr/share/zoneinfo/" + id).isFile()) throw new ZoneRulesException("Unknown time-zone ID: " + id);
        int base = TimeZone.offset(id, 0), at = base;
        ArrayList<ZoneOffsetTransition> all = new ArrayList<>();
        for (long t = 0, step = 14 * 86400; t < 4102444800L; t += step) {
            int next = TimeZone.offset(id, t + step);
            if (next == at) continue;
            long a = t, b = t + step;
            while (b - a > 1) { long m = (a + b) / 2; if (TimeZone.offset(id, m) == at) a = m; else b = m; }
            ZoneOffset x = ZoneOffset.ofTotalSeconds(at), y = ZoneOffset.ofTotalSeconds(TimeZone.offset(id, b));
            all.add(ZoneOffsetTransition.of(LocalDateTime.ofEpochSecond(b, 0, x), x, y));
            at = next;
        }
        ZoneOffset o = ZoneOffset.ofTotalSeconds(base);
        r = all.isEmpty() ? ZoneRules.of(o) : ZoneRules.of(o, o, List.of(), all, List.of());
        known.put(id, r);
        return r;
    }
}
//// jdk/internal/misc/VM
package jdk.internal.misc;
public class VM {
    public static long getNanoTimeAdjustment(long offset) { long ms = System.currentTimeMillis(); return (ms / 1000 - offset) * 1000000000L + ms % 1000 * 1000000; }
    public static boolean isBooted() { return true; }
    public static boolean initLevel(int n) { return true; }
    public static int initLevel() { return 4; }
    public static boolean isModuleSystemInited() { return true; }
    public static boolean isShutdown() { return false; }
    public static String getSavedProperty(String k) { return System.getProperty(k); }
    public static long maxDirectMemory() { return Runtime.getRuntime().maxMemory(); }
}
//// sun/nio/cs/ISO_8859_1
package sun.nio.cs;
public class ISO_8859_1 { public static final java.nio.charset.Charset INSTANCE = java.nio.charset.StandardCharsets.ISO_8859_1; }
//// sun/nio/cs/UTF_8
package sun.nio.cs;
public class UTF_8 { public static final java.nio.charset.Charset INSTANCE = java.nio.charset.StandardCharsets.UTF_8; }
//// sun/nio/cs/US_ASCII
package sun.nio.cs;
public class US_ASCII { public static final java.nio.charset.Charset INSTANCE = java.nio.charset.StandardCharsets.US_ASCII; }
//// java/util/logging/Level
package java.util.logging;
public class Level implements java.io.Serializable {
    public static final Level OFF = new Level("OFF", Integer.MAX_VALUE), SEVERE = new Level("SEVERE", 1000), WARNING = new Level("WARNING", 900), INFO = new Level("INFO", 800),
        CONFIG = new Level("CONFIG", 700), FINE = new Level("FINE", 500), FINER = new Level("FINER", 400), FINEST = new Level("FINEST", 300), ALL = new Level("ALL", Integer.MIN_VALUE);
    private final String name;
    private final int value;
    protected Level(String name, int value) { this.name = name; this.value = value; }
    public String getName() { return name; }
    public String getLocalizedName() { return name; }
    public final int intValue() { return value; }
    public final String toString() { return name; }
    public static Level parse(String s) { for (Level l : new Level[] {OFF, SEVERE, WARNING, INFO, CONFIG, FINE, FINER, FINEST, ALL}) if (l.name.equals(s) || String.valueOf(l.value).equals(s)) return l; throw new IllegalArgumentException("Bad level \"" + s + "\""); }
    public boolean equals(Object o) { return o instanceof Level l && l.value == value; }
    public int hashCode() { return value; }
}
//// java/util/logging/LogRecord
package java.util.logging;
public class LogRecord implements java.io.Serializable {
    private Level level;
    private String message, logger, sourceClass, sourceMethod;
    private Object[] parameters;
    private Throwable thrown;
    private long millis = System.currentTimeMillis();
    public LogRecord(Level level, String message) { this.level = java.util.Objects.requireNonNull(level); this.message = message; }
    public Level getLevel() { return level; }
    public void setLevel(Level l) { level = l; }
    public String getMessage() { return message; }
    public void setMessage(String m) { message = m; }
    public String getLoggerName() { return logger; }
    public void setLoggerName(String n) { logger = n; }
    public Object[] getParameters() { return parameters; }
    public void setParameters(Object[] p) { parameters = p; }
    public Throwable getThrown() { return thrown; }
    public void setThrown(Throwable t) { thrown = t; }
    public long getMillis() { return millis; }
    public void setMillis(long m) { millis = m; }
    public String getSourceClassName() { return sourceClass; }
    public void setSourceClassName(String n) { sourceClass = n; }
    public String getSourceMethodName() { return sourceMethod; }
    public void setSourceMethodName(String n) { sourceMethod = n; }
}
//// java/util/logging/Filter
package java.util.logging;
public interface Filter { boolean isLoggable(LogRecord r); }
//// java/util/logging/Formatter
package java.util.logging;
public abstract class Formatter {
    public abstract String format(LogRecord r);
    public String formatMessage(LogRecord r) {
        String m = r.getMessage();
        Object[] p = r.getParameters();
        if (m != null && p != null) for (int i = 0; i < p.length; i++) m = m.replace("{" + i + "}", String.valueOf(p[i]));
        return m;
    }
}
//// java/util/logging/SimpleFormatter
package java.util.logging;
public class SimpleFormatter extends Formatter {
    public String format(LogRecord r) { return (r.getLoggerName() == null ? "" : r.getLoggerName() + "\n") + r.getLevel() + ": " + formatMessage(r) + "\n" + (r.getThrown() == null ? "" : r.getThrown() + "\n"); }
}
//// java/util/logging/Handler
package java.util.logging;
public abstract class Handler {
    private Level level = Level.ALL;
    private Formatter formatter;
    private Filter filter;
    public abstract void publish(LogRecord r);
    public abstract void flush();
    public abstract void close() throws SecurityException;
    public Level getLevel() { return level; }
    public void setLevel(Level l) { level = java.util.Objects.requireNonNull(l); }
    public Formatter getFormatter() { return formatter; }
    public void setFormatter(Formatter f) { formatter = f; }
    public Filter getFilter() { return filter; }
    public void setFilter(Filter f) { filter = f; }
    public boolean isLoggable(LogRecord r) { return r != null && r.getLevel().intValue() >= level.intValue() && level != Level.OFF && (filter == null || filter.isLoggable(r)); }
}
//// java/util/logging/ConsoleHandler
package java.util.logging;
public class ConsoleHandler extends Handler {
    public ConsoleHandler() { setLevel(Level.INFO); setFormatter(new SimpleFormatter()); }
    public void publish(LogRecord r) { if (isLoggable(r)) System.err.print(getFormatter().format(r)); }
    public void flush() { System.err.flush(); }
    public void close() { flush(); }
}
//// java/util/logging/Logger
package java.util.logging;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.function.Supplier;
public class Logger {
    public static final String GLOBAL_LOGGER_NAME = "global";
    private static final HashMap<String, Logger> all = new HashMap<>();
    private static final Logger root = new Logger("", null);
    static { root.level = Level.INFO; root.handlers.add(new ConsoleHandler()); all.put("", root); }
    private final String name;
    private Level level;
    private Logger parent;
    private Filter filter;
    private boolean useParent = true;
    private final ArrayList<Handler> handlers = new ArrayList<>();
    protected Logger(String name, String bundle) { this.name = name; }
    public static synchronized Logger getLogger(String name) {
        Logger l = all.get(name);
        if (l == null) {
            int dot = name.lastIndexOf('.');
            l = new Logger(name, null);
            Logger up = root;
            for (; dot > 0; dot = name.lastIndexOf('.', dot - 1)) if (all.get(name.substring(0, dot)) instanceof Logger p) { up = p; break; }
            l.parent = up;
            for (Logger k : all.values()) if (k.parent == up && k.name.startsWith(name + ".")) k.parent = l;
            all.put(name, l);
        }
        return l;
    }
    public static Logger getLogger(String name, String bundle) { return getLogger(name); }
    public static Logger getAnonymousLogger() { Logger l = new Logger(null, null); l.parent = root; return l; }
    public static Logger getGlobal() { return getLogger(GLOBAL_LOGGER_NAME); }
    public String getName() { return name; }
    public Level getLevel() { return level; }
    public void setLevel(Level l) { level = l; }
    public Logger getParent() { return parent; }
    public void setParent(Logger p) { parent = p; }
    public Filter getFilter() { return filter; }
    public void setFilter(Filter f) { filter = f; }
    public boolean getUseParentHandlers() { return useParent; }
    public void setUseParentHandlers(boolean b) { useParent = b; }
    public void addHandler(Handler h) { handlers.add(java.util.Objects.requireNonNull(h)); }
    public void removeHandler(Handler h) { handlers.remove(h); }
    public Handler[] getHandlers() { return handlers.toArray(new Handler[0]); }
    public boolean isLoggable(Level l) {
        Logger k = this;
        while (k.level == null && k.parent != null) k = k.parent;
        return k.level != Level.OFF && l.intValue() >= (k.level == null ? Level.INFO : k.level).intValue();
    }
    public void log(LogRecord r) {
        if (!isLoggable(r.getLevel()) || (filter != null && !filter.isLoggable(r))) return;
        for (Logger k = this; k != null; k = k.useParent ? k.parent : null) for (Handler h : k.getHandlers()) h.publish(r);
    }
    private void put(Level l, String m, Object[] p, Throwable t) { if (!isLoggable(l)) return; LogRecord r = new LogRecord(l, m); r.setLoggerName(name); r.setParameters(p); r.setThrown(t); log(r); }
    public void log(Level l, String m) { put(l, m, null, null); }
    public void log(Level l, Supplier<String> m) { if (isLoggable(l)) put(l, m.get(), null, null); }
    public void log(Level l, String m, Object p) { put(l, m, new Object[] {p}, null); }
    public void log(Level l, String m, Object[] p) { put(l, m, p, null); }
    public void log(Level l, String m, Throwable t) { put(l, m, null, t); }
    public void log(Level l, Throwable t, Supplier<String> m) { if (isLoggable(l)) put(l, m.get(), null, t); }
    public void logp(Level l, String c, String n, String m) { put(l, m, null, null); }
    public void logp(Level l, String c, String n, String m, Object p) { put(l, m, new Object[] {p}, null); }
    public void logp(Level l, String c, String n, String m, Object[] p) { put(l, m, p, null); }
    public void logp(Level l, String c, String n, String m, Throwable t) { put(l, m, null, t); }
    public void entering(String c, String m) { put(Level.FINER, "ENTRY", null, null); }
    public void exiting(String c, String m) { put(Level.FINER, "RETURN", null, null); }
    public void throwing(String c, String m, Throwable t) { put(Level.FINER, "THROW", null, t); }
    public void severe(String m) { log(Level.SEVERE, m); }
    public void warning(String m) { log(Level.WARNING, m); }
    public void info(String m) { log(Level.INFO, m); }
    public void config(String m) { log(Level.CONFIG, m); }
    public void fine(String m) { log(Level.FINE, m); }
    public void finer(String m) { log(Level.FINER, m); }
    public void finest(String m) { log(Level.FINEST, m); }
    public void severe(Supplier<String> m) { log(Level.SEVERE, m); }
    public void warning(Supplier<String> m) { log(Level.WARNING, m); }
    public void info(Supplier<String> m) { log(Level.INFO, m); }
    public void fine(Supplier<String> m) { log(Level.FINE, m); }
}
