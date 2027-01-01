import java.math.*;
import java.util.*;
public class Numbers {
    public static void main(String[] args) {
        BigInteger f = BigInteger.ONE; for (int i = 2; i <= 60; i++) f = f.multiply(BigInteger.valueOf(i)); System.out.println(f + " " + f.bitLength() + " " + f.mod(BigInteger.valueOf(1000003)));
        BigInteger q = BigInteger.ONE, r = BigInteger.ZERO, t = BigInteger.ONE, k = BigInteger.ONE, n = BigInteger.valueOf(3), l = BigInteger.valueOf(3); StringBuilder pi = new StringBuilder(); BigInteger four = BigInteger.valueOf(4), seven = BigInteger.valueOf(7), two = BigInteger.TWO, three = BigInteger.valueOf(3);
        while (pi.length() < 60) { if (four.multiply(q).add(r).subtract(t).compareTo(n.multiply(t)) < 0) { pi.append(n); BigInteger nr = BigInteger.TEN.multiply(r.subtract(n.multiply(t))); n = BigInteger.TEN.multiply(three.multiply(q).add(r)).divide(t).subtract(BigInteger.TEN.multiply(n)); q = q.multiply(BigInteger.TEN); r = nr; } else { BigInteger nr = two.multiply(q).add(r).multiply(l), nn = q.multiply(seven.multiply(k)).add(two).add(r.multiply(l)).divide(t.multiply(l)); q = q.multiply(k); t = t.multiply(l); l = l.add(two); k = k.add(BigInteger.ONE); n = nn; r = nr; } } System.out.println(pi);
        System.out.println(new BigInteger("123456789012345678901234567890").pow(3).toString(16) + " " + BigInteger.valueOf(97).modPow(new BigInteger("1000000007"), new BigInteger("998244353")) + " " + new BigInteger("1000000007").isProbablePrime(20) + " " + BigInteger.valueOf(48).gcd(BigInteger.valueOf(180)));
        BigDecimal a = new BigDecimal("10"), b = new BigDecimal("3"); System.out.println(a.divide(b, 20, RoundingMode.HALF_UP) + " " + a.divide(b, MathContext.DECIMAL64) + " " + new BigDecimal("1.10").add(new BigDecimal("2.205")) + " " + new BigDecimal("2.50").stripTrailingZeros() + " " + new BigDecimal("1234.5678").setScale(2, RoundingMode.HALF_EVEN) + " " + BigDecimal.valueOf(0.1).multiply(BigDecimal.valueOf(3)) + " " + new BigDecimal("1e10").toPlainString() + " " + new BigDecimal("2").sqrt(new MathContext(30)));
    }
}
