/* Internal string builder; see fmt.h. */
#include "fmt.h"

#include <math.h>
#include <stdlib.h>

void pc_sb_init(pc_strbuf_t *sb, char *buf, size_t size)
{
    sb->buf = buf;
    sb->size = size;
    sb->len = 0;
    if (size > 0) {
        buf[0] = '\0';
    }
}

static void put_char(pc_strbuf_t *sb, char c)
{
    if (sb->size == 0 || sb->len + 1 >= sb->size) {
        return; /* full: cut off */
    }
    sb->buf[sb->len++] = c;
    sb->buf[sb->len] = '\0';
}

void pc_sb_str(pc_strbuf_t *sb, const char *text)
{
    while (text != NULL && *text != '\0') {
        put_char(sb, *text++);
    }
}

static void put_unsigned(pc_strbuf_t *sb, unsigned long long value, int min_digits)
{
    char digits[24];
    int n = 0;
    do {
        digits[n++] = (char)('0' + (int)(value % 10u));
        value /= 10u;
    } while (value != 0u && n < (int)sizeof digits);
    while (n < min_digits && n < (int)sizeof digits) {
        digits[n++] = '0';
    }
    while (n > 0) {
        put_char(sb, digits[--n]);
    }
}

void pc_sb_int(pc_strbuf_t *sb, long value)
{
    if (value < 0) {
        put_char(sb, '-');
        /* -(value + 1) + 1 avoids overflow for LONG_MIN */
        put_unsigned(sb, (unsigned long long)(-(value + 1)) + 1u, 1);
    } else {
        put_unsigned(sb, (unsigned long long)value, 1);
    }
}

void pc_sb_2digits(pc_strbuf_t *sb, int value)
{
    if (value < 0) {
        pc_sb_int(sb, value);
        return;
    }
    put_unsigned(sb, (unsigned long long)value, 2);
}

/* 2^52: below this every double has a fractional resolution of at least 1,
 * so the integer rounding below is exact. */
#define PC_FMT_EXACT_LIMIT 4503599627370496.0

static const double POW10[] = {1.0, 10.0, 100.0, 1000.0, 10000.0, 100000.0, 1000000.0};
#define PC_FMT_MAX_DECIMALS 6

/* Very large magnitudes (never sensible sensor values) are printed as
 * d.ddde+NN instead of Python's full digits. */
static void put_large(pc_strbuf_t *sb, double a)
{
    int exponent = (int)floor(log10(a));
    double mantissa = a / pow(10.0, exponent);
    if (mantissa >= 10.0) {
        mantissa /= 10.0;
        exponent++;
    }
    pc_sb_fixed(sb, mantissa, 3);
    pc_sb_str(sb, "e+");
    pc_sb_int(sb, exponent);
}

void pc_sb_fixed(pc_strbuf_t *sb, double value, int decimals)
{
    double a, p, scaled, err, whole, frac;
    unsigned long long n, p_int;

    if (decimals < 0) {
        decimals = 0;
    }
    if (decimals > PC_FMT_MAX_DECIMALS) {
        decimals = PC_FMT_MAX_DECIMALS;
    }
    if (isnan(value)) {
        pc_sb_str(sb, "nan");
        return;
    }
    if (signbit(value)) {
        put_char(sb, '-'); /* Python prints -0.0 too */
    }
    a = fabs(value);
    if (isinf(a)) {
        pc_sb_str(sb, "inf");
        return;
    }
    p = POW10[decimals];
    scaled = a * p;
    if (scaled >= PC_FMT_EXACT_LIMIT) {
        put_large(sb, a);
        return;
    }

    /* Round to nearest, ties to even, using the EXACT value of a * p:
     * fma() gives the rounding error of the multiplication, so a value that
     * only looks like a tie after multiplying (0.15 * 10 == 1.5) is rounded
     * the way Python and printf round it (0.15 -> "0.1"). */
    err = fma(a, p, -scaled);
    whole = floor(scaled);
    frac = scaled - whole;
    if (frac > 0.5 || (frac == 0.5 && (err > 0.0 || (err == 0.0 && fmod(whole, 2.0) != 0.0)))) {
        whole += 1.0;
    }

    n = (unsigned long long)whole;
    p_int = (unsigned long long)p;
    put_unsigned(sb, n / p_int, 1);
    if (decimals > 0) {
        put_char(sb, '.');
        put_unsigned(sb, n % p_int, decimals);
    }
}

void pc_sb_repr(pc_strbuf_t *sb, double value)
{
    char tmp[48];
    pc_strbuf_t t;
    int decimals;

    if (isnan(value) || isinf(value)) {
        pc_sb_fixed(sb, value, 1);
        return;
    }
    /* Fewest decimals (at least one) that read back as the same double. */
    for (decimals = 1; decimals <= PC_FMT_MAX_DECIMALS; decimals++) {
        pc_sb_init(&t, tmp, sizeof tmp);
        pc_sb_fixed(&t, value, decimals);
        if (strtod(tmp, NULL) == value) {
            break;
        }
    }
    pc_sb_str(sb, tmp);
}
