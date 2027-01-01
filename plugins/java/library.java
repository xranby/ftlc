//// java/lang/Object
package java.lang;
public class Object {
    public Object() {}
    public final native Class<?> getClass();
    public native int hashCode();
    public boolean equals(Object o) { return this == o; }
    protected native Object clone() throws CloneNotSupportedException;
    public String toString() { return getClass().getName() + "@" + Integer.toHexString(hashCode()); }
    public final void notify() {}
    public final void notifyAll() {}
    public final void wait() throws InterruptedException { throw new IllegalMonitorStateException("there is one thread: nothing can wake it"); }
    public final void wait(long ms) throws InterruptedException { Thread.sleep(ms); }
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
    public String(byte[] b, int off, int n, java.nio.charset.Charset cs) { if (cs.isLatin()) { value = new char[n]; for (int i = 0; i < n; i++) value[i] = (char) (b[off + i] & 0xff); } else value = decode(b, off, n); }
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
    public byte[] getBytes(java.nio.charset.Charset c) { if (!c.isLatin()) return utf8(); byte[] b = new byte[value.length]; for (int i = 0; i < b.length; i++) b[i] = value[i] < 256 ? (byte) value[i] : (byte) '?'; return b; }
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
    public static Integer getInteger(String s) { return null; }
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
    
