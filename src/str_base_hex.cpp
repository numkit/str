// src/str_base_hex.cpp
//
// Radix and IEEE-754 hex conversions backed by keel::format_u64 / keel::parse_u64.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/bits.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/number.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/utf8.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>
#include <numkit/value/coercions.hpp>

namespace numkit::str {

namespace {

keel::String toBaseString(keel::u64 v, keel::i32 base, keel::i32 minWidth,
                          keel::Allocator *alloc = keel::default_allocator())
{
    char buf[72];
    const keel::usize n = keel::format_u64(v, base, true, buf, sizeof(buf));
    const keel::usize minW = (minWidth > 0) ? keel::as<keel::usize>(minWidth) : 0u;
    keel::String out(alloc);
    if (n < minW) {
        out.resize(minW - n, '0');
    }
    out.append(keel::StringRef(buf, n));
    return out;
}

keel::u64 valueToUnsignedBaseBits(const Value &d, keel::usize idx, keel::f64 v,
                                keel::i32 base, keel::i32 &autoMinWidth)
{
    if (!keel::is_finite(v) || v != keel::trunc(v)) {
        throw Error("dec2*: value must be a finite integer",
                    0, 0, "dec2", "", "numkit:dec2:nonInteger");
    }
    auto signedToBits = [&](keel::i64 iv, keel::usize bits) -> keel::u64 {
        if (iv >= 0) return keel::as<keel::u64>(iv);
        if (base != 2 && base != 16) {
            throw Error("dec2*: value must be non-negative",
                        0, 0, "dec2", "", "numkit:dec2:negative");
        }
        const keel::u64 mask = (bits >= 64u) ? keel::Limits<keel::u64>::kMax : keel::low_bits_mask<keel::u64>(keel::as<keel::u32>(bits));
        autoMinWidth = keel::max<keel::i32>(autoMinWidth, (base == 2) ? keel::as<keel::i32>(bits) : keel::as<keel::i32>(bits / 4u));
        return keel::as<keel::u64>(iv) & mask;
    };
    if (d.type() == ValueType::INT64) {
        return signedToBits(d.data<keel::i64>()[idx], 64u);
    }
    if (d.type() == ValueType::UINT64) {
        return d.data<keel::u64>()[idx];
    }
    if (isSignedIntegerType(d.type())) {
        return signedToBits(keel::as<keel::i64>(v), intBitWidth(d.type()));
    }
    if (isUnsignedIntegerType(d.type())) {
        return keel::as<keel::u64>(v);
    }
    if (v < 0.0) {
        const keel::i64 iv = keel::as<keel::i64>(v);
        const keel::usize bits = (iv >= -128) ? 8u
            : (iv >= -32768) ? 16u
            : (iv >= -2147483648LL) ? 32u : 64u;
        return signedToBits(iv, bits);
    }
    return keel::as<keel::u64>(v);
}

Value vecToBaseMatrix(const Value &d, keel::i32 base, keel::i32 minWidth, keel::Allocator *mr)
{
    const keel::usize n = d.numel();
    if (n == 0u) return Value::matrix(0u, 0u, ValueType::CHAR, mr);
    if (n == 1u) {
        keel::i32 autoW = minWidth;
        const keel::u64 bits = valueToUnsignedBaseBits(d, 0u, d.toScalar(), base, autoW);
        return Value::fromString(toBaseString(bits, base, autoW), mr);
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    auto *salloc = scratch.allocator();
    keel::Array<keel::String> rows(salloc);
    rows.reserve(n);
    const auto dv = coerce::viewDouble(d, scratch);
    keel::i32 maxW = minWidth;
    for (keel::usize i = 0u; i < n; ++i) {
        const keel::u64 bits = valueToUnsignedBaseBits(d, i, dv[i], base, maxW);
        rows.push_back(toBaseString(bits, base, 0, salloc));
        maxW = keel::max<keel::i32>(maxW, keel::as<keel::i32>(rows.back().size()));
    }
    auto m = Value::matrixUninit(n, keel::as<keel::usize>(maxW), ValueType::CHAR, mr);
    char *dst = m.dataMut<char>();
    for (keel::usize r = 0u; r < n; ++r) {
        const keel::i32 pad = maxW - keel::as<keel::i32>(rows[r].size());
        const keel::usize padU = keel::as<keel::usize>(pad);
        const keel::usize maxWU = keel::as<keel::usize>(maxW);
        for (keel::usize c = 0u; c < padU; ++c) {
            dst[c * n + r] = '0';
        }
        for (keel::usize c = padU; c < maxWU; ++c) {
            dst[c * n + r] = rows[r][c - padU];
        }
    }
    return m;
}

keel::f64 hexBitsToDouble(keel::StringRef raw)
{
    char h[16];
    keel::usize hlen = 0u;
    keel::for_each(raw.data(), raw.size(), [&](char c) {
        if (keel::is_ascii_space(c)) return;
        if (!keel::is_ascii_hex_digit(c)) {
            throw Error(keel::format("hex2num: invalid hex digit '{}'", c),
                        0, 0, "hex2num", "", "numkit:hex2num:badDigit");
        }
        if (hlen < 16u) h[hlen++] = c;
    });
    for (keel::usize i = hlen; i < 16u; ++i) {
        h[i] = '0';
    }
    const auto parsed = keel::parse_u64(keel::StringRef(h, 16u), 16);
    if (parsed.is_err()) {
        throw Error("hex2num: invalid hex literal",
                    0, 0, "hex2num", "", "numkit:hex2num:badDigit");
    }
    return keel::bit_cast<keel::f64>(parsed.value());
}

keel::u64 parseBaseN(keel::StringRef s, keel::i32 base)
{
    keel::ArenaTemp scratch = keel::get_scratch(nullptr);
    keel::String cleaned(scratch.allocator());
    cleaned.reserve(s.size());
    keel::for_each(s.data(), s.size(), [&](char c) {
        if (!keel::is_ascii_space(c)) cleaned.push_back(c);
    });
    if (cleaned.empty()) return 0u;
    if (cleaned[0] == '+' || cleaned[0] == '-') {
        throw Error(keel::format("base2dec: invalid digit '{}'", cleaned[0]),
                    0, 0, "base2dec", "", "numkit:base2dec:badDigit");
    }
    const auto parsed = keel::parse_u64(cleaned.as_ref(), base);
    if (parsed.is_err()) {
        const keel::usize off = parsed.error().offset;
        const char bad = (off < cleaned.size()) ? cleaned[off] : '?';
        throw Error(keel::format("base2dec: digit '{}' invalid for base {}", bad, base),
                    0, 0, "base2dec", "", "numkit:base2dec:badDigit");
    }
    return parsed.value();
}

Value base2decFixed(const Value &s, keel::i32 base, keel::Allocator *mr)
{
    const keel::usize rows = keel::as<keel::usize>(s.dims().rows());
    if (s.type() == ValueType::CHAR && rows > 1u) {
        const keel::usize cols = s.numel() / rows;
        const keel::ArrayRef<char> src = s.span<char>();
        Value out = Value::matrix(rows, 1u, ValueType::DOUBLE, mr);
        keel::f64 *od = out.dataMut<keel::f64>();
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        keel::String row(scratch.allocator());
        row.reserve(cols);
        for (keel::usize r = 0u; r < rows; ++r) {
            row.clear();
            for (keel::usize c = 0u; c < cols; ++c) {
                row.push_back(src[c * rows + r]);
            }
            od[r] = keel::as<keel::f64>(parseBaseN(row.as_ref(), base));
        }
        return out;
    }
    if (s.isCell() || (s.isString() && !s.isScalar())) {
        const keel::usize outR = s.isCell() ? s.numel() : s.dims().rows();
        const keel::usize outC = s.isCell() ? 1u : s.dims().cols();
        Value out = Value::matrix(outR, outC, ValueType::DOUBLE, mr);
        keel::f64 *od = out.dataMut<keel::f64>();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            const keel::StringRef sr = s.isCell() ? cells::at(s, i).asStringRef() : strings::elemRef(s, i);
            od[i] = keel::as<keel::f64>(parseBaseN(sr, base));
        }
        return out;
    }
    return Value::scalar(keel::as<keel::f64>(parseBaseN(s.asStringRef(), base)), mr);
}

} // namespace

Value dec2bin(const Value &d, keel::i32 minDigits, keel::Allocator *mr)
{
    return vecToBaseMatrix(d, 2, minDigits, mr);
}

Value dec2bin(const Value &d, const Value &minDigits, keel::Allocator *mr)
{
    const keel::i32 n = (!minDigits.isEmpty())
        ? argcheck::expectedInteger(
            argcheck::expectedReal(minDigits, 2, "n", "dec2bin"), 2, "n", "dec2bin")
        : 0;
    return dec2bin(d, n, mr);
}

Value dec2hex(const Value &d, keel::i32 minDigits, keel::Allocator *mr)
{
    return vecToBaseMatrix(d, 16, minDigits, mr);
}

Value dec2hex(const Value &d, const Value &minDigits, keel::Allocator *mr)
{
    const keel::i32 n = (!minDigits.isEmpty())
        ? argcheck::expectedInteger(
            argcheck::expectedReal(minDigits, 2, "n", "dec2hex"), 2, "n", "dec2hex")
        : 0;
    return dec2hex(d, n, mr);
}

Value dec2base(const Value &d, keel::i32 base, keel::i32 minDigits, keel::Allocator *mr)
{
    if (base < 2 || base > 36) {
        throw Error("dec2base: base must be in 2..36",
                    0, 0, "dec2base", "", "numkit:dec2base:badBase");
    }
    return vecToBaseMatrix(d, base, minDigits, mr);
}

Value dec2base(const Value &d, const Value &baseVal, const Value &minDigits, keel::Allocator *mr)
{
    const keel::f64 bv = argcheck::expectedReal(baseVal, 2, "base", "dec2base");
    keel::discard(argcheck::expectedInteger(bv, 2, "base", "dec2base"));
    argcheck::expectedBetween(bv, 2.0, 36.0, 2, "base", "dec2base");
    const keel::i32 base = keel::as<keel::i32>(bv);
    const keel::i32 len = (!minDigits.isEmpty())
        ? argcheck::expectedInteger(
            argcheck::expectedReal(minDigits, 3, "len", "dec2base"), 3, "len", "dec2base")
        : 0;
    return dec2base(d, base, len, mr);
}

Value base2dec(const Value &s, keel::i32 base, keel::Allocator *mr)
{
    if (base < 2 || base > 36) {
        throw Error("base2dec: base must be in 2..36",
                    0, 0, "base2dec", "", "numkit:base2dec:badBase");
    }
    return base2decFixed(s, base, mr);
}

Value base2dec(const Value &s, const Value &baseVal, keel::Allocator *mr)
{
    const keel::f64 bv = argcheck::expectedReal(baseVal, 2, "base", "base2dec");
    keel::discard(argcheck::expectedInteger(bv, 2, "base", "base2dec"));
    argcheck::expectedBetween(bv, 2.0, 36.0, 2, "base", "base2dec");
    return base2dec(s, keel::as<keel::i32>(bv), mr);
}

Value bin2dec(const Value &s, keel::Allocator *mr)
{
    return base2decFixed(s, 2, mr);
}

Value hex2dec(const Value &s, keel::Allocator *mr)
{
    return base2decFixed(s, 16, mr);
}

Value hex2num(const Value &s, keel::Allocator *mr)
{
    const keel::usize rows = keel::as<keel::usize>(s.dims().rows());
    if (s.type() == ValueType::CHAR && rows > 1u) {
        const keel::usize cols = s.numel() / rows;
        const keel::ArrayRef<char> src = s.span<char>();
        Value out = Value::matrix(rows, 1u, ValueType::DOUBLE, mr);
        keel::f64 *od = out.dataMut<keel::f64>();
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        keel::String row(scratch.allocator());
        row.reserve(cols);
        for (keel::usize r = 0u; r < rows; ++r) {
            row.clear();
            for (keel::usize c = 0u; c < cols; ++c) {
                row.push_back(src[c * rows + r]);
            }
            od[r] = hexBitsToDouble(row.as_ref());
        }
        return out;
    }
    if (s.isCell() || (s.isString() && !s.isScalar())) {
        const keel::usize outR = s.isCell() ? s.numel() : s.dims().rows();
        const keel::usize outC = s.isCell() ? 1u : s.dims().cols();
        Value out = Value::matrix(outR, outC, ValueType::DOUBLE, mr);
        keel::f64 *od = out.dataMut<keel::f64>();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            const keel::StringRef sr = s.isCell() ? cells::at(s, i).asStringRef() : strings::elemRef(s, i);
            od[i] = hexBitsToDouble(sr);
        }
        return out;
    }
    return Value::scalar(hexBitsToDouble(s.asStringRef()), mr);
}

