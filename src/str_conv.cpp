// src/str_conv.cpp
//
// Text-to-number parsing and char/string container conversions.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/number.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/datatypes.hpp>
#include <numkit/value/value.hpp>

namespace numkit::str {

namespace {

keel::f64 strtodFull(keel::StringRef t, keel::f64 defVal)
{
    if (t.empty()) {
        return defVal;
    }
    auto parsed = keel::parse_f64(t);
    if (!parsed.is_ok()) {
        return keel::Limits<keel::f64>::quiet_nan();
    }
    return parsed.value();
}

struct Str2DoubleResult {
    keel::f64 re;
    keel::f64 im;
    bool isComplex;
};

Str2DoubleResult str2doubleParse(keel::StringRef str)
{
    const keel::f64 nan = keel::Limits<keel::f64>::quiet_nan();
    auto isWs = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
    };
    keel::String tBuf;
    tBuf.reserve(str.size());
    keel::for_each(str.data(), str.size(), [&](char c) {
        if (c != ',') {
            tBuf.push_back(c);
        }
    });
    keel::usize b = 0u;
    while (b < tBuf.size() && isWs(tBuf[b])) {
        ++b;
    }
    if (b == tBuf.size()) {
        return {nan, 0.0, false};
    }
    keel::usize e = tBuf.size() - 1u;
    while (e > b && isWs(tBuf[e])) {
        --e;
    }
    const keel::StringRef t = tBuf.as_ref().substr(b, e - b + 1u);

    const char last = t[t.size() - 1u];
    if (last != 'i' && last != 'j') {
        return {strtodFull(t, nan), 0.0, false};
    }

    keel::String c2;
    c2.reserve(t.size());
    keel::for_each(t.data(), t.size(), [&](char ch) {
        if (!isWs(ch)) {
            c2.push_back(ch);
        }
    });
    const keel::StringRef body = c2.as_ref().substr(0u, c2.size() - 1u);
    keel::usize split = keel::kInvalidIndex;
    for (keel::usize k = body.size(); k > 1u && split == keel::kInvalidIndex;) {
        --k;
        const char c = body[k];
        if ((c == '+' || c == '-') && body[k - 1u] != 'e' && body[k - 1u] != 'E') {
            split = k;
        }
    }

    auto parseImag = [&](keel::StringRef is) -> keel::f64 {
        keel::StringRef m = is;
        keel::f64 sign = 1.0;
        if (!m.empty() && (m[0] == '+' || m[0] == '-')) {
            if (m[0] == '-') sign = -1.0;
            m = m.substr(1u, m.size() - 1u);
        }
        if (m.empty()) return sign;
        return sign * strtodFull(m, nan);
    };

    if (split == keel::kInvalidIndex) {
        return {0.0, parseImag(body), true};
    }
    const keel::f64 re = strtodFull(body.substr(0u, split), nan);
    const keel::f64 im = parseImag(body.substr(split, body.size() - split));
    return {re, im, true};
}

} // namespace

Value str2double(const Value &s, keel::Allocator *mr)
{
    const keel::f64 nan = keel::Limits<keel::f64>::quiet_nan();

    if (s.isCell() || (s.isString() && s.numel() != 1u)) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        const keel::usize n = s.numel();
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        keel::Array<Str2DoubleResult> res(n, scratch.allocator());
        bool anyComplex = false;
        for (keel::usize i = 0u; i < n; ++i) {
            if (s.isCell()) {
                const Value &el = s.cellAt(i);
                res[i] = el.isText()
                             ? str2doubleParse(el.asStringRef())
                             : Str2DoubleResult{nan, 0.0, false};
            } else {
                res[i] = str2doubleParse(s.stringElemRef(i));
            }
            anyComplex = anyComplex || res[i].isComplex;
        }
        if (anyComplex) {
            Value out = Value::matrix(r, c, ValueType::COMPLEX, mr);
            keel::c64 *od = out.complexDataMut();
            for (keel::usize i = 0u; i < n; ++i) {
                od[i] = keel::c64(res[i].re, res[i].im);
            }
            return out;
        }
        Value out = Value::matrix(r, c, ValueType::DOUBLE, mr);
        keel::f64 *od = out.doubleDataMut();
        for (keel::usize i = 0u; i < n; ++i) {
            od[i] = res[i].re;
        }
        return out;
    }

    const Str2DoubleResult res = str2doubleParse(s.asStringRef());
    if (res.isComplex) {
        Value out = Value::matrix(1u, 1u, ValueType::COMPLEX, mr);
        out.complexDataMut()[0] = keel::c64(res.re, res.im);
        return out;
    }
    return Value::scalar(res.re, mr);
}