    public static Long getInteger(String s) { return null; }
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
    public static boolean getBoolean(String n) { return false; }
    public boolean booleanValue() { return value; }
    public int hashCode() { return hashCode(value); }
    public boolean equals(Object o) { return o instanceof Boolean b && b.value == value; }
    public int compareTo(Boolean b) { return compare(value, b.value); }
    public String toString() { return value ? "true" : "false"; }
}
//// java/lang/Character
package java.lang;
public final class Character implements java.io.Serializable, Comparable<Character> {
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
    public static double scalb(double d, int n) { while (n > 1000) { d *= 0x1.0p1000; n -= 1000; } while (n < -1000) { d *= 0x1.0p-1000; n += 1000; } return d * Double.longBitsToDouble((long) (n + 1023) << 52); }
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
    static native void sleep0(long ns);
    private static native void exit0(int c);
    static void flush() { out.flush(); err.flush(); }
    public static void exit(int c) { flush(); exit0(c); }
    public static String lineSeparator() { return "\n"; }
    public static String getProperty(String k) {
        return switch (k) {
            case "line.separator" -> "\n";
            case "file.separator" -> "/";
            case "path.separator" -> ":";
            case "os.name" -> "Linux";
            case "java.version", "java.specification.version" -> "25";
            case "java.vendor" -> "FTLC";
            case "java.vm.name" -> "FTLC ahead of time";
            case "user.dir" -> getenv("PWD");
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
    public FileInputStream(String path) throws FileNotFoundException { fd = System.openFile(path, 0); if (fd < 0) throw new FileNotFoundException(path + " (No such file or directory)"); }
    public int read() throws IOException { byte[] b = new byte[1]; return read(b, 0, 1) < 1 ? -1 : b[0] & 0xff; }
    public int read(byte[] b, int off, int n) throws IOException { if (n == 0) return 0; int k = System.readFile(fd, b, off, n); return k <= 0 ? -1 : k; }
    public void close() { if (fd >= 0) System.closeFile(fd); fd = -1; }
}
//// java/io/FileOutputStream
package java.io;
public class FileOutputStream extends OutputStream {
    private int fd;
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
//// java/lang/Thread
package java.lang;
public class Thread implements Runnable {
    private static final Thread main = new Thread("main");
    private final Runnable run;
    private String name;
    public Thread() { this(null, "Thread"); }
    public Thread(String n) { this(null, n); }
    public Thread(Runnable r) { this(r, "Thread"); }
    public Thread(Runnable r, String n) { run = r; name = n; }
    public static Thread currentThread() { return main; }
    public static void sleep(long ms) throws InterruptedException { System.sleep0(ms * 1000000); }
    public static void sleep(java.time.Duration d) throws InterruptedException { System.sleep0(d.toNanos()); }
    public static void yield() {}
    public static void onSpinWait() {}
    public static boolean interrupted() { return false; }
    public boolean isInterrupted() { return false; }
    public void interrupt() {}
    public final String getName() { return name; }
    public final void setName(String n) { name = n; }
    public long threadId() { return 1; }
    public long getId() { return 1; }
    public void run() { if (run != null) run.run(); }
    public void start() { throw new UnsupportedOperationException("programs compiled ahead of time by FTLC have one thread"); }
    public final void join() throws InterruptedException {}
    public final void setDaemon(boolean b) {}
}
//// java/lang/ThreadLocal
package java.lang;
import java.util.function.Supplier;
public class ThreadLocal<T> {
    private T value;
    private boolean set;
    private Supplier<? extends T> first;
    public static <S> ThreadLocal<S> withInitial(Supplier<? extends S> s) { ThreadLocal<S> t = new ThreadLocal<>(); t.first = s; return t; }
    protected T initialValue() { return first == null ? null : first.get(); }
    public T get() { if (!set) { value = initialValue(); set = true; } return value; }
    public void set(T v) { value = v; set = true; }
    public void remove() { value = null; set = false; }
}
//// java/lang/Record
package java.lang;
public abstract class Record {
    protected Record() {}
}
//// java/util/Locale
package java.util;
public final class Locale {
    public static final Locale ROOT = new Locale("", ""), ENGLISH = new Locale("en", ""), US = new Locale("en", "US"), UK = new Locale("en", "GB");
    private final String language, country;
    public Locale(String l, String c) { language = l; country = c; }
    public static Locale getDefault() { return ROOT; }
    public String toString() { return country.isEmpty() ? language : language + "_" + country; }
}
//// java/nio/charset/Charset
package java.nio.charset;
public final class Charset {
    private static final Charset utf8 = new Charset("UTF-8"), latin = new Charset("ISO-8859-1");
    private final String name;
    private Charset(String n) { name = n; }
    public boolean isLatin() { return this == latin; }
    public static Charset defaultCharset() { return utf8; }
    public static Charset forName(String n) { if (n.equalsIgnoreCase("ISO-8859-1")) return latin; if (!n.equalsIgnoreCase("UTF-8")) throw new IllegalArgumentException("only UTF-8 and ISO-8859-1 are here, not " + n); return utf8; }
    public String name() { return name; }
    public String toString() { return name; }
}
//// java/nio/charset/StandardCharsets
package java.nio.charset;
public final class StandardCharsets {
    public static final Charset UTF_8 = Charset.defaultCharset(), US_ASCII = UTF_8, ISO_8859_1 = Charset.forName("ISO-8859-1");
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
//// java/util/concurrent/ThreadLocalRandom
package java.util.concurrent;
public class ThreadLocalRandom extends java.util.Random {
    private static final ThreadLocalRandom one = new ThreadLocalRandom();
    public static ThreadLocalRandom current() { return one; }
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
    public final int updateAndGet(IntUnaryOperator f) { return value = f.applyAsInt(value); }
    public final int getAndUpdate(IntUnaryOperator f) { int o = value; value = f.applyAsInt(o); return o; }
    public final int accumulateAndGet(int x, IntBinaryOperator f) { return value = f.applyAsInt(value, x); }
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
    public final long updateAndGet(LongUnaryOperator f) { return value = f.applyAsLong(value); }
    public final long getAndUpdate(LongUnaryOperator f) { long o = value; value = f.applyAsLong(o); return o; }
    public final long accumulateAndGet(long x, LongBinaryOperator f) { return value = f.applyAsLong(value, x); }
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
    public final V updateAndGet(UnaryOperator<V> f) { return value = f.apply(value); }
    public final V getAndUpdate(UnaryOperator<V> f) { V o = value; value = f.apply(o); return o; }
    public String toString() { return String.valueOf(value); }
}
//// java/util/concurrent/ConcurrentHashMap
package java.util.concurrent;
public class ConcurrentHashMap<K, V> extends java.util.HashMap<K, V> implements ConcurrentMap<K, V> {
    public ConcurrentHashMap() {}
    public ConcurrentHashMap(int n) { super(n); }
    public ConcurrentHashMap(int n, float f) { super(n, f); }
    public ConcurrentHashMap(int n, float f, int threads) { super(n, f); }
    public ConcurrentHashMap(java.util.Map<? extends K, ? extends V> m) { super(m); }
    public V getOrDefault(Object k, V d) { return super.getOrDefault(k, d); }
    public V putIfAbsent(K k, V v) { return super.putIfAbsent(k, v); }
    public boolean remove(Object k, Object v) { return super.remove(k, v); }
    public boolean replace(K k, V a, V b) { return super.replace(k, a, b); }
    public V replace(K k, V v) { return super.replace(k, v); }
    public V computeIfAbsent(K k, java.util.function.Function<? super K, ? extends V> f) { return super.computeIfAbsent(k, f); }
    public V computeIfPresent(K k, java.util.function.BiFunction<? super K, ? super V, ? extends V> f) { return super.computeIfPresent(k, f); }
    public V compute(K k, java.util.function.BiFunction<? super K, ? super V, ? extends V> f) { return super.compute(k, f); }
    public V merge(K k, V v, java.util.function.BiFunction<? super V, ? super V, ? extends V> f) { return super.merge(k, v, f); }
    public void forEach(java.util.function.BiConsumer<? super K, ? super V> f) { super.forEach(f); }
    public void replaceAll(java.util.function.BiFunction<? super K, ? super V, ? extends V> f) { super.replaceAll(f); }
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
}
//// jdk/internal/access/JavaLangAccess
package jdk.internal.access;
public abstract class JavaLangAccess {
    public abstract <E extends Enum<E>> E[] getEnumConstantsShared(Class<E> c);
    public abstract Object newArray(Class<?> c, int n);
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
    public static final int ARRAY_OBJECT_INDEX_SCALE = 8;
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
public class ForkJoinPool {
    private static final ForkJoinPool one = new ForkJoinPool();
    public ForkJoinPool() {}
    public ForkJoinPool(int n) {}
    public static ForkJoinPool commonPool() { return one; }
    public static int getCommonPoolParallelism() { return 1; }
    public int getParallelism() { return 1; }
    public <T> T invoke(ForkJoinTask<T> t) { return t.invoke(); }
}
//// java/util/concurrent/ForkJoinWorkerThread
package java.util.concurrent;
public class ForkJoinWorkerThread extends Thread { public ForkJoinPool getPool() { return ForkJoinPool.commonPool(); } }