Value num2hex(const Value &x, keel::Allocator *mr)
{
    const ValueType t = x.type();
    const bool single = (t == ValueType::SINGLE);
    const bool dbl = (t == ValueType::DOUBLE);
    if (!single && !dbl) {
        throw Error("num2hex: inputs must be floating point (single or double)",
                    0, 0, "num2hex", "", "numkit:num2hex:notFloat");
    }

    const keel::usize n = x.numel();
    const keel::usize W = single ? 8u : 16u;
    if (n == 0u) return Value::matrix(0u, W, ValueType::CHAR, mr);

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const auto xv = coerce::viewDouble(x, scratch);
    Value m = Value::matrix(n, W, ValueType::CHAR, mr);
    char *dst = m.dataMut<char>();
    for (keel::usize i = 0u; i < n; ++i) {
        const keel::u64 bits = single
            ? keel::as<keel::u64>(keel::bit_cast<keel::u32>(keel::as<keel::f32>(xv[i])))
            : keel::bit_cast<keel::u64>(xv[i]);
        char rawBuf[24];
        const keel::usize len = keel::format_u64(bits, 16, false, rawBuf, sizeof(rawBuf));
        const keel::usize pad = (len < W) ? (W - len) : 0u;
        for (keel::usize c = 0u; c < pad; ++c) {
            dst[c * n + i] = '0';
        }
        for (keel::usize c = pad; c < W; ++c) {
            dst[c * n + i] = rawBuf[c - pad];
        }
    }
    return m;
}

} // namespace numkit::str