Value convertCharsToStrings(const Value &x, keel::Allocator *mr)
{
    if (x.isString()) return x;
    if (x.isChar()) return Value::stringScalar(x.asStringRef(), mr);
    if (x.isCell()) {
        const auto &d = x.dims();
        auto c = d.is3D()
                    ? Value::cell3D(d.rows(), d.cols(), d.pages(), mr)
                    : Value::cell(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            const auto &e = x.cellAt(i);
            c.cellAt(i) = e.isChar() ? Value::stringScalar(e.asStringRef(), mr) : e;
        }
        return c;
    }
    return x;
}

Value convertCharsToStrings(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    keel::unused(opts);
    return convertCharsToStrings(x, mr);
}

Value convertStringsToChars(const Value &x, keel::Allocator *mr)
{
    if (x.isChar()) return x;
    if (x.isString()) {
        if (x.numel() <= 1u) {
            return Value::fromString(x.asStringRef(), mr);
        }
        const auto &d = x.dims();
        auto c = d.is3D()
                    ? Value::cell3D(d.rows(), d.cols(), d.pages(), mr)
                    : Value::cell(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            c.cellAt(i) = Value::fromString(x.stringElemRef(i), mr);
        }
        return c;
    }
    if (x.isCell()) {
        const auto &d = x.dims();
        auto c = d.is3D()
                    ? Value::cell3D(d.rows(), d.cols(), d.pages(), mr)
                    : Value::cell(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            const auto &e = x.cellAt(i);
            c.cellAt(i) = e.isString() ? Value::fromString(e.asStringRef(), mr) : e;
        }
        return c;
    }
    return x;
}

Value convertStringsToChars(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    keel::unused(opts);
    return convertStringsToChars(x, mr);
}

Value convertContainedStringsToChars(const Value &v, keel::Allocator *mr)
{
    if (v.isString()) {
        if (v.numel() <= 1u) {
            return Value::fromString(v.asStringRef(), mr);
        }
        auto c = Value::cell(v.numel(), 1u, mr);
        for (keel::usize i = 0u; i < v.numel(); ++i) {
            c.cellAt(i) = Value::fromString(v.stringElemRef(i), mr);
        }
        return c;
    }
    if (v.isCell()) {
        const auto &d = v.dims();
        auto c = d.is3D()
                    ? Value::cell3D(d.rows(), d.cols(), d.pages(), mr)
                    : Value::cell(d.rows(), d.cols(), mr);
        for (keel::usize i = 0u; i < v.numel(); ++i) {
            c.cellAt(i) = convertContainedStringsToChars(v.cellAt(i), mr);
        }
        return c;
    }
    if (v.isStruct() && !v.isStructArray()) {
        auto s = Value::structure(mr);
        for (const auto &entry : v.structFields()) {
            s.field(entry.key) = convertContainedStringsToChars(entry.value, mr);
        }
        return s;
    }
    return v;
}

void makeValidName(const Value &s, keel::ArrayRef<Value> opts,
                   keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    ::numkit::makeValidName(s, opts, outs, mr);
}

} // namespace numkit::str
